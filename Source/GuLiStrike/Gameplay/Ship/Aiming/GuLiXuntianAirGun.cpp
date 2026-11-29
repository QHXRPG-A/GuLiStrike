#include "Gameplay/Ship/Aiming/GuLiXuntianAirGun.h"
#include "Gameplay/Ship/Aiming/GuLiXuntianGunnery.h"
#include "Gameplay/Ship/GuLiStrikeShip.h"
#include "Gameplay/Ship/GuLiStrikeWeaponPart.h"
#include "Gameplay/Data/Generated/GuLiStrikeShipTableRows.h"
#include "Gameplay/Data/Generated/GuLiVfxIds.h"
#include "Gameplay/CombatEffects/GuLiProjectilePoolSubsystem.h"
#include "Battle/Framework/GuLiBattlePlayerState.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"

bool GuLiXuntianAirGun::FProfile::Read(const UDataTable* Parts, FName PartId)
{
    if (!Parts || (PartId != CIWSPart && PartId != SingleBarrelPart)) return false;
    const auto* Row = Parts->FindRow<FGuLiStrikeShipPartsRow>(PartId, TEXT("Xuntian air gun"));
    if (!Row || FName(*Row->PartId) != PartId || !(Row->AirFireRateHz > 0) || !(Row->AirShotDamage > 0)
        || !FMath::IsFinite(Row->AirFireRateHz) || !FMath::IsFinite(Row->AirShotDamage)) return false;
    TracerScale = FVector2f(Row->AirTracerLengthScale, Row->AirTracerWidthScale);
    if (TracerScale.ContainsNaN() || TracerScale.X <= 0 || TracerScale.Y <= 0) return false;
    BurstSeconds = FVector2f(Row->AirBurstMinSeconds, Row->AirBurstMaxSeconds);
    FirstDelaySeconds = FVector2f(Row->AirStartDelayMinSeconds, Row->AirStartDelayMaxSeconds);
    if (BurstSeconds.ContainsNaN() || FirstDelaySeconds.ContainsNaN() || BurstSeconds.X < 0
        || BurstSeconds.Y < BurstSeconds.X || FirstDelaySeconds.X < 0 || FirstDelaySeconds.Y < FirstDelaySeconds.X
        || (PartId == CIWSPart && BurstSeconds.X <= 0)) return false;
    Slot = PartId == CIWSPart ? CIWSSlot : SingleBarrelSlot;
    Damage = Row->AirShotDamage;
    Interval = 1.0 / Row->AirFireRateHz;
    return true;
}

void UGuLiXuntianGunnery::AdvanceAir(double Delta, bool bAllowFire)
{
    AirTime += Delta;
    auto* Vessel = Ship();
    auto* World = GetWorld();
    auto* Health = Vessel->GetCombatHealthComponent();
    const auto* Pilot = Vessel->GetPlayerState<AGuLiBattlePlayerState>();
    const bool WantsFire = bAllowFire && bTrigger && bHasAim && !bGround && Pilot && Health
        && Health->IsAlive() && Vessel->CanAcceptServerIntent();
    auto* Pool = WantsFire ? World->GetSubsystem<UGuLiProjectilePoolSubsystem>() : nullptr;
    const auto* Ledger = Pool ? World->GetSubsystem<UGuLiDamageLedgerSubsystem>() : nullptr;

    FGuLiPooledProjectileLaunch Shot;
    auto& Context = Shot.Context;
    if (Ledger)
    {
        Context.Source = Health->GetTargetHandle();
        Context.Target = Focus;
        Context.MatchEpoch = Ledger->GetMatchEpoch();
        Context.LoadoutRevision = Vessel->GetLoadoutRevision();
        Context.WeaponBinding.MatchEpoch = Context.MatchEpoch;
        Context.WeaponBinding.Team = Health->GetCombatTeam();
        Context.WeaponBinding.OwnerPlayerGuid = Pilot->GetPlayerGuid();
        Context.WeaponBinding.Domain = EGuLiWeaponDomain::ShipMounted;
        Context.WeaponBinding.SubjectId = TEXT("5002");
        Shot.Speed = 30500.f;
        Shot.MaximumDistance = Reach;
        Shot.Lifetime = Reach / Shot.Speed;
        Shot.ServerTime = World->GetTimeSeconds();
        Shot.PlayerBulletVfxId = GuLiVfxIds::MachineGunTracer;
    }

    for (auto& Gun : Mounts)
    {
        if (Gun.bGround) continue;
        auto& Cooldown = Gun.Salvo.RoundCooldown;
        Cooldown = FMath::Max(0., Cooldown - Delta);
        if (!Ledger || !Gun.bReachable || !Gun.Part.IsValid())
        {
            // Turning back to air cannot bank shots from time spent aiming at the ground.
            Gun.NextAirShot = FMath::Max(Gun.NextAirShot, AirTime);
            continue;
        }
        const auto& Profile = Gun.AirGun;
        if (!Gun.bAirStartedThisPress)
        {
            Gun.bAirStartedThisPress = true;
            const double Delay = FMath::FRandRange(Profile.FirstDelaySeconds.X, Profile.FirstDelaySeconds.Y);
            Gun.NextAirShot = AirTime + FMath::Max(Cooldown, Delay);
            Gun.AirBurstEnd = 0;
        }
        while (Gun.NextAirShot <= AirTime + UE_SMALL_NUMBER)
        {
            if (Gun.AirBurstEnd > 0 && Gun.NextAirShot >= Gun.AirBurstEnd)
            {
                // Rearm this mount after one firing interval. Time spent unable to fire cannot queue old bursts.
                Gun.NextAirShot = FMath::Max(AirTime, Gun.AirBurstEnd + Profile.Interval);
                Cooldown = Gun.NextAirShot - AirTime;
                Gun.AirBurstEnd = 0;
                continue;
            }
            Context.SkillId = Context.WeaponBinding.SlotId = Profile.Slot;
            Context.Damage = Profile.Damage;
            Context.ShotId = Context.RootEventId = FGuid::NewGuid();
            Shot.Position = Gun.Muzzle;
            Shot.Direction = Gun.Direction;
            Shot.MuzzleOffset = Vessel->GetActorTransform().InverseTransformPosition(Gun.Muzzle);
            if (!Pool->Launch(Shot).IsValid())
            {
                Gun.NextAirShot = AirTime;
                break;
            }
            if (Gun.AirBurstEnd == 0 && Profile.BurstSeconds.Y > 0)
                Gun.AirBurstEnd = Gun.NextAirShot + FMath::FRandRange(Profile.BurstSeconds.X, Profile.BurstSeconds.Y);
            Gun.NextAirShot += Profile.Interval;
            Cooldown = FMath::Max(0., Gun.NextAirShot - AirTime);
            Gun.Barrel = (Gun.Barrel + 1) % Gun.Bores.Num();
            if (Gun.Bores.Num() > 1 && Gun.NextAirShot <= AirTime + UE_SMALL_NUMBER)
                UpdateGun(Gun, 0);
        }
    }
}
