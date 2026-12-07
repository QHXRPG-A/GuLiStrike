#include "Gameplay/Vfx/GuLiVfxRegistrySubsystem.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "NiagaraSystem.h"
#include "Commander/Presentation/GuLiCommanderLODPolicy.h"

DEFINE_LOG_CATEGORY_STATIC(LogGuLiVfx, Log, All);

namespace
{
	UDataTable* LoadCatalog()
	{
		auto* Table = GetDefault<UGuLiVfxRegistrySettings>()->EffectsTable.LoadSynchronous();
		if (!Table || Table->GetRowStruct() != FGuLiStrikeVfxEffectsRow::StaticStruct())
		{
			UE_LOG(LogGuLiVfx, Error, TEXT("VFX catalog is missing or has the wrong row structure."));
			return nullptr;
		}
		return Table;
	}
}

bool UGuLiVfxRegistrySubsystem::IsValidScale(const FVector& Scale)
{
	return !Scale.ContainsNaN() && FMath::IsFinite(Scale.X) && FMath::IsFinite(Scale.Y)
		&& FMath::IsFinite(Scale.Z) && Scale.X > 0 && Scale.Y > 0 && Scale.Z > 0;
}

FVector UGuLiVfxRegistrySubsystem::ComposeScale(FVector BaseScale, FVector DynamicScale)
{
	const FVector Result = BaseScale * DynamicScale;
	return IsValidScale(BaseScale) && IsValidScale(DynamicScale) && IsValidScale(Result) ? Result : FVector::ZeroVector;
}

bool UGuLiVfxRegistrySubsystem::SameDefinition(const FGuLiStrikeVfxEffectsRow& A, const FGuLiStrikeVfxEffectsRow& B)
{
	return A.ResourcePath.ToSoftObjectPath() == B.ResourcePath.ToSoftObjectPath() && A.Scale == B.Scale
		&& A.ReducedResourcePath==B.ReducedResourcePath && A.MinimalResourcePath==B.MinimalResourcePath
		&& A.BatchResourcePath==B.BatchResourcePath && A.ReducedBatchResourcePath==B.ReducedBatchResourcePath && A.MinimalBatchResourcePath==B.MinimalBatchResourcePath
		&& A.TrailLengthCm==B.TrailLengthCm && A.TrailHoldSeconds==B.TrailHoldSeconds
		&& A.TrailFadeSeconds==B.TrailFadeSeconds && A.TrailBendCm==B.TrailBendCm
        && A.RadiusAtUnitScaleCm==B.RadiusAtUnitScaleCm;
}

bool UGuLiVfxRegistrySubsystem::ValidateDefinitions(const TArray<FGuLiStrikeVfxEffectsRow>& Rows, FString& Error)
{
	TSet<int32> Ids;
	for (int32 Index = 0; Index < Rows.Num(); ++Index)
	{
		const auto& Row = Rows[Index];
		if (Row.Id <= 0 || Ids.Contains(Row.Id) || Row.ResourcePath.IsNull() || !IsValidScale(Row.Scale)
            || !FMath::IsFinite(Row.RadiusAtUnitScaleCm) || Row.RadiusAtUnitScaleCm<0)
		{
			Error = FString::Printf(TEXT("Invalid/duplicate VFX ID, path or scale: %d"), Row.Id);
			return false;
		}
		for (int32 Other = 0; Other < Index; ++Other) if (SameDefinition(Row, Rows[Other]))
		{
			Error = FString::Printf(TEXT("Duplicate VFX resource and base scale: %d / %d"), Row.Id, Rows[Other].Id);
			return false;
		}
		Ids.Add(Row.Id);
		const bool bFiniteTrail = FMath::IsFinite(Row.TrailLengthCm) && FMath::IsFinite(Row.TrailHoldSeconds)
			&& FMath::IsFinite(Row.TrailFadeSeconds) && FMath::IsFinite(Row.TrailBendCm);
		const bool bNoTrail = Row.TrailLengthCm==0 && Row.TrailHoldSeconds==0 && Row.TrailFadeSeconds==0 && Row.TrailBendCm==0;
		const bool bValidTrail = Row.TrailLengthCm>=100 && Row.TrailLengthCm<=20000 && Row.TrailHoldSeconds>=0 && Row.TrailHoldSeconds<=1
			&& Row.TrailFadeSeconds>=.01f && Row.TrailFadeSeconds<=2 && Row.TrailBendCm>=0 && Row.TrailBendCm<=FMath::Min(500.f,Row.TrailLengthCm*.1f);
		if (!bFiniteTrail || (!bNoTrail && !bValidTrail)) { Error=FString::Printf(TEXT("Invalid persistent trail configuration: %d"),Row.Id); return false; }
	}
	Error.Reset();
	return true;
}

bool UGuLiVfxRegistrySubsystem::EnsureCatalog()
{
	if (bCatalogAttempted) return Catalog != nullptr;
	bCatalogAttempted = true;
	auto* Table = LoadCatalog();
	if (!Table) return false;
	TArray<FGuLiStrikeVfxEffectsRow> Rows;
	for (const auto& Pair : Table->GetRowMap()) Rows.Add(*reinterpret_cast<const FGuLiStrikeVfxEffectsRow*>(Pair.Value));
	FString Error;
	if (!ValidateDefinitions(Rows, Error))
	{
		UE_LOG(LogGuLiVfx, Error, TEXT("%s"), *Error);
		return false;
	}
	Catalog = Table;
	for (const auto& Row : Rows) Definitions.Add(Row.Id, Row);
	return true;
}

bool UGuLiVfxRegistrySubsystem::GetDefinition(int32 VfxId, FGuLiStrikeVfxEffectsRow& Definition)
{
	if (const auto* Found = FindDefinition(VfxId)) { Definition = *Found; return true; }
	Definition = {};
	return false;
}

const FGuLiStrikeVfxEffectsRow* UGuLiVfxRegistrySubsystem::FindDefinition(int32 VfxId)
{
	if (VfxId == 0) return nullptr;
	if (EnsureCatalog()) if (const auto* Found = Definitions.Find(VfxId)) return Found;
	if (!ReportedFailures.Contains(VfxId))
	{
		ReportedFailures.Add(VfxId);
		UE_LOG(LogGuLiVfx, Error, TEXT("Unknown VfxId %d; skipping presentation."), VfxId);
	}
	return nullptr;
}

#if WITH_EDITOR
bool UGuLiVfxRegistrySubsystem::ApplyReviewDefinition(const FGuLiStrikeVfxEffectsRow& Candidate)
{
	FGuLiStrikeVfxEffectsRow Current;
	if (!GetWorld() || GetWorld()->WorldType!=EWorldType::PIE || GetWorld()->GetNetMode()==NM_DedicatedServer
		|| !GetDefinition(Candidate.Id,Current) || Candidate.ResourcePath.IsNull() || Candidate.Scale!=Current.Scale) return false;
	Definitions.Add(Candidate.Id,Candidate); return true;
}
#endif

bool UGuLiVfxRegistrySubsystem::GetDefinitionWithoutWorld(int32 VfxId, FGuLiStrikeVfxEffectsRow& Definition)
{
	Definition = {};
	if (VfxId <= 0) return false;
	if (const auto* Table = LoadCatalog())
	{
		for (const auto& Pair : Table->GetRowMap())
		{
			const auto* Row = reinterpret_cast<const FGuLiStrikeVfxEffectsRow*>(Pair.Value);
			if (Row->Id == VfxId && IsValidScale(Row->Scale) && !Row->ResourcePath.IsNull()) { Definition = *Row; return true; }
		}
	}
	return false;
}

bool UGuLiVfxRegistrySubsystem::MatchesType(const UObject* Resource, const UClass* ExpectedClass)
{
	return IsValid(Resource) && ExpectedClass && Resource->IsA(ExpectedClass);
}

TSubclassOf<AActor> UGuLiVfxRegistrySubsystem::LoadActorClass(int32 VfxId, TSubclassOf<AActor> ExpectedBaseClass)
{
	UClass* Class = Cast<UClass>(LoadResource(VfxId, UClass::StaticClass()));
	if (Class && ExpectedBaseClass && Class->IsChildOf(ExpectedBaseClass)) return Class;
	if (Class) UE_LOG(LogGuLiVfx, Error, TEXT("VfxId %d resolves to an incompatible actor class; skipping presentation."), VfxId);
	return nullptr;
}

FSoftObjectPath UGuLiVfxRegistrySubsystem::ReservePreload(int32 VfxId)
{
	FGuLiStrikeVfxEffectsRow Row;
	if (!GetDefinition(VfxId, Row)) return {};
	const FSoftObjectPath Path = Row.ResourcePath.ToSoftObjectPath();
	Resources.FindOrAdd(Path);
	return Path;
}

UObject* UGuLiVfxRegistrySubsystem::ResolveResourcePath(const FSoftObjectPath& Path, bool bLoadIfNeeded) const
{
	// A reserved empty entry can be loading or unavailable. Neither case should block a combat frame.
	if (const auto* Cached = Resources.Find(Path))
		return *Cached ? Cached->Get() : Path.ResolveObject();
	return bLoadIfNeeded ? Path.TryLoad() : Path.ResolveObject();
}

UObject* UGuLiVfxRegistrySubsystem::LoadResource(int32 VfxId, TSubclassOf<UObject> ExpectedClass, bool LoadIfNeeded)
{
	if (!GetWorld() || GetWorld()->GetNetMode() == NM_DedicatedServer || !ExpectedClass) return nullptr;
	FGuLiStrikeVfxEffectsRow Definition;
	if (!GetDefinition(VfxId, Definition)) return nullptr;
	const auto Path = Definition.ResourcePath.ToSoftObjectPath();
	UObject* Object = ResolveResourcePath(Path, LoadIfNeeded);
	if (!MatchesType(Object, ExpectedClass))
	{
		if (Object || (LoadIfNeeded && !Resources.Contains(Path))) UE_LOG(LogGuLiVfx, Error, TEXT("VfxId %d (%s) cannot resolve as %s; skipping presentation."),
			VfxId, *Path.ToString(), *ExpectedClass->GetName());
		return nullptr;
	}
	Resources.Add(Path, Object);
	return Object;
}

UObject* UGuLiVfxRegistrySubsystem::Resolve(const UObject* Context, int32 VfxId, UClass* ExpectedClass, bool LoadIfNeeded)
{
	if (const UWorld* World = Context ? Context->GetWorld() : nullptr)
		if (auto* Registry = World->GetSubsystem<UGuLiVfxRegistrySubsystem>()) return Registry->LoadResource(VfxId, ExpectedClass, LoadIfNeeded);
#if WITH_EDITOR
	FGuLiStrikeVfxEffectsRow Definition;
	if (GetDefinitionWithoutWorld(VfxId, Definition))
	{
		UObject* Object = LoadIfNeeded ? Definition.ResourcePath.LoadSynchronous() : Definition.ResourcePath.Get();
		if (MatchesType(Object, ExpectedClass)) return Object;
		UE_LOG(LogGuLiVfx, Error, TEXT("VfxId %d has missing resource or wrong resource type."), VfxId);
	}
#endif
	return nullptr;
}

bool UGuLiVfxRegistrySubsystem::Query(const UObject* Context, int32 VfxId, FGuLiStrikeVfxEffectsRow& Definition)
{
	if (const UWorld* World = Context ? Context->GetWorld() : nullptr)
		if (auto* Registry = World->GetSubsystem<UGuLiVfxRegistrySubsystem>()) return Registry->GetDefinition(VfxId, Definition);
	return GetDefinitionWithoutWorld(VfxId, Definition);
}

void UGuLiVfxRegistrySubsystem::Deinitialize()
{
	Resources.Reset(); Definitions.Reset(); Catalog = nullptr; ReportedFailures.Reset(); bCatalogAttempted = false;
	Super::Deinitialize();
}

UNiagaraSystem* UGuLiVfxRegistrySubsystem::LoadNiagaraForLOD(int32 VfxId, EGuLiCommanderLODLevel Level,
	bool bBatch, bool bLoadIfNeeded, int32* OutFallbacks)
{
	if (OutFallbacks) *OutFallbacks=0;
	if (!GetWorld() || GetWorld()->GetNetMode()==NM_DedicatedServer) return nullptr;
	FGuLiStrikeVfxEffectsRow Row; if (!GetDefinition(VfxId,Row)) return nullptr;
	const TSoftObjectPtr<UObject> Paths[3]={bBatch ? Row.BatchResourcePath : Row.ResourcePath,
		bBatch ? Row.ReducedBatchResourcePath : Row.ReducedResourcePath, bBatch ? Row.MinimalBatchResourcePath : Row.MinimalResourcePath};
	for (int32 Index=FMath::Clamp(int32(Level),0,2); Index>=0; --Index)
	{
		const auto Path=Paths[Index].ToSoftObjectPath();
		UObject* Object = Path.IsNull() ? nullptr : ResolveResourcePath(Path, bLoadIfNeeded);
		if (auto* System=Cast<UNiagaraSystem>(Object)) { Resources.Add(Path,System); return System; }
		if (OutFallbacks) ++*OutFallbacks;
	}
	return nullptr;
}

float UGuLiVfxRegistrySubsystem::NiagaraFloat(const UNiagaraSystem* System, FName Name, float DefaultValue)
{
	if (!System) return DefaultValue;
	const FNiagaraVariable Var(FNiagaraTypeDefinition::GetFloatDef(),Name);
	const auto& Store=System->GetExposedParameters();
	if (Store.IndexOf(Var)==INDEX_NONE) return DefaultValue;
	const float Value=Store.GetParameterValue<float>(Var);
	return FMath::IsFinite(Value) ? Value : DefaultValue;
}

FVector GuLiVfx::Scale(const UObject* Context, int32 VfxId, const FVector& DynamicScale)
{
	if (const UWorld* World = Context ? Context->GetWorld() : nullptr)
		if (auto* Registry = World->GetSubsystem<UGuLiVfxRegistrySubsystem>())
		{
			const auto* Row = Registry->FindDefinition(VfxId);
			return Row ? UGuLiVfxRegistrySubsystem::ComposeScale(Row->Scale, DynamicScale) : FVector::ZeroVector;
		}
	FGuLiStrikeVfxEffectsRow Definition;
	return UGuLiVfxRegistrySubsystem::GetDefinitionWithoutWorld(VfxId, Definition)
		? UGuLiVfxRegistrySubsystem::ComposeScale(Definition.Scale, DynamicScale) : FVector::ZeroVector;
}

FSoftObjectPath GuLiVfx::Path(const UObject* Context, int32 VfxId)
{
	FGuLiStrikeVfxEffectsRow Definition;
	return UGuLiVfxRegistrySubsystem::Query(Context, VfxId, Definition) ? Definition.ResourcePath.ToSoftObjectPath() : FSoftObjectPath();
}
