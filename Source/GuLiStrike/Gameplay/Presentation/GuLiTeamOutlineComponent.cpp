// Copyright Epic Games, Inc. All Rights Reserved.
#include "Gameplay/Presentation/GuLiTeamOutlineComponent.h"
#include "Commander/UI/GuLiSceneUISourceRegistry.h"
#include "Network/GuLiNetworkSettings.h"
#include "Battle/Combat/GuLiCombatDamageLedger.h"
#include "Components/SkinnedMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Actor.h"

UGuLiTeamOutlineComponent::UGuLiTeamOutlineComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	PrimaryComponentTick.TickInterval = 0.2f;
}

void UGuLiTeamOutlineComponent::BeginPlay()
{
	Super::BeginPlay();
	if (!UGuLiNetworkSettings::CanPresent(GetWorld())) return;
	HealthSource = GetOwner()->FindComponentByClass<UGuLiCombatHealthComponent>();
	SetComponentTickEnabled(HealthSource != nullptr);
	if (HealthSource) OutlineTeam = HealthSource->GetCombatTeam();
	RefreshMeshes();
}

void UGuLiTeamOutlineComponent::TickComponent(float DeltaTime, ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	const EGuLiTeam Team = HealthSource->GetCombatTeam();
	if (OutlineTeam != Team)
	{
		SetOutlineTeam(Team);
		return;
	}
	// Ship parts can be installed after BeginPlay; stencil setters only dirty on change.
	ApplyTeamStencil();
}

void UGuLiTeamOutlineComponent::SetOutlineTeam(EGuLiTeam NewTeam)
{
	if (OutlineTeam == NewTeam) return;
	OutlineTeam = NewTeam;
	if (!UGuLiNetworkSettings::CanPresent(GetWorld())) return;
	ApplyTeamStencil();
	UGuLiSceneUISourceRegistry::Notify(GetOwner(),EGuLiSceneUIChange::Membership);
}

void UGuLiTeamOutlineComponent::RefreshMeshes()
{
	if (!UGuLiNetworkSettings::CanPresent(GetWorld())) return;
	ApplyTeamStencil();
	UGuLiSceneUISourceRegistry::NotifyOutlineMeshesChanged(GetOwner());
}

void UGuLiTeamOutlineComponent::ApplyTeamStencil()
{
	TInlineComponentArray<UPrimitiveComponent*> Meshes(GetOwner());
	for (UPrimitiveComponent* Mesh : Meshes)
	{
		if (!Mesh->IsA<UStaticMeshComponent>() && !Mesh->IsA<USkinnedMeshComponent>()) continue;
		Mesh->SetCustomDepthStencilValue(static_cast<uint8>(OutlineTeam));
		Mesh->SetRenderCustomDepth(OutlineTeam != EGuLiTeam::Unassigned);
	}
}
