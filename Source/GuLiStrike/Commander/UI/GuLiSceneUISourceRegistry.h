#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GuLiSceneUISourceRegistry.generated.h"

enum class EGuLiSceneUISourceKind : uint8 { PawnRing, OutpostHalo, Presentation, OutlineActor };
enum class EGuLiSceneUIChange : uint8 { Content, Pose, Membership };
enum class EGuLiSceneUISourceAction : uint8 { Added, Changed, Removed };

struct FGuLiSceneUISourceChange
{
	TWeakObjectPtr<UObject> Object;
	EGuLiSceneUISourceKind Kind;
	EGuLiSceneUISourceAction Action;
};

struct FGuLiSceneUISource
{
	TWeakObjectPtr<UObject> Object;
	EGuLiSceneUISourceKind Kind = EGuLiSceneUISourceKind::PawnRing;
	uint64 Generation = 0, Revision = 0, ContentRevision = 0, PoseRevision = 0;
};

/** World inventory only; selection, view team, materials and projection belong to LocalPlayer. */
UCLASS()
class GULISTRIKE_API UGuLiSceneUISourceRegistry final : public UWorldSubsystem
{
	GENERATED_BODY()
public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	void RegisterSource(UObject* Source, EGuLiSceneUISourceKind Kind);
	void UnregisterSource(const UObject* Source);
	void NotifyChanged(UObject* Source, EGuLiSceneUIChange Change = EGuLiSceneUIChange::Content);
	void GetSnapshot(TArray<FGuLiSceneUISource>& Out) const;
	// Each local view owns its cursor. A new view or one that missed history takes a snapshot.
	bool GetMembershipChanges(uint64 Since,TArray<FGuLiSceneUISourceChange>& Out) const;
	uint64 GetSourceRevision(const UObject* Source) const;
    uint64 GetSourceRevision(const UObject* Source,EGuLiSceneUIChange Change) const;
    void GetSourceRevisions(const UObject* Source,uint64& Content,uint64& Pose) const;
	uint64 GetMembershipRevision() const { return MembershipRevision; }
	uint64 GetContentRevision() const { return ContentRevision; }
	uint64 GetPoseRevision() const { return PoseRevision; }
	uint64 GetDiscoveryIterations() const { return DiscoveryIterations; }
	UFUNCTION(BlueprintPure, Category="Scene UI|Diagnostics") FString GetRegistryStatsJson() const;
	static void Notify(UObject* Source, EGuLiSceneUIChange Change = EGuLiSceneUIChange::Content);
	static void NotifyOutlineMeshesChanged(AActor* Actor);
private:
	void ActorSpawned(AActor* Actor);
	void DiscoverActor(AActor* Actor);
	void DiscoverPending();
	UFUNCTION() void ActorEnded(AActor* Actor, EEndPlayReason::Type Reason);
	void RemoveSources(const UObject* Source,bool bIncludeOwnedComponents);
	void RecordMembership(const FGuLiSceneUISourceChange& Change);
	void NotifyChildOutlines(AActor* Parent);
	TArray<FGuLiSceneUISource> Sources;
	static constexpr int32 MembershipHistoryLimit=512;
	TArray<FGuLiSceneUISourceChange> MembershipHistory;
	TArray<TWeakObjectPtr<AActor>> Pending;
	FDelegateHandle SpawnHandle;
	FTimerHandle PendingTimer;
	uint64 NextGeneration = 1, MembershipRevision = 1, ContentRevision = 1, PoseRevision = 1;
	uint64 DiscoveryIterations = 0;
};
