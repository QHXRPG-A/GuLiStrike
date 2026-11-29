#include "Gameplay/CombatEffects/GuLiProjectilePoolSubsystem.h"
#include "Gameplay/Performance/GuLiPerformanceSubsystem.h"
#include "Network/GuLiNetworkSettings.h"
#include "Network/GuLiHybridWorldSubsystem.h"

#include "Gameplay/CombatEffects/GuLiCombatEffectDefinition.h"
#include "Algo/BinarySearch.h"
#include "CollisionQueryParams.h"
#include "Gameplay/Ship/GuLiStrikeShip.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "HAL/PlatformTime.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "Subsystems/SubsystemCollection.h"
#include "NiagaraSystem.h"
#include "HAL/IConsoleManager.h"

static TAutoConsoleVariable<int32> CVarProjectileVisitStamps(TEXT("gs.Projectiles.VisitStamps"), 1,
	TEXT("Deduplicate grid candidates with reusable visitation generations; 0 restores TSet."));

namespace
{
	constexpr double ProjectileGridCellSize = UGuLiProjectilePoolSubsystem::SpatialCellCentimeters;
	FIntVector ProjectileGridCell(const FVector& P)
	{ return FIntVector(FMath::FloorToInt(P.X / ProjectileGridCellSize), FMath::FloorToInt(P.Y / ProjectileGridCellSize), FMath::FloorToInt(P.Z / ProjectileGridCellSize)); }
	// Earliest contact of two swept spheres, expressed in relative coordinates.
	bool SphereContact(const FVector& RelativeStart, const FVector& RelativeDelta, double Radius, double& Alpha)
	{
		const double C = RelativeStart.SizeSquared() - FMath::Square(Radius);
		if (C <= 0) { Alpha = 0; return true; }
		const double A = RelativeDelta.SizeSquared();
		if (A <= UE_SMALL_NUMBER) return false;
		const double B = FVector::DotProduct(RelativeStart, RelativeDelta);
		const double Discriminant = B * B - A * C;
		if (B >= 0 || Discriminant < 0) return false;
		Alpha = (-B - FMath::Sqrt(Discriminant)) / A;
		return Alpha >= 0 && Alpha <= 1;
	}
}

bool UGuLiProjectilePoolSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return Super::ShouldCreateSubsystem(Outer) && World && World->IsGameWorld() && World->GetNetMode() != NM_Client;
}

void UGuLiProjectilePoolSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Collection.InitializeDependency<UGuLiDamageLedgerSubsystem>();
	Ledger = GetWorld()->GetSubsystem<UGuLiDamageLedgerSubsystem>();
	Grow(FMath::Max(1, GetDefault<UGuLiCombatEffectSettings>()->ProjectilePoolInitialCapacity));
	Stats.Expansions = 0;
	InitializeHybrid(Collection);
}

void UGuLiProjectilePoolSubsystem::Grow(const int32 Count)
{
	const int32 Begin = Slots.Num();
	Slots.AddDefaulted(Count);
	FreeSlots.Reserve(Slots.Num()); ActiveSlots.Reserve(Slots.Num()); StepHandles.Reserve(Slots.Num());
	for (int32 Index = Slots.Num() - 1; Index >= Begin; --Index) FreeSlots.Add(Index);
	Stats.Capacity = Slots.Num(); ++Stats.Expansions;
}

void UGuLiProjectilePoolSubsystem::Clear()
{
	for (const auto& Pair:ScheduledLaunches) if (Ledger) Ledger->ReleaseEffectSource(Pair.Value.Lease);
	ScheduledLaunches.Reset();
	for (const int32 Index : ActiveSlots)
	{
		if (Ledger) Ledger->ReleaseEffectSource(Slots[Index].SourceLease);
		const uint32 Generation = Slots[Index].Generation;
		Slots[Index] = {}; Slots[Index].Generation = Generation;
	}
	ActiveSlots.Reset(); DomainSlots[0].Reset(); DomainSlots[1].Reset(); FreeSlots.Reset(Slots.Num()); ById.Reset(); StepHandles.Reset();
	for (int32 Index = Slots.Num() - 1; Index >= 0; --Index) FreeSlots.Add(Index);
	WingmanHistory = {}; GroundHistory = {}; Targets.Reset(); Snapshots.Reset(); SpatialGrid.Reset(); Candidates.Reset();
	OrderedCandidates.Reset(); CandidateVisits.Reset(); CandidateGeneration = 0;
	NextGroundStepTime = 0; Stats = {}; Stats.Capacity = Slots.Num();
	HybridHistories[0].Reset(); HybridHistories[1].Reset();
    PendingGroundHits.Reset();
    VolleyBodies.Reset(); VolleySources.Reset(); VolleySource={}; VolleyOrdinal=0;
}

void UGuLiProjectilePoolSubsystem::BeginEpoch(const uint32 NewEpoch)
{
	if (!Ledger || NewEpoch == 0 || NewEpoch <= Epoch || Ledger->GetMatchEpoch() != NewEpoch) return;
	Clear(); Epoch = NewEpoch;
	ResetHybrid();
}

void UGuLiProjectilePoolSubsystem::Deinitialize()
{
	Clear(); OnState.Clear(); Slots.Reset(); FreeSlots.Reset(); Ledger = nullptr;
	ResetHybrid(); HybridState.Reset();
	Super::Deinitialize();
}

bool UGuLiProjectilePoolSubsystem::Matches(const FGuLiProjectilePoolHandle Handle) const
{
	return Handle.IsValid() && Handle.MatchEpoch == Epoch && Slots.IsValidIndex(Handle.Slot)
		&& Slots[Handle.Slot].Generation == Handle.Generation && Slots[Handle.Slot].ActiveIndex != INDEX_NONE;
}

FGuLiProjectilePoolHandle UGuLiProjectilePoolSubsystem::Launch(const FGuLiPooledProjectileLaunch& R)
{
	if (!Ledger || !GetWorld() || GetWorld()->GetNetMode() == NM_Client) return {};
	BeginEpoch(Ledger->GetMatchEpoch());
	const bool bGround = R.Context.Source.Kind == EGuLiTargetKind::CommanderSoldier && !R.Context.Emitter.IsValid();
	const bool bPlayer = !R.Context.Emitter.IsValid() && (R.Context.Source.Kind == EGuLiTargetKind::GroundActor ||
        (R.Context.Source.Kind == EGuLiTargetKind::Ship && R.Context.WeaponBinding.Domain == EGuLiWeaponDomain::ShipMounted && R.Context.WeaponBinding.IsWellFormed()));
	if (Epoch == 0 || R.Context.MatchEpoch != Epoch || !R.Context.ShotId.IsValid()
		|| (!bGround && !bPlayer && !R.Context.Emitter.IsValid()) || !R.Context.Source.IsValid() || ById.Contains(R.Context.ShotId)
		|| R.Position.ContainsNaN() || R.Direction.ContainsNaN() || R.Direction.IsNearlyZero() || R.MuzzleOffset.ContainsNaN()
		|| !FMath::IsFinite(R.Speed) || R.Speed <= 0 || R.Speed > 1000000
		|| !FMath::IsFinite(R.Lifetime) || R.Lifetime < 0.01f || R.Lifetime > 120
		|| !FMath::IsFinite(R.MaximumDistance) || R.MaximumDistance <= 0
		|| !FMath::IsFinite(R.SweepRadius) || R.SweepRadius < 0 || R.SweepRadius > 10000
		|| !FMath::IsFinite(R.ServerTime) || !FMath::IsFinite(R.Context.Damage) || R.Context.Damage <= 0) return {};
	FGuLiCombatTargetSnapshot Source;
	if (!Ledger->TryGetSourceSnapshot(R.Context.Source, Source) || !Source.bAlive
		|| (Source.Team != EGuLiTeam::Red && Source.Team != EGuLiTeam::Blue)) return {};
	if (HybridState) return LaunchHybrid(R,Source.Team);
	FGuid Lease = R.SourceLease;
	if (Lease.IsValid()) { if (!Ledger->RetainEffectSource(Lease)) return {}; }
	else Lease = Ledger->AcquireEffectSource(R.Context.Source);
	if (!Lease.IsValid()) return {};
	if (R.ScheduledActivationSeconds>R.ServerTime)
	{
        if (!R.bAcceptanceAdditional || R.ScheduledActivationSeconds>R.ServerTime+FMath::Min(R.Lifetime,10.f)+.001f)
        { Ledger->ReleaseEffectSource(Lease); return {}; }
        // Distribute the real future recipe now. StepDomain cannot advance it
        // before StartTime and active-load counters exclude future recipes.
        auto Future=R; Future.ServerTime=R.ScheduledActivationSeconds;
        return ActivateLaunch(Future,Source.Team,Lease);
	}
	return ActivateLaunch(R,Source.Team,Lease);
}

FGuLiProjectilePoolHandle UGuLiProjectilePoolSubsystem::ActivateLaunch(const FGuLiPooledProjectileLaunch& R,
	const EGuLiTeam SourceTeam,const FGuid Lease,const int32 ReservedSlot)
{
	if (FreeSlots.IsEmpty()) Grow(FMath::Max(1, GetDefault<UGuLiCombatEffectSettings>()->ProjectilePoolGrowthSize));
	const int32 Index = ReservedSlot==INDEX_NONE ? FreeSlots.Pop(EAllowShrinking::No) : ReservedSlot;
	if (!Slots.IsValidIndex(Index) || Slots[Index].ActiveIndex!=INDEX_NONE) return {};
	FSlot& Slot = Slots[Index];
	if (ReservedSlot==INDEX_NONE) Slot.Generation = Slot.Generation == MAX_uint32 ? 1 : Slot.Generation + 1;
	Slot.ActiveIndex = ActiveSlots.Add(Index);
	Slot.SourceLease = Lease; Slot.Context = R.Context; Slot.SweepRadius = R.SweepRadius;
	FGuLiCombatEffectState& State = Slot.State;
	State = {}; State.Kind = EGuLiCombatEffectKind::LinearProjectile;
	State.SlotId=R.Context.WeaponBinding.SlotId;
	State.EffectId = R.Context.ShotId; State.MatchEpoch = Epoch; State.Sequence = 1;
	State.Source = R.Context.Emitter.IsValid() ? GuLiCombatTargets::MakeWingmanTargetHandle(R.Context.Emitter) : R.Context.Source;
	// Classify only after freezing the source identity; recycled slots have no
	// previous source and Commander bullets must retain their independent 5 Hz domain.
	DomainSlots[State.Source.Kind == EGuLiTargetKind::CommanderSoldier ? 1 : 0].Add(Index);
	State.PlayerBulletVfxId = R.PlayerBulletVfxId;
    State.PlayerImpactVfxId=R.GroundAttack.ImpactVfxId;
	State.bAcceptanceAdditional = R.bAcceptanceAdditional;
	State.Target = R.Context.Target;
	FGuLiCombatTargetSnapshot Target;
	if (Ledger->TryGetTargetSnapshot(State.Target,Target)) State.LastTargetLocation=Target.Location;
	State.Motion.SweepRadius = R.SweepRadius;
	State.SourceTeam = SourceTeam;
	State.LaunchLocation = State.Location = R.Position; State.LaunchDirection = R.Direction.GetSafeNormal();
	State.Motion.Speed = R.Speed; State.Velocity = FVector(State.LaunchDirection) * R.Speed;
	State.MuzzleOffset = R.MuzzleOffset;
	State.StartTime = State.SampleTime = State.ActivationTime = R.ServerTime;
	State.EndTime = R.ServerTime + FMath::Min(R.Lifetime, R.MaximumDistance / R.Speed);
	FGuLiProjectilePoolHandle Handle; Handle.Slot = Index; Handle.Generation = Slot.Generation; Handle.MatchEpoch = Epoch;
	ById.Add(State.EffectId, Handle); Stats.Active = ActiveSlots.Num();
	Stats.PeakActive = FMath::Max(Stats.PeakActive, Stats.Active); ++Stats.Launched;
	const FGuLiCombatEffectState Copy = State; OnState.Broadcast(Copy, true);
	return Handle;
}

bool UGuLiProjectilePoolSubsystem::Query(const FGuLiProjectilePoolHandle Handle, FGuLiCombatEffectState& OutState) const
{
	if (!Matches(Handle) && !IsPendingHybrid(Handle)) { OutState = {}; return false; }
	OutState = Slots[Handle.Slot].State; return true;
}

bool UGuLiProjectilePoolSubsystem::QueryById(const FGuid& Id, FGuLiCombatEffectState& OutState) const
{
	const auto* Handle = ById.Find(Id);
	if (!Handle) { OutState = {}; return false; }
	return Query(*Handle, OutState);
}

void UGuLiProjectilePoolSubsystem::AppendActiveSnapshot(TArray<FGuLiCombatEffectState>& OutStates, const EGuLiTargetKind SourceKind) const
{
	for (const int32 Index : ActiveSlots)
		if (SourceKind == EGuLiTargetKind::None || Slots[Index].State.Source.Kind == SourceKind) OutStates.Add(Slots[Index].State);
}

bool UGuLiProjectilePoolSubsystem::Release(const FGuLiProjectilePoolHandle Handle, const EGuLiCombatEffectEndReason Reason)
{
	if (!Matches(Handle)) return false;
    const auto* Hybrid=GetWorld()->GetSubsystem<UGuLiHybridWorldSubsystem>();
    const float Now=Hybrid ? static_cast<float>(Hybrid->GetLocalLogicalSeconds()) : GetWorld()->GetTimeSeconds();
    return Retire(Handle,Reason,Slots[Handle.Slot].State.Location,Now);
}

void UGuLiProjectilePoolSubsystem::RemoveActiveSlot(const FGuLiProjectilePoolHandle Handle)
{
	const FSlot& Slot = Slots[Handle.Slot];
	const int32 ActiveIndex = Slot.ActiveIndex;
	ById.Remove(Slot.State.EffectId);
	auto& RemovedDomain = DomainSlots[Slot.State.Source.Kind == EGuLiTargetKind::CommanderSoldier ? 1 : 0];
	// Each domain is ordered by ActiveIndex. Preserve that order for hit dispatch.
	const auto ActiveIndexOf = [this](int32 Index) { return Slots[Index].ActiveIndex; };
	const int32 RemovedAt = Algo::LowerBoundBy(RemovedDomain, ActiveIndex, ActiveIndexOf);
	checkSlow(RemovedDomain.IsValidIndex(RemovedAt) && RemovedDomain[RemovedAt] == Handle.Slot);
	RemovedDomain.RemoveAt(RemovedAt, 1, EAllowShrinking::No);
	ActiveSlots.RemoveAtSwap(ActiveIndex, 1, EAllowShrinking::No);
	if (ActiveSlots.IsValidIndex(ActiveIndex))
	{
		const int32 Moved = ActiveSlots[ActiveIndex];
		auto& MovedDomain = DomainSlots[Slots[Moved].State.Source.Kind == EGuLiTargetKind::CommanderSoldier ? 1 : 0];
		// The swapped slot was last globally, hence also last in its domain.
		checkSlow(MovedDomain.Last() == Moved);
		MovedDomain.Pop(EAllowShrinking::No);
		const int32 At = &MovedDomain == &RemovedDomain ? RemovedAt : Algo::LowerBoundBy(MovedDomain, ActiveIndex, ActiveIndexOf);
		Slots[Moved].ActiveIndex = ActiveIndex;
		MovedDomain.Insert(Moved, At);
	}
	Slots[Handle.Slot] = {}; Slots[Handle.Slot].Generation = Handle.Generation; FreeSlots.Add(Handle.Slot);
	Stats.Active = ActiveSlots.Num(); ++Stats.Recycled;
}

bool UGuLiProjectilePoolSubsystem::Retire(const FGuLiProjectilePoolHandle Handle, EGuLiCombatEffectEndReason Reason,
	const FVector& Position, const float Time, const FGuLiTargetHandle* HitTarget)
{
	if (!Matches(Handle)) return false;
	TRACE_CPUPROFILER_EVENT_SCOPE(GuLiProjectilePool_Settle);
	FGuLiPerformanceScope Timing(GetWorld(), TEXT("Projectile.SettleMs"));
	const FSlot Copy = Slots[Handle.Slot];
	// Detach before any damage/event callback. Re-entrant allocation cannot reuse this generation.
	RemoveActiveSlot(Handle);
	if (HybridState)
	{
		RetireHybrid(Copy.State,Copy.Context,Reason,Position,Time,HitTarget);
		return true;
	}
	if (HitTarget)
	{
		FGuLiDamageRequest Damage;
		Damage.MatchEpoch = Copy.Context.MatchEpoch; Damage.DamageEventId = Copy.State.EffectId;
		Damage.ShotId = Copy.Context.ShotId; Damage.RootEventId = Copy.Context.RootEventId;
		Damage.Source = Copy.Context.Source; Damage.Emitter = Copy.Context.Emitter; Damage.Target = *HitTarget;
		Damage.WeaponBinding = Copy.Context.WeaponBinding; Damage.SkillId = Copy.Context.SkillId;
		Damage.LoadoutRevision = Copy.Context.LoadoutRevision; Damage.ProfileRevision = Copy.Context.ProfileRevision;
		Damage.Damage = Copy.Context.Damage; Damage.HitLocation = Position;
		FGuLiDamageCommitResult Result;
        const TWeakObjectPtr<UGuLiProjectilePoolSubsystem> Weak(this); const uint32 SubmittedEpoch=Epoch;
        const FGuid Submitted=Ledger->SubmitEffectDamage(Damage,Copy.SourceLease,this,[Weak,SubmittedEpoch](const FGuLiDamageCommitResult& Commit)
        {
            if (auto* Self=Weak.Get(); Self && Self->Epoch==SubmittedEpoch && Commit.Status==EGuLiDamageCommitStatus::Committed)
                ++Self->Stats.Hits;
        });
        Result.Status=Submitted.IsValid()?EGuLiDamageCommitStatus::Pending:EGuLiDamageCommitStatus::RejectedByAdapter;
		// A death callback may synchronously start another round. Do not publish or count an old-round impact there.
		if (Handle.MatchEpoch != Epoch || Handle.MatchEpoch != Ledger->GetMatchEpoch())
		{
			Ledger->ReleaseEffectSource(Copy.SourceLease);
			return true;
		}
		if (Result.Status == EGuLiDamageCommitStatus::Committed) ++Stats.Hits;
		else if (Result.Status!=EGuLiDamageCommitStatus::Pending) Reason = EGuLiCombatEffectEndReason::Cancelled;
	}
	else if (Reason == EGuLiCombatEffectEndReason::Blocked) ++Stats.Blocked;
	Ledger->ReleaseEffectSource(Copy.SourceLease);
	FGuLiCombatEffectState Terminal = Copy.State;
	Terminal.Phase = EGuLiCombatEffectPhase::Finished; Terminal.EndReason = Reason;
	Terminal.Location = Position; Terminal.SampleTime = FMath::Max(Time, Terminal.StartTime); ++Terminal.Sequence;
	OnState.Broadcast(Terminal, true);
	return true;
}

void UGuLiProjectilePoolSubsystem::SnapshotGroundVolley(const FGuLiPooledProjectileLaunch& Shot)
{
    if(VolleyOrdinal && VolleyOrdinal==Shot.FireOrdinal && VolleyTime==Shot.FireNotifyTime && VolleySource==Shot.Context.Source)return;
    VolleySource=Shot.Context.Source;
    VolleyOrdinal=Shot.FireOrdinal;
    VolleyTime=Shot.FireNotifyTime;
    Ledger->GetTargetSnapshots(VolleyBodies);
    Ledger->GetSourceOnlySnapshots(VolleySources);
}

EGuLiCombatEffectEndReason UGuLiProjectilePoolSubsystem::TraceGroundSegment(
    const FGuLiPooledProjectileLaunch& Shot,EGuLiTeam Team,FVector& End,FGuLiTargetHandle& Target)
{
    const FVector Delta=Shot.Direction*Shot.MaximumDistance;
    End=Shot.Position+Delta;
    double first=1.;
    FCollisionQueryParams query(SCENE_QUERY_STAT(GuLiElectromagneticSegment),false);
    SnapshotGroundVolley(Shot);
    for(const auto& body:VolleyBodies)
    {
        if(body.CollisionActor.IsValid())query.AddIgnoredActor(body.CollisionActor.Get());
        if(!body.bAlive || body.Team==Team || body.Team==EGuLiTeam::Unassigned ||
           body.Handle==Shot.Context.Source || body.GetHitCenter().ContainsNaN())continue;
        double alpha;
        if(SphereContact(Shot.Position-body.GetHitCenter(),Delta,Shot.SweepRadius+body.CollisionRadius,alpha)
           && (alpha<first || (alpha==first && (!Target.IsValid() || body.Handle==Shot.Context.Target))))
        {first=alpha;Target=body.Handle;}
    }
    for(const auto& body:VolleySources)if(body.CollisionActor.IsValid())query.AddIgnoredActor(body.CollisionActor.Get());
    FCollisionObjectQueryParams objects;
    objects.AddObjectTypesToQuery(ECC_WorldStatic);
    objects.AddObjectTypesToQuery(ECC_WorldDynamic);
    FHitResult hit;
    if(GetWorld()->SweepSingleByObjectType(hit,Shot.Position,End,FQuat::Identity,objects,
        FCollisionShape::MakeSphere(FMath::Max(1.f,Shot.SweepRadius)),query) && hit.Time<=first)
    {
        Target={};
        End=Shot.Position+Delta*hit.Time;
        return EGuLiCombatEffectEndReason::Blocked;
    }
    End=Shot.Position+Delta*first;
    return Target.IsValid()?EGuLiCombatEffectEndReason::Impact:EGuLiCombatEffectEndReason::Expired;
}

void UGuLiProjectilePoolSubsystem::BuildSpatialIndex(const float Now, const FSimulationHistory& History)
{
	{
		TRACE_CPUPROFILER_EVENT_SCOPE(GuLiProjectilePool_Snapshot);
		FGuLiPerformanceScope Timing(GetWorld(), TEXT("Projectile.SnapshotMs"));
		Ledger->GetTargetSnapshots(Snapshots);
	}
	TRACE_CPUPROFILER_EVENT_SCOPE(GuLiProjectilePool_BuildGrid);
	FGuLiPerformanceScope GridTiming(GetWorld(), TEXT("Projectile.GridMs"));
	Targets.Reset(Snapshots.Num()); SpatialGrid.Reset();
	for (const auto& Snapshot : Snapshots)
	{
		if (!Snapshot.bAlive || Snapshot.GetHitCenter().ContainsNaN() || !FMath::IsFinite(Snapshot.CollisionRadius) || Snapshot.CollisionRadius < 0) continue;
		FTargetMotion& Target = Targets.AddDefaulted_GetRef(); Target.Snapshot = Snapshot;
		const FVector* Previous = History.PreviousTargets.Find(Snapshot.Handle);
		Target.Previous = Previous && Now > History.PreviousTime ? *Previous : Snapshot.GetHitCenter();
		FBox Box = FBox(Target.Previous.ComponentMin(Snapshot.GetHitCenter()), Target.Previous.ComponentMax(Snapshot.GetHitCenter())).ExpandBy(Snapshot.CollisionRadius);
		if (const auto* Ship=Cast<AGuLiStrikeShip>(Snapshot.CollisionActor.Get()))
        {
            const FBox Hull=Ship->GetHullMeshComponent()->Bounds.GetBox();
            Box+=Hull; Box+=Hull.ShiftBy(Target.Previous-Snapshot.GetHitCenter());
        }
		const FIntVector Min = ProjectileGridCell(Box.Min), Max = ProjectileGridCell(Box.Max);
		for (int32 X = Min.X; X <= Max.X; ++X) for (int32 Y = Min.Y; Y <= Max.Y; ++Y) for (int32 Z = Min.Z; Z <= Max.Z; ++Z)
			SpatialGrid.FindOrAdd(FIntVector(X, Y, Z)).Add(Targets.Num() - 1);
	}
}

void UGuLiProjectilePoolSubsystem::Step(const float Now)
{
	if (bStepping || !Ledger || !FMath::IsFinite(Now)) return;
	BeginEpoch(Ledger->GetMatchEpoch());
	if (Epoch == 0 || ActiveSlots.IsEmpty())
	{ WingmanHistory = {}; GroundHistory = {}; NextGroundStepTime = Now; return; }
	TGuardValue<bool> Guard(bStepping, true);
	TRACE_CPUPROFILER_EVENT_SCOPE(GuLiProjectilePool);
	const double Started = FPlatformTime::Seconds(); const uint32 StepEpoch = Epoch;
	if (HybridState)
	{
		for (int32 Domain=0;Domain<2;++Domain)
		{
			TSet<FGuid> Groups;
			for (const int32 Slot:DomainSlots[Domain]) Groups.Add(Slots[Slot].HistoryGroup);
			for (const FGuid& Group:Groups)
			{
				auto& History=HybridHistories[Domain].FindOrAdd(Group);
				if (!Domain || Now+UE_KINDA_SMALL_NUMBER>=History.PreviousTime+GuLiCombatEffects::GroundProjectileStepSeconds)
					StepDomain(Now,Domain==1,History,&Group);
				if (Epoch!=StepEpoch) return;
			}
		}
		Stats.LastStepMilliseconds=(FPlatformTime::Seconds()-Started)*1000.; return;
	}
	const bool bHasWingman = !DomainSlots[0].IsEmpty();
	const bool bHasGround = !DomainSlots[1].IsEmpty();
	if (bHasWingman) StepDomain(Now, false, WingmanHistory);
	else WingmanHistory = {};
	if (Epoch != StepEpoch) return;
	if (!bHasGround) { GroundHistory = {}; NextGroundStepTime = Now; }
	else if (Now + UE_KINDA_SMALL_NUMBER >= NextGroundStepTime)
	{
		NextGroundStepTime = Now + GuLiCombatEffects::GroundProjectileStepSeconds;
		StepDomain(Now, true, GroundHistory);
	}
	if (Epoch == StepEpoch) Stats.LastStepMilliseconds = (FPlatformTime::Seconds() - Started) * 1000.0;
}

void UGuLiProjectilePoolSubsystem::StepDomain(const float Now, const bool bGround, FSimulationHistory& History,const FGuid* Group)
{
	const uint32 StepEpoch = Epoch;
	if (auto* Capture = GetWorld()->GetSubsystem<UGuLiPerformanceSubsystem>(); Capture && Capture->IsCapturing())
	{
		Capture->Record(bGround ? TEXT("Projectile.Commander5HzSteps") : TEXT("Projectile.Other30HzSteps"), 1);
		Capture->Record(bGround ? TEXT("Projectile.CommanderActivePerStep") : TEXT("Projectile.OtherActivePerStep"), DomainSlots[bGround ? 1 : 0].Num());
	}
	// Separate histories preserve the complete 200-ms relative target sweep for ground bullets.
	BuildSpatialIndex(Now, History);
	CandidateVisits.SetNumZeroed(Targets.Num(), EAllowShrinking::No);
	FCollisionQueryParams WorldParams(SCENE_QUERY_STAT(GuLiPooledLaser), false);
	// Build the ignore set once per simulation step, not once per projectile.
	for (const auto& Target : Snapshots) if (Target.CollisionActor.IsValid()) WorldParams.AddIgnoredActor(Target.CollisionActor.Get());
	SourceOnly.Reset();
	Ledger->GetSourceOnlySnapshots(SourceOnly);
	for (const auto& Source : SourceOnly) if (Source.CollisionActor.IsValid()) WorldParams.AddIgnoredActor(Source.CollisionActor.Get());
	FCollisionObjectQueryParams Objects; Objects.AddObjectTypesToQuery(ECC_WorldStatic); Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	const auto& Domain = DomainSlots[bGround ? 1 : 0];
	StepHandles.Reset(Domain.Num());
	for (const int32 Index : Domain)
	{
		if (Group && Slots[Index].HistoryGroup!=*Group) continue;
		auto& Handle = StepHandles.AddDefaulted_GetRef(); Handle.Slot = Index; Handle.Generation = Slots[Index].Generation; Handle.MatchEpoch = Epoch;
	}
	// StepHandles is separate from the active list, which can change during damage callbacks.
	for (int32 StepIndex = 0; StepIndex < StepHandles.Num() && Epoch == StepEpoch; ++StepIndex)
	{
		const auto Handle = StepHandles[StepIndex];
		if (!Matches(Handle)) continue;
		const FSlot& Slot = Slots[Handle.Slot];
		const auto& State = Slot.State;
		const float SampleTime = State.SampleTime;
		const float ExpiryTime = State.EndTime;
		const float EndTime = FMath::Min(Now, ExpiryTime);
		if (EndTime <= SampleTime) continue;
		// Snapshot only the query inputs. A hit callback can recycle or grow Slots.
		const auto Source = State.Source;
		const auto ContextSource = Slot.Context.Source;
		const auto SourceTeam = State.SourceTeam;
		const float SweepRadius = Slot.SweepRadius;
		const FVector Start = State.Location;
		const FVector End = FVector(State.LaunchLocation) + FVector(State.Velocity) * (EndTime - State.StartTime);
		const FBox Box = FBox(Start.ComponentMin(End), Start.ComponentMax(End)).ExpandBy(SweepRadius);
		const FIntVector Min = ProjectileGridCell(Box.Min), Max = ProjectileGridCell(Box.Max);
		const bool bVisitStamps = CVarProjectileVisitStamps.GetValueOnGameThread() != 0;
		OrderedCandidates.Reset(); Candidates.Reset();
		if (bVisitStamps)
		{
			if (++CandidateGeneration == 0)
			{
				for (auto& Visit : CandidateVisits) Visit = 0;
				++CandidateGeneration;
			}
		}
		{
			TRACE_CPUPROFILER_EVENT_SCOPE(GuLiProjectilePool_Candidates);
			FGuLiPerformanceScope Timing(GetWorld(), TEXT("Projectile.CandidatesMs"));
		for (int32 X = Min.X; X <= Max.X; ++X) for (int32 Y = Min.Y; Y <= Max.Y; ++Y) for (int32 Z = Min.Z; Z <= Max.Z; ++Z)
			if (const auto* CellTargets = SpatialGrid.Find(FIntVector(X, Y, Z))) for (const int32 Index : *CellTargets)
			{
				if (bVisitStamps)
				{
					if (CandidateVisits[Index] == CandidateGeneration) continue;
					CandidateVisits[Index] = CandidateGeneration;
					OrderedCandidates.Add(Index);
				}
				else Candidates.Add(Index);
			}
			// Retain the TSet's exact iteration order when the local rollback is selected.
			if (!bVisitStamps) for (const int32 Index : Candidates) OrderedCandidates.Add(Index);
		}
		double FirstAlpha = 2; int32 FirstTarget = INDEX_NONE;
		const float SnapshotSpan = Now - History.PreviousTime;
		const float StartAlpha = SnapshotSpan > UE_SMALL_NUMBER ? FMath::Clamp((SampleTime - History.PreviousTime) / SnapshotSpan, 0.0f, 1.0f) : 1;
		const float EndAlpha = SnapshotSpan > UE_SMALL_NUMBER ? FMath::Clamp((EndTime - History.PreviousTime) / SnapshotSpan, 0.0f, 1.0f) : 1;
		{
		TRACE_CPUPROFILER_EVENT_SCOPE(GuLiProjectilePool_NarrowPhase);
		FGuLiPerformanceScope Timing(GetWorld(), TEXT("Projectile.NarrowPhaseMs"));
		for (const int32 Index : OrderedCandidates)
		{
			const auto& Candidate = Targets[Index]; const auto& Target = Candidate.Snapshot;
			if (!Target.bAlive || (Target.Team == SourceTeam && Source.Kind != EGuLiTargetKind::Ship) || Target.Team == EGuLiTeam::Unassigned
				|| Target.Handle == Source || Target.Handle == ContextSource) continue;
			++Stats.CandidateChecks;
			// Both broad and narrow phases use the authored body center. Mass
			// Location is the ground movement anchor, below a torso-aimed bullet.
			const FVector TargetStart = FMath::Lerp(Candidate.Previous, Target.GetHitCenter(), StartAlpha);
			const FVector TargetEnd = FMath::Lerp(Candidate.Previous, Target.GetHitCenter(), EndAlpha);
			double Alpha;
			bool bContact;
            if (const auto* Hull=Source.Kind==EGuLiTargetKind::Ship?Cast<AGuLiStrikeShip>(Target.CollisionActor.Get()):nullptr)
            {
                float HitTime=0;
                bContact=Hull->IntersectHull(Start+Target.GetHitCenter()-TargetStart,End+Target.GetHitCenter()-TargetEnd,SweepRadius,HitTime);
                Alpha=HitTime;
            }
            else bContact=SphereContact(Start-TargetStart,(End-Start)-(TargetEnd-TargetStart),SweepRadius+Target.CollisionRadius,Alpha);
			if (bContact && (Alpha < FirstAlpha || (Alpha == FirstAlpha && Index < FirstTarget)))
			{
				FGuLiCombatTargetSnapshot Fresh;
				if (Ledger->TryGetTargetSnapshot(Target.Handle, Fresh) && Fresh.bAlive && Fresh.Team == Target.Team)
				{ FirstAlpha = Alpha; FirstTarget = Index; }
			}
		}
		}
		FHitResult Hit;
		bool bBlocked = false;
		{
			TRACE_CPUPROFILER_EVENT_SCOPE(GuLiProjectilePool_WorldSweep);
			FGuLiPerformanceScope Timing(GetWorld(), TEXT("Projectile.WorldSweepMs"));
			bBlocked = GetWorld()->SweepSingleByObjectType(Hit, Start, End, FQuat::Identity, Objects,
				FCollisionShape::MakeSphere(FMath::Max(1.0f, SweepRadius)), WorldParams) && Hit.Time <= FirstAlpha;
		}
		if (bBlocked)
		{
			Retire(Handle, EGuLiCombatEffectEndReason::Blocked, FMath::Lerp(Start, End, Hit.Time),
				FMath::Lerp(SampleTime, EndTime, Hit.Time));
		}
		else if (FirstTarget != INDEX_NONE)
		{
			const auto& Body=Targets[FirstTarget].Snapshot;
            const bool Friendly=Body.Team==SourceTeam;
            const FGuLiTargetHandle HitTarget=Body.Handle;
            Retire(Handle,Friendly?EGuLiCombatEffectEndReason::Blocked:EGuLiCombatEffectEndReason::Impact,
                FMath::Lerp(Start,End,FirstAlpha),FMath::Lerp(SampleTime,EndTime,FirstAlpha),Friendly?nullptr:&HitTarget);
		}
		else if (EndTime >= ExpiryTime) Retire(Handle, EGuLiCombatEffectEndReason::Expired, End, EndTime);
		else if (Matches(Handle))
		{
			auto& Confirmed = Slots[Handle.Slot].State;
			Confirmed.Location = End; Confirmed.SampleTime = EndTime;
			if (bGround)
			{
				++Confirmed.Sequence;
				const FGuLiCombatEffectState Published = Confirmed;
				OnState.Broadcast(Published, false);
			}
		}
	}
	if (Epoch == StepEpoch)
	{
		History.PreviousTargets.Reset(); History.PreviousTargets.Reserve(Targets.Num());
		for (const auto& Target : Targets) History.PreviousTargets.Add(Target.Snapshot.Handle, Target.Snapshot.GetHitCenter());
		History.PreviousTime = Now;
	}
}
