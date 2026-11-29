#include "Commander/UI/GuLiSceneUISourceRegistry.h"
#include "Network/GuLiNetworkSettings.h"
#include "Commander/Presentation/GuLiCommanderPresentationActor.h"
#include "Commander/Presentation/GuLiCommanderCameraPawn.h"
#include "Commander/Presentation/GuLiCommanderLODSubsystem.h"
#include "Gameplay/Stronghold/GuLiOutpostPresentationComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "TimerManager.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"

bool UGuLiSceneUISourceRegistry::ShouldCreateSubsystem(UObject* Outer) const
{
	const auto* World = Cast<UWorld>(Outer);
	return Super::ShouldCreateSubsystem(Outer) && World && World->IsGameWorld() && UGuLiNetworkSettings::CanPresent(World);
}
void UGuLiSceneUISourceRegistry::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	TRACE_CPUPROFILER_EVENT_SCOPE(GuLiSceneUI_InitialDiscovery);
	// Exactly one seed per World. Later actors and component rebuilds register through lifecycle hooks.
	for (TActorIterator<AActor> It(GetWorld()); It; ++It) { ++DiscoveryIterations; ActorSpawned(*It); }
	SpawnHandle = GetWorld()->AddOnActorSpawnedHandler(FOnActorSpawned::FDelegate::CreateUObject(this, &ThisClass::ActorSpawned));
}
void UGuLiSceneUISourceRegistry::Deinitialize()
{
	GetWorld()->RemoveOnActorSpawnedHandler(SpawnHandle);
	GetWorld()->GetTimerManager().ClearTimer(PendingTimer);
	for (const auto& Entry : Sources) if (auto* Actor = Cast<AActor>(Entry.Object.Get()))
		Actor->OnEndPlay.RemoveDynamic(this, &ThisClass::ActorEnded);
	Sources.Reset(); MembershipHistory.Reset(); Pending.Reset(); Super::Deinitialize();
}
void UGuLiSceneUISourceRegistry::ActorSpawned(AActor* Actor)
{
	if (!IsValid(Actor)) return;
	Actor->OnEndPlay.AddUniqueDynamic(this, &ThisClass::ActorEnded);
	// A pawn is retained even before its replicated identity arrives. The view decides whether to draw it.
	// The spectator camera's camera/frustum bounds are not a unit footprint.
	if (Actor->IsA<APawn>() && !Actor->IsA<AGuLiCommanderCameraPawn>())
		RegisterSource(Actor, EGuLiSceneUISourceKind::PawnRing);
	if (Actor->IsA<AGuLiCommanderPresentationActor>()) RegisterSource(Actor, EGuLiSceneUISourceKind::Presentation);
	RegisterSource(Actor, EGuLiSceneUISourceKind::OutlineActor);
	Pending.AddUnique(Actor);
	if (!GetWorld()->GetTimerManager().TimerExists(PendingTimer))
		PendingTimer = GetWorld()->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateUObject(this, &ThisClass::DiscoverPending));
}
void UGuLiSceneUISourceRegistry::DiscoverActor(AActor* Actor)
{
	if (!IsValid(Actor)) return;
	UGuLiCommanderLODSubsystem::NotifyActorChanged(Actor);
	// The spawn notification may precede construction of the actor's meshes and health component.
	NotifyOutlineMeshesChanged(Actor);
	if (auto* Halo = Actor->FindComponentByClass<UGuLiOutpostPresentationComponent>())
		RegisterSource(Halo, EGuLiSceneUISourceKind::OutpostHalo);
}
void UGuLiSceneUISourceRegistry::DiscoverPending()
{
	TArray<TWeakObjectPtr<AActor>> Work = MoveTemp(Pending); Pending.Reset(); PendingTimer.Invalidate();
	for (const auto& Actor : Work) DiscoverActor(Actor.Get());
}
void UGuLiSceneUISourceRegistry::ActorEnded(AActor* Actor, EEndPlayReason::Type)
{
	UGuLiCommanderLODSubsystem::ForgetActor(Actor);
	NotifyChildOutlines(Actor);
	RemoveSources(Actor,true);
}
void UGuLiSceneUISourceRegistry::RegisterSource(UObject* Source, const EGuLiSceneUISourceKind Kind)
{
	if (!IsValid(Source) || Source->IsTemplate() || Source->GetWorld() != GetWorld()) return;
	if (Sources.ContainsByPredicate([&](const auto& S) { return S.Object.Get() == Source && S.Kind == Kind; })) return;
	++ContentRevision;Sources.Add({Source,Kind,NextGeneration++,ContentRevision,ContentRevision,PoseRevision});
	RecordMembership({Source,Kind,EGuLiSceneUISourceAction::Added});
}
void UGuLiSceneUISourceRegistry::UnregisterSource(const UObject* Source)
{
	RemoveSources(Source,false);
}
void UGuLiSceneUISourceRegistry::RemoveSources(const UObject* Source,bool bIncludeOwnedComponents)
{
	const int32 Removed=Sources.RemoveAll([&](const FGuLiSceneUISource& Entry)
	{
		const auto* Object=Entry.Object.Get();
		const auto* Component=bIncludeOwnedComponents ? Cast<UActorComponent>(Object) : nullptr;
		if (Object && Object!=Source && (!Component || Component->GetOwner()!=Source)) return false;
		RecordMembership({Entry.Object,Entry.Kind,EGuLiSceneUISourceAction::Removed});
		return true;
	});
	if (Removed) { ++ContentRevision; ++PoseRevision; }
}
void UGuLiSceneUISourceRegistry::RecordMembership(const FGuLiSceneUISourceChange& Change)
{
	// Revision 1 is the initial empty registry. Revision 2 occupies slot zero.
	const int32 Slot=(MembershipRevision-1)%MembershipHistoryLimit;
	if (MembershipHistory.Num()<MembershipHistoryLimit) MembershipHistory.Add(Change);
	else MembershipHistory[Slot]=Change;
	++MembershipRevision;
}
bool UGuLiSceneUISourceRegistry::GetMembershipChanges(uint64 Since,TArray<FGuLiSceneUISourceChange>& Out) const
{
	Out.Reset();
	if (!Since || Since>MembershipRevision || MembershipRevision-Since>uint64(MembershipHistory.Num())) return false;
	Out.Reserve(int32(MembershipRevision-Since));
	for (;Since<MembershipRevision;++Since) Out.Add(MembershipHistory[(Since-1)%MembershipHistoryLimit]);
	return true;
}
void UGuLiSceneUISourceRegistry::NotifyChildOutlines(AActor* Parent)
{
	if (!Parent) return;
	TArray<AActor*> Children;
	Parent->GetAllChildActors(Children,true);
	for (auto* Child:Children)
		if (Child) RecordMembership({Child,EGuLiSceneUISourceKind::OutlineActor,EGuLiSceneUISourceAction::Changed});
}
void UGuLiSceneUISourceRegistry::NotifyChanged(UObject* Source, const EGuLiSceneUIChange Change)
{
	if (!IsValid(Source) || Source->IsTemplate() || Source->GetWorld() != GetWorld()) return;
	if (Change == EGuLiSceneUIChange::Membership)
	{
		auto* Actor=Cast<AActor>(Source);
		if (auto* Component=Cast<UActorComponent>(Source))
		{
			Actor=Component->GetOwner();
			if (Actor) RecordMembership({Actor,EGuLiSceneUISourceKind::OutlineActor,EGuLiSceneUISourceAction::Changed});
		}
		if (Actor) UGuLiCommanderLODSubsystem::NotifyActorChanged(Actor);
		NotifyChildOutlines(Actor);
	}
	if (Change == EGuLiSceneUIChange::Pose) ++PoseRevision; else ++ContentRevision;
	for (auto& Entry : Sources) if (Entry.Object.Get() == Source)
	{
		++Entry.Revision;
		if (Change==EGuLiSceneUIChange::Pose) ++Entry.PoseRevision;else ++Entry.ContentRevision;
		if (Change==EGuLiSceneUIChange::Membership)
			RecordMembership({Entry.Object,Entry.Kind,EGuLiSceneUISourceAction::Changed});
	}
}
void UGuLiSceneUISourceRegistry::GetSnapshot(TArray<FGuLiSceneUISource>& Out) const
{
	Out.Reset(Sources.Num()); for (const auto& S : Sources) if (S.Object.IsValid()) Out.Add(S);
}
void UGuLiSceneUISourceRegistry::Notify(UObject* Source, const EGuLiSceneUIChange Change)
{
	if (Source && Source->GetWorld()) if (auto* Registry = Source->GetWorld()->GetSubsystem<UGuLiSceneUISourceRegistry>())
		Registry->NotifyChanged(Source, Change);
}

void UGuLiSceneUISourceRegistry::NotifyOutlineMeshesChanged(AActor* Actor)
{
	if (!IsValid(Actor) || !Actor->GetWorld()) return;
	if (auto* Registry=Actor->GetWorld()->GetSubsystem<UGuLiSceneUISourceRegistry>())
		Registry->RecordMembership({Actor,EGuLiSceneUISourceKind::OutlineActor,EGuLiSceneUISourceAction::Changed});
}

uint64 UGuLiSceneUISourceRegistry::GetSourceRevision(const UObject* Source) const
{
	for (const auto& Entry : Sources) if (Entry.Object.Get() == Source) return Entry.Revision;
	return 0;
}

FString UGuLiSceneUISourceRegistry::GetRegistryStatsJson() const
{
 return FString::Printf(TEXT("{\"sources\":%d,\"discovery_iterations\":%llu,\"membership_revision\":%llu,\"content_revision\":%llu,\"pose_revision\":%llu}"),
 Sources.Num(), DiscoveryIterations, MembershipRevision, ContentRevision, PoseRevision);
}

uint64 UGuLiSceneUISourceRegistry::GetSourceRevision(const UObject* Source,EGuLiSceneUIChange Change) const
{
    for (const auto& Entry:Sources) if (Entry.Object.Get()==Source)
        return Change==EGuLiSceneUIChange::Pose?Entry.PoseRevision:Entry.ContentRevision;
    return 0;
}

void UGuLiSceneUISourceRegistry::GetSourceRevisions(const UObject* Source,uint64& Content,uint64& Pose) const
{
    Content=Pose=0;
    for (const auto& Entry:Sources) if (Entry.Object.Get()==Source)
    {Content=Entry.ContentRevision;Pose=Entry.PoseRevision;return;}
}
