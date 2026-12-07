#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Battle/Combat/GuLiCombatDamageLedger.h"
#include "Gameplay/Ship/Aiming/GuLiXuntianAirGun.h"
#include "GuLiXuntianGunnery.generated.h"

class AGuLiStrikeShip;
class UGuLiStrikeWeaponPart;
class UGuLiShipBuildCatalog;
class UGuLiXuntianShellDefinition;
class USkeletalMeshComponent;
struct FGuLiDamageFeedback;
class FGuLiHybridStateArchive;
struct FGuLiHybridManifestData;
struct FMinimalViewInfo;

// World-space geometry used by both the live mounts and a read-only survey snapshot.
struct FGuLiXuntianBoreGeometry
{
    FVector MountOrigin, RestHingeOffset, RestOffset, RestForward, FlatForward, Up;
};

struct FGuLiXuntianGroundCoverage
{
    TArray<FGuLiXuntianBoreGeometry,TInlineAllocator<2>> Bores;
    FQuat Hull;
    float MinDepression, MaxDepression;
    double MarginAt(const FVector& WorldPoint) const;
};

struct FGuLiXuntianSalvoClock
{
    double RoundCooldown = 0, ShotDelay = 0;
    int32 Remaining = 0;
    bool bScheduled = false;
};

struct FGuLiXuntianMount : FGuLiXuntianBoreGeometry
{
    FName Socket;
    TWeakObjectPtr<UGuLiStrikeWeaponPart> Part;
    TWeakObjectPtr<USkeletalMeshComponent> Mesh;
    TArray<FTransform> Bores;
    FVector Hinge = FVector::ZeroVector;
    FQuat HingeAxes = FQuat::Identity;
    FTransform RestVisual, Frame;
    // A stationary pilot can run several logical steps against the same physical bore.
    FTransform SolvedFrame;
    FQuat SolvedHull = FQuat::Identity;
    FVector SolvedPoint = FVector::ZeroVector, SolvedDirection = FVector::ForwardVector;
    int32 SolvedBarrel = INDEX_NONE;
    float SolvedMinDepression = 0, SolvedMaxDepression = 0;
    bool bSolvedReachable = false;
    bool bHasGeometry=false;
    FQuat Aim = FQuat::Identity;
    FVector Muzzle = FVector::ZeroVector, Direction = FVector::ForwardVector;
    FVector WorldHinge = FVector::ZeroVector;
    double BoreDistance = 0;
    int32 Barrel = 0;
    FGuLiXuntianSalvoClock Salvo;
    GuLiXuntianAirGun::FProfile AirGun;
    // Local trigger state. Only the interval until the next permitted shot survives a pilot handoff.
    double NextAirShot = 0, AirBurstEnd = 0;
    bool bAirStartedThisPress = false;
    bool bGround = false, bReachable = false;
};

struct FGuLiXuntianKill
{
    FGuid Event;
    FString Source, Target;
    EGuLiTeam SourceTeam = EGuLiTeam::Unassigned;
    EGuLiTeam TargetTeam = EGuLiTeam::Unassigned;
    double Time = 0;
};

struct FGuLiXuntianCardSlot
{
    FName Card;
    int32 Level = 0;
};

struct FGuLiXuntianBatteryState
{
    struct FBore { FName Socket; FQuat Aim = FQuat::Identity; int32 Barrel = 0; FGuLiXuntianSalvoClock Salvo; };
    FVector Point = FVector::ZeroVector;
    float MinAngle = 45, MaxAngle = 90;
    bool bGround = false, bHasAim = false;
    TArray<FBore> Bores;
    void SerializeAim(FGuLiHybridStateArchive& Ar);
    void Serialize(FGuLiHybridStateArchive& Ar, bool bHasSalvos);
};

/** Combat controls and authoritative mount geometry for the 5002 chassis. */
UCLASS(ClassGroup=(Ship), meta=(BlueprintSpawnableComponent))
class GULISTRIKE_API UGuLiXuntianGunnery final : public UActorComponent
{
    GENERATED_BODY()
public:
    UGuLiXuntianGunnery();
    UFUNCTION(BlueprintPure, Category="巡天|舰腹射界")
    void GetGroundGunLimits(float& MinDeg, float& MaxDeg) const;
    UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="巡天|舰腹射界")
    bool SetGroundGunLimits(float MinDeg, float MaxDeg);

    UPROPERTY(EditDefaultsOnly, Category="巡天|舰腹射界", meta=(ClampMin="0", ClampMax="90", Units="deg"))
    float GroundMinDepression = 45;
    UPROPERTY(EditDefaultsOnly, Category="巡天|舰腹射界", meta=(ClampMin="0", ClampMax="90", Units="deg"))
    float GroundMaxDepression = 90;

    static constexpr float Reach = 190000;
    static bool ValidLimits(float MinDeg, float MaxDeg);
    static bool Covers(const FVector& HullLocalDirection, float MinDeg, float MaxDeg);
    static bool BindRangeHull(FGuLiHybridManifestData& Data,FString& Error);
    static bool AddManifestRules(const AGuLiStrikeShip& Vessel, const UGuLiShipBuildCatalog& Catalog, FGuLiHybridManifestData& Data, FString& Error);
    void Orbit(FVector2D Delta);
    void Zoom(float Notches);
    void GetCameraView(FMinimalViewInfo& View) const;
    void SetTrigger(bool bDown);
    bool IsTriggerHeld() const { return bTrigger; }
    void ResetControls();
    void UpdateLocalView();
    void Advance(double Delta, bool bAllowFire);
    void ApplyRemoteAim(FVector Point, bool Ground, float MinDeg, float MaxDeg);
    int32 CoverageAt(const FVector& WorldPoint) const;
    FGuLiXuntianGroundCoverage SnapshotGroundCoverage() const;
    bool SurfaceAt(FVector XY, FVector& Point) const;
    UFUNCTION(BlueprintPure, Category="巡天|舰腹火炮")
    int32 GetBellyLevel() const;
    void RestartMountCache() { SeenLoadout = MAX_uint32; }
    void RefreshMounts();
    float InstrumentBlend() const;
    const TArray<FGuLiXuntianMount>& GetMounts() const {return Mounts;}
    const TArray<FGuLiCombatTargetSnapshot>& GetContacts() const {return Contacts;}
    uint64 GetContactsRevision() const {return ContactsRevision;}
    bool HasHealthContact(const UObject* Source, uint64 SoldierId) const
    { return SoldierId ? ContactSoldiers.Contains(uint32(SoldierId)) : Source && ContactActors.Contains(Source); }
    const TArray<FGuLiXuntianKill>& GetFeed() const {return Feed;}
    const TArray<FGuLiXuntianCardSlot>& GetCards() const {return Cards;}
    // Full holdings snapshot, ordered by the four design branches. Empty slots have no card.
    UFUNCTION(BlueprintCallable, Category="巡天|HUD")
    bool SetOwnedCardSnapshot(int64 Revision, const TMap<FName,int32>& OwnedLevels);
    FVector AimPoint = FVector::ZeroVector;
    FGuLiTargetHandle Focus;
    bool bGround = false, bHasAim = false, bAimingAtSurface = false;
    static constexpr float InitialViewPitch = 1.3751f;
    float ViewPitch = InitialViewPitch, ViewYaw = 0, HeightAGL = 0;
    FVector GroundHint = FVector::ZeroVector;
    bool bGroundHint = false;
    void ReadState(FGuLiXuntianBatteryState& State, bool bIncludeBores) const;
    void RestoreState(const FGuLiXuntianBatteryState& State, bool bIncludeBores);
protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
    AGuLiStrikeShip* Ship() const;
    void UpdateGun(FGuLiXuntianMount& Gun, double Delta);
    void RefreshContacts();
    void UpdateGroundHint();
    void OnDamage(const FGuLiDamageFeedback& Feedback);
    void AdvanceAir(double Delta, bool bAllowFire);
    bool FireShell(FGuLiXuntianMount& Gun, UGuLiXuntianShellDefinition& Shell);
    void AdvanceBelly(double Delta, bool bAllowFire);
    bool bTrigger = false, bViewStarted = false;
    double Boom = 9100, AirTime = 0, NextContacts = 0, NextHint = 0;
    uint32 SeenLoadout = MAX_uint32;
    int64 CardRevision = -1;
    TArray<FGuLiXuntianMount> Mounts;
    TArray<int32> BellyMounts;
    TArray<FGuLiCombatTargetSnapshot> Contacts;
    TArray<FGuLiCombatTargetSnapshot> ContactScratch;
    uint64 ContactsRevision = 0;
    TSet<TWeakObjectPtr<const UObject>> ContactActors;
    TSet<uint32> ContactSoldiers;
    TArray<FGuLiXuntianKill> Feed;
    TArray<FGuLiXuntianCardSlot> Cards;
};
