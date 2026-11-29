#include "Commander/UI/GuLiSceneUIWidget.h"
#include "Commander/UI/GuLiGroundSceneUIState.h"
#include "Commander/Presentation/GuLiCommanderLODSubsystem.h"
#include "Commander/UI/GuLiSceneUISourceRegistry.h"
#include "Gameplay/Performance/GuLiPerformanceSubsystem.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "Commander/UI/GuLiSceneUITypes.h"
#include "Commander/UI/GuLiCommanderHealthBarRenderer.h"
#include "Commander/UI/GuLiHealthBarLayout.h"
#include "UI/GuLiSegmentedHealthBar.h"
#include "Commander/Framework/GuLiCommanderPlayerController.h"
#include "Commander/Framework/GuLiCommanderNetSyncComponent.h"
#include "Commander/Presentation/GuLiCommanderPresentationActor.h"
#include "Commander/Network/GuLiSoldierStateReplicator.h"
#include "Commander/Presentation/GuLiCommanderRouteLineComponent.h"
#include "Commander/Presentation/GuLiCommanderCameraPawn.h"
#include "Commander/Presentation/GuLiCommanderOverviewSubsystem.h"
#include "Battle/Framework/GuLiBattlePlayerState.h"
#include "Battle/Combat/GuLiCombatDamageLedger.h"
#include "Gameplay/Presentation/GuLiLocalTeamColors.h"
#include "Gameplay/Units/GuLiExternalUnitControlComponent.h"
#include "Gameplay/Units/GuLiEngineeringTravelComponent.h"
#include "Gameplay/Presentation/GuLiEngineeringPoseComponent.h"
#include "Gameplay/Stronghold/GuLiOutpostPresentationComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/Pawn.h"
#include "Gameplay/Building/GuLiBuildingPlacementComponent.h"
#include "Gameplay/Building/GuLiBuildingPlacementPreview.h"
#include "Gameplay/Ship/UI/GuLiShipWorldHUDComponent.h"
#include "Gameplay/Ship/GuLiStrikeShip.h"
#include "Gameplay/Ship/Aiming/GuLiXuntianGunnery.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/MeshComponent.h"
#include "Engine/SceneCapture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/Texture2D.h"
#include "Engine/LocalPlayer.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "SceneView.h"
#include "Styling/CoreStyle.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Framework/Application/SlateApplication.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SInvalidationPanel.h"
#include "Gameplay/Performance/GuLiHotspotOptions.h"
#include "SlateMaterialBrush.h"
#include "GuLiStrike.h"
#include "HAL/IConsoleManager.h"

static TAutoConsoleVariable<int32> CVarSceneUIProjectionCache(TEXT("gs.SceneUI.ProjectionCache"),1,TEXT("0 rebuilds the leaf geometry every paint for comparison."));
static TAutoConsoleVariable<int32> CVarSceneUISplitLeaves(TEXT("gs.SceneUI.SplitLeaves"),1,TEXT("Separate world geometry, HUD, render targets and world panels. Resolved when the widget is constructed."));
static TAutoConsoleVariable<int32> CVarSceneUIIndexedGeometry(TEXT("gs.SceneUI.IndexedGeometry"),1,TEXT("Share ring and quad vertices without changing triangles. 0 selects expanded vertices for comparison."));
static TAutoConsoleVariable<int32> CVarSceneUIOptimizedPaint(TEXT("gs.SceneUI.OptimizedPaint"),1,TEXT("Skip geometry preparation on a cache hit. 0 retains the comparison traversal."));

struct FGuLiSceneUIWidgetData
{
	enum class EShape : uint8 { Line, Rect, Disc, Image, Text, WorldLine };
	struct FShape
	{
		EShape Kind = EShape::Line;
		FVector2D A = FVector2D::ZeroVector, B = FVector2D::ZeroVector;
		FVector WorldA = FVector::ZeroVector, WorldB = FVector::ZeroVector;
		FLinearColor Color = FLinearColor::White;
		float Width = 1;
		TWeakObjectPtr<UTexture2D> Texture;
		FString Text;
		bool operator==(const FShape& R) const { return Kind==R.Kind && A==R.A && B==R.B && WorldA==R.WorldA && WorldB==R.WorldB && Color==R.Color && Width==R.Width && Texture==R.Texture && Text==R.Text; }
	};
	struct FBatch { TArray<FSlateVertex> Vertices; TArray<SlateIndex> Indices; };
	struct FGeometryCache
	{
		uint64 CachedRevision = 0;
		FMatrix CachedMatrix = FMatrix::Identity;
		FIntRect CachedRect, CachedViewRect;
		FVector2D CachedSize = FVector2D::ZeroVector;
		FSlateRenderTransform CachedTransform;
		FVector4f CachedUIRange = FVector4f(0,0,0,0);
		bool bCachedIndexed = false;
		uint64 Builds = 0, Hits = 0, Submissions = 0;
		TArray<TSharedPtr<FBatch>> Batches;
	};
	TArray<FShape> HUDShapes, PendingHUDShapes;
	uint64 ContentRevision = 1, WorldRevision = 1, HUDRevision = 1, SurfaceRevision = 1, BackgroundRevision = 1;
	FGeometryCache GeometryCaches[5];
    FGeometryCache TickView;
    bool HasTickView=false;
	int32 ObservedIndexedGeometry = -1, ObservedProjectionCache = -1;
    uint64 PaintCalls[5]={},InvalidationCalls[5]={};
	bool bPendingHUD = false;
	struct FHalo { FVector Center; FVector2D Radii; EGuLiTeam Team;
		bool operator==(const FHalo& R) const { return Center==R.Center && Radii==R.Radii && Team==R.Team; } };
	FTransform PlacementTransform; FVector PlacementExtent = FVector::ZeroVector;
	TArray<TPair<FVector, FVector>> PlacementLocalLines;
	bool bPlacementValid = false, bOverview = false;
    TOptional<bool> LastPlacementTint;
	TArray<FGuLiSceneUIRing> ActorRings;
    FGuLiSceneUIPositionCache RingPositions;
	FGuLiSceneUIPositionCache UnitRingPositions;
    double LastRingSample=-1;
	TArray<FHalo> Halos;
	uint64 HUDFrame = MAX_uint64;
	TArray<FGuLiSceneUIRing> Rings;
	TArray<FGuLiSceneUIHealthBar> Bars;
	FGuLiHealthBarLayout BarLayout;
	// Rings, routes and other world primitives can invalidate the world layer while every bar is stationary.
	struct FWorldBarCache
	{
		GuLiHealthGrid::FMeshBatch Mesh;
		FMatrix Matrix = FMatrix::Identity;
		FSlateRenderTransform Transform;
		FVector2D Scale = FVector2D::ZeroVector;
		FBox2D Viewport{ForceInit};
		float DPI = 0;
		bool bOverview = false;
		uint64 Revision = MAX_uint64, Builds = 0, Hits = 0, Submissions = 0;
		bool Begin(const FMatrix& Camera, const GuLiHealthGrid::FCanvas& Canvas, uint64 Inputs,
			float Pixel, bool Overview, bool AllowReuse)
		{
			if (AllowReuse && Revision==Inputs && Matrix.Equals(Camera,0) && Transform==Canvas.Transform && Scale==Canvas.Scale
				&& Viewport==Canvas.Clip && DPI==Pixel && bOverview==Overview)
			{ ++Hits; return false; }
			Revision=Inputs; Matrix=Camera; Transform=Canvas.Transform; Scale=Canvas.Scale; Viewport=Canvas.Clip;
			DPI=Pixel; bOverview=Overview;
			Mesh.Reset(); ++Builds; return true;
		}
	} WorldBarCache;
	uint64 BarRevision = 0;
	FGuLiWorldHealthBars WorldBars;
	TMap<TWeakObjectPtr<const UObject>, FGuLiSceneUIHealthBar> PilotActorBars;
	TMap<uint32, FGuLiSceneUIHealthBar> PilotSoldierBars;
	decltype(PilotActorBars) NextPilotActors;
	decltype(PilotSoldierBars) NextPilotSoldiers;
	uint64 PilotVitalRevision = 0;
	bool bPilotActive = false;
	TArray<FGuLiSceneUIHealthBar> OverviewBars;
	TArray<FGuLiSceneUIHealthBar> GroundBars;
	TArray<FGuLiSceneUILine> Routes;
	TArray<FGuLiSceneUIWorldWidget> WorldWidgets;
	TSharedPtr<FSlateMaterialBrush> OutlineBrush;
	TArray<FGuLiSceneUISourceChange> SourceChanges;
	TArray<TWeakObjectPtr<AGuLiCommanderPresentationActor>> PresentationSources;
	TSet<TWeakObjectPtr<UObject>> OutlineActors, DirtyOutlineActors;
	TMap<TWeakObjectPtr<UObject>,TWeakObjectPtr<UGuLiCombatHealthComponent>> HealthByActor;
	TMap<TWeakObjectPtr<UObject>,TArray<TWeakObjectPtr<UPrimitiveComponent>>> OutlineMeshes;
	EGuLiTeam OutlineTeam=EGuLiTeam::Unassigned;
	TWeakObjectPtr<AActor> OutlineViewTarget;
	uint32 WorldUIDetailed = 0, WorldUICulled = 0;
	float OutlineMaximumDistance = 0;
	TSharedPtr<FSlateMaterialBrush> PlacementBrush;
	TMap<TWeakObjectPtr<UTexture>, TSharedPtr<FSlateMaterialBrush>> SurfaceBrushes;
};

class SGuLiSceneUI final : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SGuLiSceneUI) : _Part(EGuLiSceneUIPaintPart::Combined) {}
		SLATE_ARGUMENT(TWeakObjectPtr<UGuLiSceneUIWidget>, Owner)
		SLATE_ARGUMENT(EGuLiSceneUIPaintPart, Part)
	SLATE_END_ARGS()
	void Construct(const FArguments& Args) { Owner = Args._Owner; Part = Args._Part; }
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }
	virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&,
		FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle&, bool) const override
	{
		if (auto* Widget = Owner.Get()) Widget->PaintSceneUI(Geometry, Elements, Layer, Part);
		return Layer + 2;
	}
private:
	TWeakObjectPtr<UGuLiSceneUIWidget> Owner;
	EGuLiSceneUIPaintPart Part = EGuLiSceneUIPaintPart::Combined;
};

/** SPanel paints children with the same base layer, preserving the original 0/1/2 ordering. */
class SGuLiSceneUIPanel final : public SOverlay
{
public:
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Culling,
		FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override
	{ return SPanel::OnPaint(Args, Geometry, Culling, Elements, Layer, Style, bEnabled); }
};

namespace
{
FLinearColor Opaque(FLinearColor Color) { Color.A = 1; return Color; }

bool ClipLine(const FMatrix& Matrix, const FVector& Start, const FVector& End, FVector4& P, FVector4& Q)
{
	P=Matrix.TransformFVector4(FVector4(Start,1)); Q=Matrix.TransformFVector4(FVector4(End,1));
	for (int32 Plane=0; Plane<6; ++Plane)
	{
		auto Distance=[Plane](const FVector4& V) { switch (Plane) { case 0: return V.W+V.X; case 1: return V.W-V.X;
			case 2: return V.W+V.Y; case 3: return V.W-V.Y; case 4: return V.W-V.Z; default: return V.Z; } };
		const double D=Distance(P), E=Distance(Q);
		if (D<0 && E<0) return false;
		if ((D<0)!=(E<0)) { const auto Cut=FMath::Lerp(P,Q,D/(D-E)); if (D<0) P=Cut; else Q=Cut; }
	}
	return P.W>.00001 && Q.W>.00001;
}

/** Project once per view; clip in homogeneous space before division, including the near plane. */
struct FViewBatch
{
	const FGeometry& Geometry;
	FSlateWindowElementList& Elements;
	FGuLiSceneUIWidgetData::FGeometryCache& Data;
	FSceneViewProjectionData Projection;
	FMatrix Matrix;
	FConvexVolume Frustum;
	FVector2D Scale, Inset;
	FIntRect Rect;
	FVector4f UIRange = FVector4f(0,0,0,0);
	float DetailOpacity = 1;
	uint32 WorldUIDetailed = 0, WorldUICulled = 0;
	int32 BatchIndex = 0, Layer;
	bool bBuild = true, bFullyContained = false, bIndexed = false, bOptimizedPaint = false;
	FSlateResourceHandle White;

	FViewBatch(const FGeometry& InGeometry, FSlateWindowElementList& InElements,
		FGuLiSceneUIWidgetData::FGeometryCache& InData, uint64 Revision, const FSceneViewProjectionData& InProjection, int32 InLayer,
		const FVector4f& InUIRange = FVector4f(0,0,0,0))
		: Geometry(InGeometry), Elements(InElements), Data(InData), Projection(InProjection), UIRange(InUIRange), Layer(InLayer)
	{
		Matrix = Projection.ComputeViewProjectionMatrix();
		GetViewFrustumBounds(Frustum, Matrix, true);
		Rect = Projection.GetConstrainedViewRect();
		const auto ViewRect = Projection.GetViewRect();
		Scale = Geometry.GetLocalSize() / FVector2D(FMath::Max(1, ViewRect.Width()), FMath::Max(1, ViewRect.Height()));
		Inset = FVector2D(Rect.Min - ViewRect.Min);
		White = FSlateApplication::Get().GetRenderer()->GetResourceHandle(*FCoreStyle::Get().GetBrush("WhiteBrush"));
		bIndexed = CVarSceneUIIndexedGeometry.GetValueOnGameThread() != 0;
		bOptimizedPaint = CVarSceneUIOptimizedPaint.GetValueOnGameThread() != 0;
		bBuild = !CVarSceneUIProjectionCache.GetValueOnGameThread() || Data.CachedRevision != Revision || !Data.CachedMatrix.Equals(Matrix, 0)
			|| Data.CachedRect != Rect || Data.CachedViewRect != ViewRect || Data.CachedSize != Geometry.GetLocalSize()
			|| !(Data.CachedTransform == Geometry.GetAccumulatedRenderTransform()) || Data.bCachedIndexed != bIndexed
			|| Data.CachedUIRange != UIRange;
		if (bBuild)
		{
			++Data.Builds;
			for (auto& Batch : Data.Batches) { Batch->Vertices.Reset(); Batch->Indices.Reset(); }
			Data.CachedRevision = Revision; Data.CachedMatrix = Matrix;
			Data.CachedRect = Rect; Data.CachedViewRect = ViewRect; Data.CachedSize = Geometry.GetLocalSize();
			Data.CachedTransform = Geometry.GetAccumulatedRenderTransform();
			Data.bCachedIndexed = bIndexed;
			Data.CachedUIRange = UIRange;
		}
		else ++Data.Hits;
	}
	float WorldUIOpacity(const FVector& Center,float Radius,bool bImportant=false)
	{
		float Opacity=1;
		if (UIRange.Y>UIRange.X && !bImportant && !Center.ContainsNaN() && FMath::IsFinite(Radius) && Radius>=0)
		{
			// The ordinary near-detail band is shared with the world LOD policy.
			// Fade across its existing hold range, rather than popping at one distance.
			const double Distance=FMath::Max(0.,FVector::Distance(Center,Projection.ViewOrigin)-Radius);
			Opacity=float(FMath::Clamp((UIRange.Y-Distance)/(UIRange.Y-UIRange.X),0.,1.));
			if (Radius>0 && UIRange.Z>UIRange.W)
			{
				const double Screen=Radius/FMath::Max(1.,Distance)*FMath::Max(Projection.ProjectionMatrix.M[0][0],Projection.ProjectionMatrix.M[1][1]);
				Opacity=FMath::Min(Opacity,float(FMath::Clamp((Screen-UIRange.W)/(UIRange.Z-UIRange.W),0.,1.)));
			}
		}
		if (Opacity>0) ++WorldUIDetailed;else ++WorldUICulled;
		return Opacity;
	}
	FColor GeometryTint(const FLinearColor& Color) const
	{
		// Ordinary SceneUI remains opaque. Only the explicit distance LOD fades
		// its world-detail band; HUD, selected feedback and other primitives keep it.
		auto Tint=Opaque(Color);Tint.A=DetailOpacity;return Tint.ToFColorSRGB();
	}

	FVector2D ToPixels(const FVector4& P) const
	{ return Inset + FVector2D((P.X / P.W * .5 + .5) * Rect.Width(), (.5 - P.Y / P.W * .5) * Rect.Height()); }
	bool Project(const FVector& World, FVector2D& Pixels) const
	{
		const FVector4 P = Matrix.TransformFVector4(FVector4(World, 1));
		if (P.W <= .00001 || P.Z > P.W || P.Z < 0) return false;
		Pixels = ToPixels(P);
		return !Pixels.ContainsNaN();
	}
	FGuLiSceneUIWidgetData::FBatch& WritableBatch(int32 VertexCount)
	{
		if (BatchIndex >= Data.Batches.Num()) Data.Batches.Add(MakeShared<FGuLiSceneUIWidgetData::FBatch>());
		if (Data.Batches[BatchIndex]->Vertices.Num() + VertexCount > 60000)
		{
			++BatchIndex;
			if (BatchIndex >= Data.Batches.Num()) Data.Batches.Add(MakeShared<FGuLiSceneUIWidgetData::FBatch>());
		}
		return *Data.Batches[BatchIndex];
	}
	void Triangle(const FVector2D& A, const FVector2D& B, const FVector2D& C, const FLinearColor& Color)
	{
		if (!bBuild || Color.A <= 0) return;
		auto& Batch = WritableBatch(3);
		const int32 First = Batch.Vertices.Num();
		const FColor Tint = GeometryTint(Color);
		for (const auto& P : {A, B, C})
			Batch.Vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(
				Geometry.GetAccumulatedRenderTransform(), FVector2f(P * Scale), FVector2f::ZeroVector, Tint));
		Batch.Indices.Add(First); Batch.Indices.Add(First + 1); Batch.Indices.Add(First + 2);
	}
	void Quad(const FVector2D& A, const FVector2D& B, const FVector2D& C, const FVector2D& D, const FLinearColor& Color)
	{
		if (!bIndexed) { Triangle(A,B,C,Color); Triangle(A,C,D,Color); return; }
		if (!bBuild || Color.A <= 0) return;
		auto& Batch = WritableBatch(4);
		const int32 First = Batch.Vertices.Num();
		const FColor Tint = GeometryTint(Color);
		for (const auto& P : {A,B,C,D})
			Batch.Vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(
				Geometry.GetAccumulatedRenderTransform(), FVector2f(P * Scale), FVector2f::ZeroVector, Tint));
		for (const int32 Offset : {0,1,2,0,2,3}) Batch.Indices.Add(First+Offset);
	}
	void WorldTriangle(const FVector& A, const FVector& B, const FVector& C, const FLinearColor& Color)
	{
		if (!bBuild) return;
		if (bFullyContained)
		{
			const auto P = Matrix.TransformFVector4(FVector4(A,1)), Q = Matrix.TransformFVector4(FVector4(B,1)), R = Matrix.TransformFVector4(FVector4(C,1));
			if (P.W > .00001 && Q.W > .00001 && R.W > .00001) Triangle(ToPixels(P), ToPixels(Q), ToPixels(R), Color);
			return;
		}
		TArray<FVector4, TInlineAllocator<16>> Points, Output;
		for (const auto& P : {A, B, C}) Points.Add(Matrix.TransformFVector4(FVector4(P, 1)));
		for (int32 Plane = 0; Plane < 6 && !Points.IsEmpty(); ++Plane)
		{
			auto Distance = [Plane](const FVector4& P)
			{
				switch (Plane) { case 0: return P.W + P.X; case 1: return P.W - P.X;
				case 2: return P.W + P.Y; case 3: return P.W - P.Y; case 4: return P.W - P.Z; default: return P.Z; }
			};
			Output.Reset();
			FVector4 Previous = Points.Last(); double Prev = Distance(Previous);
			for (const auto& Current : Points)
			{
				const double Next = Distance(Current);
				if ((Prev >= 0) != (Next >= 0)) Output.Add(FMath::Lerp(Previous, Current, Prev / (Prev - Next)));
				if (Next >= 0) Output.Add(Current);
				Previous = Current; Prev = Next;
			}
			Points = Output;
		}
		for (int32 I = 1; I + 1 < Points.Num(); ++I)
			if (Points[0].W > .00001 && Points[I].W > .00001 && Points[I + 1].W > .00001)
				Triangle(ToPixels(Points[0]), ToPixels(Points[I]), ToPixels(Points[I + 1]), Color);
	}
	void Line(FVector2D A, FVector2D B, float Width, const FLinearColor& Color)
	{
		if ((bOptimizedPaint && !bBuild) || Color.A <= 0) return;
		const FVector2D D = (B - A).GetSafeNormal(), N(-D.Y * Width * .5, D.X * Width * .5);
		Quad(A - N, A + N, B + N, B - N, Color);
	}
	void WorldLine(const FVector& A, const FVector& B, float Width, const FLinearColor& Color)
	{
		if (!bBuild) return;
		FVector4 P,Q;
		if (ClipLine(Matrix,A,B,P,Q)) Line(ToPixels(P),ToPixels(Q),Width,Color);
	}
	void Box(FVector2D Position, FVector2D Size, FLinearColor Color)
	{
		if (!bBuild || Position.X + Size.X < Inset.X || Position.Y + Size.Y < Inset.Y
			|| Position.X > Inset.X + Rect.Width() || Position.Y > Inset.Y + Rect.Height()) return;
		Quad(Position, Position + FVector2D(Size.X, 0), Position + Size, Position + FVector2D(0, Size.Y), Color);
	}
	void Ring(const FGuLiSceneUIRing& R, const FLinearColor& Color)
	{
		if (!bBuild || Color.A <= 0 || R.OuterRadiusCm <= 0) return;
		bool bInside = false;
		// Selected ticks extend 50 cm beyond the ring, with a ten-centimeter half width.
		if (!Frustum.IntersectSphere(R.Center, R.OuterRadiusCm + 60, bInside)) return;
		TGuardValue<bool> Contained(bFullyContained, bInside);
		static const TArray<FVector> Directions = []
		{
			TArray<FVector> Result;
			for (int32 I=0; I<GuLiSceneUI::RingSegments; ++I)
			{ const double A = I * 2.0 * PI / GuLiSceneUI::RingSegments; Result.Add(FVector(FMath::Cos(A), FMath::Sin(A), 0)); }
			return Result;
		}();
		const float Inner = FMath::Max(0.f, R.OuterRadiusCm - GuLiSceneUI::RingWidthCm);
		if (bInside)
		{
			FVector2D InnerPoints[GuLiSceneUI::RingSegments], OuterPoints[GuLiSceneUI::RingSegments];
			for (int32 I=0; I<Directions.Num(); ++I)
			{
				const auto A=Matrix.TransformFVector4(FVector4(R.Center+Directions[I]*Inner,1));
				const auto B=Matrix.TransformFVector4(FVector4(R.Center+Directions[I]*R.OuterRadiusCm,1));
				if (A.W<=.00001 || B.W<=.00001) return;
				InnerPoints[I]=ToPixels(A); OuterPoints[I]=ToPixels(B);
			}
			if (bIndexed)
			{
				auto& Batch = WritableBatch(2*Directions.Num());
				const int32 First = Batch.Vertices.Num();
				const FColor Tint = GeometryTint(Color);
				for (int32 I=0; I<Directions.Num(); ++I)
					for (const auto& P : {InnerPoints[I],OuterPoints[I]})
						Batch.Vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(
							Geometry.GetAccumulatedRenderTransform(), FVector2f(P*Scale), FVector2f::ZeroVector, Tint));
				for (int32 I=0; I<Directions.Num(); ++I)
				{
					const int32 J=(I+1)%Directions.Num();
					for (const int32 Offset : {2*I,2*I+1,2*J+1,2*I,2*J+1,2*J}) Batch.Indices.Add(First+Offset);
				}
			}
			else for (int32 I=0; I<Directions.Num(); ++I)
			{ const int32 J=(I+1)%Directions.Num(); Triangle(InnerPoints[I],OuterPoints[I],OuterPoints[J],Color); Triangle(InnerPoints[I],OuterPoints[J],InnerPoints[J],Color); }
		}
		else for (int32 I=0; I<Directions.Num(); ++I)
		{
			const FVector A=Directions[I], B=Directions[(I+1)%Directions.Num()];
			WorldTriangle(R.Center+A*Inner,R.Center+A*R.OuterRadiusCm,R.Center+B*R.OuterRadiusCm,Color);
			WorldTriangle(R.Center+A*Inner,R.Center+B*R.OuterRadiusCm,R.Center+B*Inner,Color);
		}
		if (R.bSelected) for (int32 I : {0, 16, 32, 48})
		{
			const FVector D = Directions[I], N(-D.Y*10, D.X*10, 0);
			const FVector A = R.Center + D*(R.OuterRadiusCm+10), B = A+D*40;
			WorldTriangle(A-N, A+N, B+N, Color); WorldTriangle(A-N, B+N, B-N, Color);
		}
	}
	void Submit()
	{
		++Data.Submissions;
		for (const auto& Batch : Data.Batches) if (!Batch->Vertices.IsEmpty())
			FSlateDrawElement::MakeCustomVerts(Elements, Layer, White, Batch->Vertices, Batch->Indices, nullptr, 0, 0);
	}
	void WidgetSurface(const FGuLiSceneUIWorldWidget& W, const FSlateResourceHandle& Resource)
	{
		struct FClipVertex { FVector4 P; FVector2D UV; };
		TArray<FClipVertex, TInlineAllocator<16>> Points, Output;
		for (const FVector2D UV : {FVector2D(0,0), FVector2D(0,1), FVector2D(1,1), FVector2D(1,0)})
		{
			const FVector Local(0, (W.Pivot.X-UV.X)*W.Size.X, (W.Pivot.Y-UV.Y)*W.Size.Y);
			Points.Add({Matrix.TransformFVector4(FVector4(W.Transform.TransformPosition(Local),1)), UV});
		}
		for (int32 Plane=0; Plane<6 && !Points.IsEmpty(); ++Plane)
		{
			auto Distance = [Plane](const FVector4& P) { switch (Plane) { case 0: return P.W+P.X; case 1: return P.W-P.X;
				case 2: return P.W+P.Y; case 3: return P.W-P.Y; case 4: return P.W-P.Z; default: return P.Z; } };
			Output.Reset(); auto Previous=Points.Last(); double Prev=Distance(Previous.P);
			for (const auto& Current : Points)
			{
				const double Next=Distance(Current.P);
				if ((Prev>=0)!=(Next>=0)) { const double T=Prev/(Prev-Next);
					Output.Add({FMath::Lerp(Previous.P,Current.P,T),FMath::Lerp(Previous.UV,Current.UV,T)}); }
				if (Next>=0) Output.Add(Current);
				Previous=Current; Prev=Next;
			}
			Points=Output;
		}
		TArray<FSlateVertex> Vertices;
		TArray<SlateIndex> Indices;
		for (const auto& P : Points)
		{
			if (P.P.W<=.00001) return;
			Vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Geometry.GetAccumulatedRenderTransform(),
				FVector2f(ToPixels(P.P)*Scale),FVector2f(P.UV),FColor::White));
		}
		for (int32 I=1; I+1<Vertices.Num(); ++I) { Indices.Add(0); Indices.Add(I); Indices.Add(I+1); }
		if (!Indices.IsEmpty())
			FSlateDrawElement::MakeCustomVerts(Elements,Layer+1,Resource,Vertices,Indices,nullptr,0,0);
	}
};

void ConfigureMaskCapture(USceneCaptureComponent2D& Capture, UTextureRenderTarget2D* Target)
{
	Capture.TextureTarget=Target; Capture.CaptureSource=SCS_SceneColorHDR;
	Capture.PrimitiveRenderMode=ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
	Capture.bCaptureEveryFrame=false; Capture.bCaptureOnMovement=false;
	Capture.bAlwaysPersistRenderingState=true;
	Capture.bConsiderUnrenderedOpaquePixelAsFullyTranslucent=true;
	Capture.PostProcessBlendWeight=0;
	Capture.ShowFlags.SetLighting(false); Capture.ShowFlags.SetFog(false);
	Capture.ShowFlags.SetAtmosphere(false); Capture.ShowFlags.SetVolumetricFog(false);
	Capture.ShowFlags.SetDynamicShadows(false); Capture.ShowFlags.SetPostProcessing(false);
	Capture.ShowFlags.SetBloom(false); Capture.ShowFlags.SetEyeAdaptation(false);
	Capture.ShowFlags.SetMotionBlur(false); Capture.ShowFlags.SetSkyLighting(false);
}
}

UGuLiSceneUIWidget::UGuLiSceneUIWidget(const FObjectInitializer& Initializer) : Super(Initializer)
{
	SetIsFocusable(false);
	SetVisibility(ESlateVisibility::HitTestInvisible);
	Data = MakeShared<FGuLiSceneUIWidgetData>();
}

void UGuLiSceneUIWidget::InitializeForController(APlayerController* Controller)
{
	if (LocalController.Get()!=Controller)
	{
		SourceMembershipRevision=0;
		OutlineMembershipRevision=0;
		if (RouteData) { RouteData->DestroyComponent(); RouteData=nullptr; }
	}
	LocalController = Controller;
	RefreshSources();
}

TSharedRef<SWidget> UGuLiSceneUIWidget::RebuildWidget()
{
	for (auto& Leaf : PaintLeaves) Leaf.Reset();
    bCachePaint=UGuLiHotspotOptions::Enabled(GetWorld(),EGuLiHotspot::SceneUICache);
    HandleIdentityChanged();
	if (CVarSceneUISplitLeaves.GetValueOnGameThread())
	{
		auto Panel = SNew(SGuLiSceneUIPanel);
		for (auto Part : {EGuLiSceneUIPaintPart::Background, EGuLiSceneUIPaintPart::World, EGuLiSceneUIPaintPart::HUD, EGuLiSceneUIPaintPart::Panels})
		{
			auto Leaf = SNew(SGuLiSceneUI).Owner(this).Part(Part);
			PaintLeaves[uint8(Part)] = Leaf;
            if (bCachePaint)
                Panel->AddSlot()[SNew(SInvalidationPanel)[Leaf]];
            else Panel->AddSlot()[Leaf];
		}
		SceneSlate = Panel;
	}
	else
	{
		SceneSlate = SNew(SGuLiSceneUI).Owner(this);
		PaintLeaves[uint8(EGuLiSceneUIPaintPart::Combined)] = SceneSlate;
	}
	return SceneSlate.ToSharedRef();
}

void UGuLiSceneUIWidget::InvalidatePaintPart(EGuLiSceneUIPaintPart Part)
{
	++Data->InvalidationCalls[uint8(Part)];
	if (auto Leaf = PaintLeaves[uint8(Part)].Pin()) Leaf->Invalidate(EInvalidateWidgetReason::Paint);
	if (auto Combined = PaintLeaves[0].Pin()) Combined->Invalidate(EInvalidateWidgetReason::Paint);
}

void UGuLiSceneUIWidget::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);
	SceneSlate.Reset();
	for (auto& Leaf : PaintLeaves) Leaf.Reset();
}

void UGuLiSceneUIWidget::SetModalHidden(bool bHidden)
{
    if (bModalHidden==bHidden) return;
	bModalHidden = bHidden;
	if (bHidden) { Data->BarLayout.Reset(); ++Data->BarRevision; }
    if (!bHidden) HandleIdentityChanged();
	SetVisibility(bHidden ? ESlateVisibility::Hidden : ESlateVisibility::HitTestInvisible);
}

void UGuLiSceneUIWidget::HandleIdentityChanged()
{
	Data->BarLayout.Reset();
	Data->OverviewBars.Reset();
	++Data->BarRevision;
    // Identity notifications also run while a modal hides the widget and its Tick.
    if(GroundState)
    {
        if(GuLiGroundSceneUI::IsView(LocalController.Get()))GroundState->Bind(LocalController.Get());
        else {GroundState->Unbind();GroundState=nullptr;Data->GroundBars.Reset();Data->Bars.Reset();DestroyOutlineCapture();}
    }
	RingContentRevision = MAX_uint64; Data->HasTickView=false;
	Data->HUDShapes.Reset(); Data->PendingHUDShapes.Reset(); Data->RingPositions.Reset(); Data->UnitRingPositions.Reset(); ++Data->ContentRevision;
	++Data->HUDRevision; ++Data->WorldRevision; ++Data->SurfaceRevision; ++Data->BackgroundRevision;
	for (auto Part : {EGuLiSceneUIPaintPart::Background,EGuLiSceneUIPaintPart::World,EGuLiSceneUIPaintPart::HUD,EGuLiSceneUIPaintPart::Panels}) InvalidatePaintPart(Part);
}

namespace
{
template<class T>
void ApplySourceMembership(TArray<TWeakObjectPtr<T>>& Entries,const FGuLiSceneUISourceChange& Change)
{
	if (Change.Action==EGuLiSceneUISourceAction::Removed)
		Entries.RemoveAll([&](const auto& Entry){return Entry.HasSameIndexAndSerialNumber(Change.Object);});
	else if (Change.Action==EGuLiSceneUISourceAction::Added)
		if (auto* Object=Cast<T>(Change.Object.Get())) Entries.Add(Object);
}

void UpdateOutlineActor(FGuLiSceneUIWidgetData& Data,USceneCaptureComponent2D& Capture,
	const TWeakObjectPtr<UObject>& Key,AGuLiCommanderPresentationActor* Presentation,EGuLiTeam Team)
{
	using FMeshList=TArray<TWeakObjectPtr<UPrimitiveComponent>>;
	FMeshList Desired;
	auto* Actor=Cast<AActor>(Key.Get());
	if (Actor && Data.OutlineActors.Contains(Key) && GuLiLocalTeamColors::IsEnemy(GuLiLocalTeamColors::GetActorTeam(Actor),Team))
	{
		TInlineComponentArray<UMeshComponent*> Meshes(Actor);
		for (auto* Mesh:Meshes) if (Mesh->IsRegistered()) Desired.Add(Mesh);
	}
	// The presentation actor can contribute both regular enemy meshes and team-specific ISMs.
	if (Presentation && Actor==Presentation)
	{
		TArray<UInstancedStaticMeshComponent*> Batches;
		Presentation->GetUnitInstanceComponents(Batches);
		for (auto* Batch:Batches)
			if (GuLiLocalTeamColors::IsEnemy(EGuLiTeam(Batch->CustomDepthStencilValue),Team)) Desired.AddUnique(Batch);
	}
	const FMeshList* Previous=Data.OutlineMeshes.Find(Key);
	if (Previous)
	{
		if (*Previous==Desired) return;
		for (const auto& Mesh:*Previous)
			if (!Desired.Contains(Mesh)) Capture.ShowOnlyComponents.RemoveSingleSwap(Mesh,EAllowShrinking::No);
	}
	for (const auto& Mesh:Desired)
		if (!Previous || !Previous->Contains(Mesh)) Capture.ShowOnlyComponent(Mesh.Get());
	if (!Desired.IsEmpty()) Data.OutlineMeshes.Add(Key,MoveTemp(Desired));
	else if (Previous) Data.OutlineMeshes.Remove(Key);
}
}

FString UGuLiSceneUIWidget::GetOutlineMembershipStatsJson(AActor* TrackedActor) const
{
	const auto* Registry = GetWorld() ? GetWorld()->GetSubsystem<UGuLiSceneUISourceRegistry>() : nullptr;
	const auto* Capture = IsValid(OutlineCapture) ? OutlineCapture->GetCaptureComponent2D() : nullptr;
	if (!Registry || !Capture || GroundState) return TEXT("{\"ready\":false}");

	// Run the full reference query only when a developer explicitly inspects the view.
	const EGuLiTeam Team = GuLiLocalTeamColors::GetViewTeam(LocalController.Get());
	TArray<FGuLiSceneUISource> Sources;
	Registry->GetSnapshot(Sources);
	TSet<TWeakObjectPtr<UPrimitiveComponent>> Expected;
	const AGuLiCommanderPresentationActor* Units = nullptr;
	for (const auto& Source : Sources)
	{
		if (Source.Kind == EGuLiSceneUISourceKind::Presentation && !Units)
			Units = Cast<AGuLiCommanderPresentationActor>(Source.Object.Get());
		if (Source.Kind != EGuLiSceneUISourceKind::OutlineActor) continue;
		const auto* Actor = Cast<AActor>(Source.Object.Get());
		if (!Actor || !GuLiLocalTeamColors::IsEnemy(GuLiLocalTeamColors::GetActorTeam(Actor),Team)) continue;
		TInlineComponentArray<UMeshComponent*> Meshes(Actor);
		for (auto* Mesh : Meshes) if (Mesh->IsRegistered()) Expected.Add(Mesh);
	}
	if (Units)
	{
		TArray<UInstancedStaticMeshComponent*> Batches;
		Units->GetUnitInstanceComponents(Batches);
		for (auto* Batch : Batches)
			if (GuLiLocalTeamColors::IsEnemy(EGuLiTeam(Batch->CustomDepthStencilValue),Team)) Expected.Add(Batch);
	}
	TSet<TWeakObjectPtr<UPrimitiveComponent>> Actual(Capture->ShowOnlyComponents);
	int32 Missing = 0, Extra = 0, Tracked = 0;
	for (const auto& Mesh : Expected) if (!Actual.Contains(Mesh)) ++Missing;
	for (const auto& Mesh : Actual)
	{
		if (!Expected.Contains(Mesh)) ++Extra;
		if (TrackedActor && Mesh.IsValid() && Mesh->GetOwner() == TrackedActor) ++Tracked;
	}
	return FString::Printf(TEXT("{\"ready\":true,\"applied_revision\":%llu,\"registry_revision\":%llu,")
		TEXT("\"expected\":%d,\"actual\":%d,\"missing\":%d,\"extra\":%d,\"duplicates\":%d,\"tracked\":%d}"),
		SourceMembershipRevision,Registry->GetMembershipRevision(),Expected.Num(),Actual.Num(),Missing,Extra,
		Capture->ShowOnlyComponents.Num()-Actual.Num(),Tracked);
}

void UGuLiSceneUIWidget::ApplySourceChange(const FGuLiSceneUISourceChange& Change)
{
	switch (Change.Kind)
	{
	case EGuLiSceneUISourceKind::PawnRing: ApplySourceMembership(ActorRingSources,Change); break;
	case EGuLiSceneUISourceKind::OutpostHalo: ApplySourceMembership(OutpostHaloSources,Change); break;
	case EGuLiSceneUISourceKind::Presentation:
		ApplySourceMembership(Data->PresentationSources,Change);
		if (OutlineMembershipRevision && Presentation.HasSameIndexAndSerialNumber(Change.Object)) Data->DirtyOutlineActors.Add(Change.Object);
		break;
	case EGuLiSceneUISourceKind::OutlineActor:
	{
		if (Change.Action==EGuLiSceneUISourceAction::Added) Data->OutlineActors.Add(Change.Object);
		else if (Change.Action==EGuLiSceneUISourceAction::Removed) Data->OutlineActors.Remove(Change.Object);
		else if (!Data->OutlineActors.Contains(Change.Object)) break;
		if (OutlineMembershipRevision) Data->DirtyOutlineActors.Add(Change.Object);

		auto* Actor=Change.Action==EGuLiSceneUISourceAction::Removed ? nullptr : Cast<AActor>(Change.Object.Get());
		const TWeakObjectPtr<UGuLiCombatHealthComponent> Health=Actor ? Actor->FindComponentByClass<UGuLiCombatHealthComponent>() : nullptr;
		if (const auto* Old=Data->HealthByActor.Find(Change.Object))
		{
			if (Old->HasSameIndexAndSerialNumber(Health)) break;
			Data->WorldBars.ActorHealthSources.RemoveSingle(*Old);
			Data->HealthByActor.Remove(Change.Object);
		}
		if (Health.IsValid())
		{
			Data->HealthByActor.Add(Change.Object,Health);
			Data->WorldBars.ActorHealthSources.Add(Health);
		}
		break;
	}
	}
}

void UGuLiSceneUIWidget::RefreshSources()
{
	FGuLiPerformanceScope Timing(GetWorld(), TEXT("SceneUI.SourcesMs"), LocalController.IsValid() ? LocalController->GetLocalPlayer() : nullptr);
	if (!LocalController.IsValid() || !GetWorld()) return;
	auto* Registry = GetWorld()->GetSubsystem<UGuLiSceneUISourceRegistry>();
	if (Registry && (SourceMembershipRevision != Registry->GetMembershipRevision()))
	{
		const uint64 ConsumedRevision=Registry->GetMembershipRevision();
		if (Registry->GetMembershipChanges(SourceMembershipRevision,Data->SourceChanges))
		{
			TRACE_CPUPROFILER_EVENT_SCOPE(GuLiSceneUI_SourceChanges);
			for (const auto& Change:Data->SourceChanges) ApplySourceChange(Change);
		}
		else
		{
			TRACE_CPUPROFILER_EVENT_SCOPE(GuLiSceneUI_SourceSnapshot);
			OutlineMembershipRevision=0;
			RingContentRevision=MAX_uint64;
			ActorRingSources.Reset(); OutpostHaloSources.Reset(); Data->PresentationSources.Reset();
			Data->OutlineActors.Reset(); Data->DirtyOutlineActors.Reset(); Data->HealthByActor.Reset();
			Data->WorldBars.ActorHealthSources.Reset();
			TArray<FGuLiSceneUISource> Sources;
			Registry->GetSnapshot(Sources);
			for (const auto& Source:Sources) ApplySourceChange({Source.Object,Source.Kind,EGuLiSceneUISourceAction::Added});
		}
		const auto* Preferred=Data->PresentationSources.FindByPredicate([](const auto& Actor){return Actor.IsValid();});
		const auto* Previous=Presentation.Get();
		Presentation=Preferred ? Preferred->Get() : nullptr;
		if (Previous!=Presentation.Get())
		{
			OutlineMembershipRevision=0;
			RingContentRevision=MAX_uint64;
			if (RouteData) { RouteData->DestroyComponent(); RouteData=nullptr; }
		}
		SourceMembershipRevision = ConsumedRevision;
		++Data->ContentRevision;
	}
	if (Presentation.IsValid() && !RouteData && Cast<AGuLiCommanderPlayerController>(LocalController.Get()))
	{
		RouteData=NewObject<UGuLiCommanderRouteLineComponent>(LocalController.Get(),NAME_None,RF_Transient);
		RouteData->InitializeForController(Cast<AGuLiCommanderPlayerController>(LocalController.Get()),Presentation.Get());
		LocalController->AddInstanceComponent(RouteData); RouteData->RegisterComponent();
	}
	const bool Ground=GuLiGroundSceneUI::IsView(LocalController.Get());
	if(Ground)
	{
		if(!GroundState){DestroyOutlineCapture();GroundState=NewObject<UGuLiGroundSceneUIState>(this);}
		GroundState->Bind(LocalController.Get());
	}
	else if(GroundState)
	{
		GroundState->Unbind();GroundState=nullptr;Data->GroundBars.Reset();DestroyOutlineCapture();
		RingContentRevision=MAX_uint64;
	}
	auto* Identity = LocalController->GetPlayerState<AGuLiBattlePlayerState>();
	if (BoundIdentity.Get() != Identity)
	{
		if (BoundIdentity.IsValid()) BoundIdentity->OnCommanderPlayerStateChanged.RemoveDynamic(this, &ThisClass::HandleIdentityChanged);
		BoundIdentity = Identity;
		if (Identity) Identity->OnCommanderPlayerStateChanged.AddUniqueDynamic(this, &ThisClass::HandleIdentityChanged);
		HandleIdentityChanged();
	}
}

void UGuLiSceneUIWidget::NativeTick(const FGeometry& Geometry, float DeltaSeconds)
{
	Super::NativeTick(Geometry, DeltaSeconds);
	TRACE_CPUPROFILER_EVENT_SCOPE(GuLiSceneUI_Update);
	FGuLiPerformanceScope Timing(GetWorld(), TEXT("SceneUI.UpdateMs"), LocalController.IsValid() ? LocalController->GetLocalPlayer() : nullptr);
	const int32 Indexed = CVarSceneUIIndexedGeometry.GetValueOnGameThread();
	const int32 ProjectionCache = CVarSceneUIProjectionCache.GetValueOnGameThread();
	if (Data->ObservedIndexedGeometry != Indexed || Data->ObservedProjectionCache != ProjectionCache)
	{
		Data->ObservedIndexedGeometry = Indexed;
		Data->ObservedProjectionCache = ProjectionCache;
		++Data->WorldRevision; ++Data->HUDRevision; ++Data->ContentRevision;
		InvalidatePaintPart(EGuLiSceneUIPaintPart::World);
		InvalidatePaintPart(EGuLiSceneUIPaintPart::HUD);
	}
	if (Data->HUDFrame != MAX_uint64 && GFrameCounter - Data->HUDFrame >= 2)
	{ Data->HUDShapes.Reset(); Data->HUDFrame = MAX_uint64; ++Data->ContentRevision; ++Data->HUDRevision; InvalidatePaintPart(EGuLiSceneUIPaintPart::HUD); }
	const uint64 Before = Data->ContentRevision;
    bool WorldChanged=false;
	RefreshSources();
	auto* Registry = GetWorld()->GetSubsystem<UGuLiSceneUISourceRegistry>();
    const bool LimitPositions=UGuLiHotspotOptions::Enabled(GetWorld(),EGuLiHotspot::AuxiliaryPosition);
    const double PositionTime=FPlatformTime::Seconds();
    uint64 PresentationContent=0,PresentationPose=0;
    if (Registry) Registry->GetSourceRevisions(Presentation.Get(),PresentationContent,PresentationPose);
    const auto* SelectionSync=LocalController.IsValid() ? LocalController->FindComponentByClass<UGuLiCommanderNetSyncComponent>() : nullptr;
    const uint64 SelectionRevision=SelectionSync ? SelectionSync->GetSelectionState().SelectionRevision : 0;
    const bool ContentChanged=RingContentRevision!=PresentationContent || RingSelectionRevision!=SelectionRevision;
    const bool PoseChanged=RingPoseRevision!=PresentationPose;
    const bool Selected=LimitPositions && Data->Rings.ContainsByPredicate([](const auto& R){return R.bSelected;});
    const bool Due=PositionTime-Data->LastRingSample>=.1;
    const bool Gather=ContentChanged || (PoseChanged && (!LimitPositions || Due || Selected));
    Data->RingPositions.Begin();
	if (GroundState && !Data->Rings.IsEmpty())
	{Data->Rings.Reset();Data->UnitRingPositions.Reset();++Data->ContentRevision;WorldChanged=true;}
	if (!GroundState && Registry && Gather)
	{
        Data->UnitRingPositions.Begin();
        TArray<FGuLiSceneUIRing> Rings;
        if (Presentation.IsValid()) Presentation->GatherSceneUIRings(Rings, LocalController.Get());
        if (LimitPositions) for (auto& Ring:Rings)
        {
            const FVector Latest=Ring.Center;
            Data->UnitRingPositions.Resolve(Ring.Key,Ring.UrgentRevision,Ring.bSelected,PositionTime,
                [&](FVector& Out){Out=Latest;return true;},Ring.Center);
        }
        Data->UnitRingPositions.End();
        if (!bCachePaint || Rings!=Data->Rings)
        {Data->Rings=MoveTemp(Rings);++Data->ContentRevision;WorldChanged=true;}
        RingContentRevision=PresentationContent;RingPoseRevision=PresentationPose;RingSelectionRevision=SelectionRevision;
        if (Due) Data->LastRingSample=PositionTime;
	}
	RefreshOutline(DeltaSeconds); RefreshPlacement(); RefreshWorldWidgets();
	auto* PC = LocalController.Get();
	TArray<FGuLiSceneUIRing> ActorRings;
	if(!GroundState) for (const auto& Source : ActorRingSources) if (const auto* Actor = Source.Get())
	{
		const auto* Pawn = Cast<APawn>(Actor);
		if (!Actor->FindComponentByClass<UGuLiEngineeringTravelComponent>() && (!Pawn || !Pawn->GetPlayerState<AGuLiBattlePlayerState>())) continue;
		FGuLiSceneUIRing Ring; Ring.Team = GuLiLocalTeamColors::GetActorTeam(Actor);
		if (const auto* Vehicle=Cast<IGuLiEngineeringVehicle>(Actor))
			if (const auto* Sync=PC ? PC->FindComponentByClass<UGuLiCommanderNetSyncComponent>() : nullptr) Ring.bSelected=Sync->GetSelectionState().ActorIds.Contains(Vehicle->GetStableActorId());
        Ring.Key={Actor,0,1};
        const auto* External=Actor->FindComponentByClass<UGuLiExternalUnitControlComponent>();
        Ring.UrgentRevision=External?External->GetState().Revision:0;
        Ring.UrgentRevision=HashCombineFast(GetTypeHash(Ring.UrgentRevision),GetTypeHash(uint8(Ring.Team)));
        if (const auto* Health=Actor->FindComponentByClass<UGuLiCombatHealthComponent>())
            Ring.UrgentRevision=HashCombineFast(GetTypeHash(Ring.UrgentRevision),GetTypeHash(Health->GetHealthState().Health));
        auto Read=[&](FVector& Out)
        {
            if (const auto* Capsule=Actor->FindComponentByClass<UCapsuleComponent>())
            {
                const auto* Pose=Actor->FindComponentByClass<UGuLiEngineeringPoseComponent>();
                Out=(Pose ? Pose->GetPresentedRoot().GetLocation() : Capsule->GetComponentLocation())
                    -FVector(0,0,Capsule->GetScaledCapsuleHalfHeight()-5);
            }
            else {FVector Center,Extent;Actor->GetActorBounds(false,Center,Extent);Out=FVector(Center.X,Center.Y,Center.Z-Extent.Z+5);}
            return true;
        };
        if (const auto* Capsule=Actor->FindComponentByClass<UCapsuleComponent>()) Ring.OuterRadiusCm=Capsule->GetScaledCapsuleRadius();
        else {FVector Center,Extent;Actor->GetActorBounds(false,Center,Extent);Ring.OuterRadiusCm=FMath::Max(Extent.X,Extent.Y);}
        if (LimitPositions) Data->RingPositions.Resolve(Ring.Key,Ring.UrgentRevision,Ring.bSelected,PositionTime,Read,Ring.Center);
        else Read(Ring.Center);
		if (!Actor->IsHidden() && Ring.OuterRadiusCm>0) ActorRings.Add(Ring);
	}
    Data->RingPositions.End();
	if (ActorRings != Data->ActorRings) { Data->ActorRings = MoveTemp(ActorRings); ++Data->ContentRevision; WorldChanged=true; }
	TArray<FGuLiSceneUIWidgetData::FHalo> Halos;
	for (const auto& Source : OutpostHaloSources) if (const auto* Halo=Source.Get())
	{ FGuLiSceneUIWidgetData::FHalo H; if (Halo->GetSceneUIHalo(H.Center,H.Team,H.Radii)) Halos.Add(H); }
	if (Halos != Data->Halos) { Data->Halos=MoveTemp(Halos); ++Data->ContentRevision; WorldChanged=true; }
	TArray<FGuLiSceneUIHealthBar> Bars;
	const auto* Camera=PC ? Cast<AGuLiCommanderCameraPawn>(PC->GetViewTarget()) : nullptr;
	const bool Overview=Camera && Camera->IsOverviewPresentation();
	if (Overview != Data->bOverview) Data->BarLayout.Reset();
	const double BarTime = GetWorld()->GetTimeSeconds();
	auto& Poses = Data->BarLayout.Poses;
	Poses.BeginFrame(BarTime);
	if (Overview || GroundState)
	{
		if (Overview && Data->HUDFrame != MAX_uint64 && GFrameCounter - Data->HUDFrame <= 1) Bars = Data->OverviewBars;
		else if (GroundState) Bars = MoveTemp(Data->GroundBars);
		Poses.ApplySupplied(Bars);
	}
	else if (PC) Data->WorldBars.Gather(*PC, Presentation.Get(), Poses, Bars);
	Poses.EndFrame();
	Data->BarLayout.Publish(Bars, BarTime);
	Data->NextPilotActors.Reset();
	Data->NextPilotSoldiers.Reset();
	const auto* Ship = PC ? Cast<AGuLiStrikeShip>(PC->GetViewTarget()) : nullptr;
	const bool PilotActive = Ship && Ship->GetController()==PC && Ship->GetXuntianGunnery()
		&& Ship->GetShipWorldHUDComponent() && Ship->GetShipWorldHUDComponent()->ShowsPilotContactHealth();
	if (!PilotActive && Data->bPilotActive) Data->BarLayout.ResetPilot();
	Data->bPilotActive = PilotActive;
	if (!Bars.IsEmpty() && PilotActive)
	{
		// One owner draws a contact throughout its life. Hand hit/shield information to the
		// pilot's existing marker so taking damage never moves the bar to another anchor.
		Bars.RemoveAll([&](const FGuLiSceneUIHealthBar& Bar)
		{
			if (Bar.Opacity<=0 || !Ship->GetXuntianGunnery()->HasHealthContact(Bar.Key.Source.Get(), Bar.Key.Element)) return false;
			if (Bar.Key.Element) Data->NextPilotSoldiers.Add(uint32(Bar.Key.Element),Bar);
			else Data->NextPilotActors.Add(Bar.Key.Source,Bar);
			return true;
		});
	}
	if (!Data->PilotActorBars.OrderIndependentCompareEqual(Data->NextPilotActors) ||
		!Data->PilotSoldierBars.OrderIndependentCompareEqual(Data->NextPilotSoldiers)) ++Data->PilotVitalRevision;
	Swap(Data->PilotActorBars, Data->NextPilotActors);
	Swap(Data->PilotSoldierBars, Data->NextPilotSoldiers);
	if (Bars != Data->Bars || Overview != Data->bOverview)
	{
		Data->Bars = MoveTemp(Bars);
		++Data->BarRevision;
		++Data->ContentRevision;
		WorldChanged = true;
	}
	TArray<FGuLiSceneUILine> Routes; if (RouteData) RouteData->GatherSceneUILines(Routes);
	if (Routes != Data->Routes) { Data->Routes=MoveTemp(Routes); ++Data->ContentRevision; WorldChanged=true; }
	if (Overview != Data->bOverview) { Data->bOverview=Overview; ++Data->ContentRevision; WorldChanged=true; }
	const auto* Placement=PC ? PC->FindComponentByClass<UGuLiBuildingPlacementComponent>() : nullptr;
	const auto* Preview=Placement && Placement->IsBuildModeActive() ? Placement->GetSceneUIPreview() : nullptr;
	if (Preview && Preview->IsHidden()) Preview=nullptr;
	const FTransform T=Preview ? Preview->GetActorTransform() : FTransform::Identity;
	const FVector E=Preview ? Preview->GetSceneUIFootprintExtent() : FVector::ZeroVector;
	const bool Valid=Preview && Preview->IsSceneUIPlacementValid();
	if (Data->PlacementExtent != E)
	{
		Data->PlacementLocalLines.Reset();
		if (Preview) for (int32 Axis=0; Axis<2; ++Axis)
		{
			const double Extent=Axis==0 ? E.X : E.Y, Other=Axis==0 ? E.Y : E.X;
			const int32 Count=FMath::Min(64,FMath::CeilToInt(Extent/100.0));
			for (int32 I=-Count; I<=Count; ++I)
			{
				const double Along=FMath::Clamp(I*100.0,-Extent,Extent);
				Data->PlacementLocalLines.Emplace(Axis==0 ? FVector(Along,-Other,7) : FVector(-Other,Along,7),
					Axis==0 ? FVector(Along,Other,7) : FVector(Other,Along,7));
			}
		}
	}
	if (!Data->PlacementTransform.Equals(T,0) || Data->PlacementExtent!=E || Data->bPlacementValid!=Valid)
	{ Data->PlacementTransform=T; Data->PlacementExtent=E; Data->bPlacementValid=Valid; ++Data->ContentRevision; WorldChanged=true; }

	if (!bCachePaint) WorldChanged=Before!=Data->ContentRevision;
    if (WorldChanged) ++Data->WorldRevision;
    // Tick geometry is in desktop space; paint geometry can be window-relative under
    // an invalidation root. Compare like with like instead of invalidating forever.
    auto& TickView=Data->TickView;
    const auto& PaintCache=Data->GeometryCaches[PaintLeaves[0].IsValid()?0:uint8(EGuLiSceneUIPaintPart::World)];
    const auto& Cache=bCachePaint?TickView:PaintCache;
    const auto* Player=LocalController.IsValid()?LocalController->GetLocalPlayer():nullptr;
    FSceneViewProjectionData Projection;
    if (SceneSlate && Player && Player->ViewportClient && Player->ViewportClient->Viewport
        && Player->GetProjectionData(Player->ViewportClient->Viewport,Projection))
    {
        const FMatrix Matrix=Projection.ComputeViewProjectionMatrix();
        const bool CameraChanged=(bCachePaint && !Data->HasTickView)
            || !Cache.CachedMatrix.Equals(Matrix,0) || Cache.CachedRect!=Projection.GetConstrainedViewRect()
            || Cache.CachedViewRect!=Projection.GetViewRect() || Cache.CachedSize!=Geometry.GetLocalSize()
            || !(Cache.CachedTransform==Geometry.GetAccumulatedRenderTransform());
        TickView.CachedMatrix=Matrix;TickView.CachedRect=Projection.GetConstrainedViewRect();
        TickView.CachedViewRect=Projection.GetViewRect();TickView.CachedSize=Geometry.GetLocalSize();
        TickView.CachedTransform=Geometry.GetAccumulatedRenderTransform();Data->HasTickView=true;
        if (WorldChanged || CameraChanged) InvalidatePaintPart(EGuLiSceneUIPaintPart::World);
        if (CameraChanged)
            for (auto Part:{EGuLiSceneUIPaintPart::Background,EGuLiSceneUIPaintPart::HUD,EGuLiSceneUIPaintPart::Panels}) InvalidatePaintPart(Part);
        if (!bCachePaint && Before!=Data->ContentRevision) InvalidatePaintPart(EGuLiSceneUIPaintPart::Background);
    }
}

void UGuLiSceneUIWidget::DestroyOutlineCapture()
{
	Data->OutlineMeshes.Reset(); Data->DirtyOutlineActors.Reset(); OutlineMembershipRevision=0;
	if (IsValid(OutlineCapture)) OutlineCapture->Destroy();
	OutlineCapture = nullptr;
    if (Data->OutlineBrush) BackgroundChanged();
	Data->OutlineBrush.Reset();
	OutlineMaterialInstance = nullptr;
	OutlineTarget = nullptr;
	Data->OutlineMaximumDistance=0;
}

void UGuLiSceneUIWidget::NativeDestruct()
{
	Data->BarLayout.Reset();
	++Data->BarRevision;
	if(GroundState)GroundState->Unbind();GroundState=nullptr;Data->GroundBars.Reset();
	if (BoundIdentity.IsValid()) BoundIdentity->OnCommanderPlayerStateChanged.RemoveDynamic(this, &ThisClass::HandleIdentityChanged);
	BoundIdentity.Reset();
	DestroyOutlineCapture();
	DestroyPlacementCapture();
	if (RouteData) RouteData->DestroyComponent();
	RouteData=nullptr;
	LocalController.Reset(); Presentation.Reset(); Data->WorldBars = {};
	Data->HUDShapes.Reset(); Data->PendingHUDShapes.Reset();
	for (auto& Cache : Data->GeometryCaches) Cache.Batches.Reset();
	Data->HUDFrame = MAX_uint64; Data->bPendingHUD = false;
	// A reused Widget must consume the registry snapshot even when the World
	// membership has not changed while its Slate resources were detached.
	SourceMembershipRevision = 0; RingContentRevision = MAX_uint64; RingPoseRevision = 0; RingSelectionRevision=0;
	OutlineMembershipRevision = 0; ++Data->ContentRevision;
	ActorRingSources.Reset();
	OutpostHaloSources.Reset();
	Data->OutlineActors.Reset(); Data->HealthByActor.Reset(); Data->PresentationSources.Reset(); Data->SourceChanges.Reset();
	Data->SurfaceBrushes.Reset(); Data->WorldWidgets.Reset(); SurfaceInstances.Reset();
	Super::NativeDestruct();
}

void UGuLiSceneUIWidget::RefreshOutline(float DeltaSeconds)
{
	FGuLiPerformanceScope Timing(GetWorld(), TEXT("SceneUI.OutlineCaptureMs"), LocalController.IsValid() ? LocalController->GetLocalPlayer() : nullptr);
	auto* PC = LocalController.Get();
	if (!PC || !PC->PlayerCameraManager || bModalHidden) return;
	const EGuLiTeam Team = GuLiLocalTeamColors::GetViewTeam(PC);
	if (!GuLiLocalTeamColors::IsAssigned(Team)) { DestroyOutlineCapture(); return; }
	const auto* Camera = Cast<AGuLiCommanderCameraPawn>(PC->GetViewTarget());
	if (Camera && Camera->IsOverviewPresentation()) { DestroyOutlineCapture(); return; }
	if (Camera)
		if (const auto* Policy = GetWorld()->GetSubsystem<UGuLiCommanderLODSubsystem>();
			Policy && !Policy->ShouldShowModelOutlines()) { DestroyOutlineCapture(); return; }
	FSceneViewProjectionData Projection;
	const auto* Player = PC->GetLocalPlayer();
	if (!Player || !Player->ViewportClient || !Player->ViewportClient->Viewport
		|| !Player->GetProjectionData(Player->ViewportClient->Viewport, Projection)) return;
	const auto Rect = Projection.GetConstrainedViewRect();
	if (Rect.Width() <= 0 || Rect.Height() <= 0) return;
	if (!OutlineCapture)
	{
		auto* Material = GroundState ? GetDefault<UGuLiGroundSceneUISettings>()->OutlineMaterial.LoadSynchronous()
			: EnemyOutlineMaterial.LoadSynchronous();
		if (!Material) return;
		OutlineTarget = NewObject<UTextureRenderTarget2D>(this);
		OutlineTarget->ClearColor = FLinearColor(0, 0, 0, 1); // SceneColor HDR stores inverse opacity in alpha.
		OutlineTarget->InitCustomFormat(Rect.Width(), Rect.Height(), PF_FloatRGBA, true);
		OutlineMaterialInstance = UMaterialInstanceDynamic::Create(Material, this);
		OutlineMaterialInstance->SetTextureParameterValue(TEXT("Silhouette"), OutlineTarget);
		Data->OutlineBrush = MakeShared<FSlateMaterialBrush>(*OutlineMaterialInstance, FVector2D(Rect.Width(), Rect.Height()));
        BackgroundChanged();
		FActorSpawnParameters Params; Params.Owner = PC; Params.ObjectFlags |= RF_Transient;
		OutlineCapture = GetWorld()->SpawnActor<ASceneCapture2D>(ASceneCapture2D::StaticClass(), FTransform::Identity, Params);
		if (!OutlineCapture) { DestroyOutlineCapture(); return; }
		ConfigureMaskCapture(*OutlineCapture->GetCaptureComponent2D(),OutlineTarget);
		OutlineMembershipRevision = 0;
	}
	if (OutlineTarget->SizeX != Rect.Width() || OutlineTarget->SizeY != Rect.Height())
		OutlineTarget->ResizeTarget(Rect.Width(), Rect.Height());
	auto* Capture = OutlineCapture->GetCaptureComponent2D();
	const bool FullOutline=!OutlineMembershipRevision || Data->OutlineTeam!=Team || Data->OutlineViewTarget!=PC->GetViewTarget();
	if (!GroundState && (FullOutline || !Data->DirtyOutlineActors.IsEmpty()))
	{
		FGuLiPerformanceScope ListTiming(GetWorld(), TEXT("SceneUI.OutlineListMs"), PC->GetLocalPlayer());
		const auto& Actors=FullOutline ? Data->OutlineActors : Data->DirtyOutlineActors;
		if (FullOutline)
		{
			Capture->ClearShowOnlyComponents();
			Data->OutlineMeshes.Reset();
		}
		for (const auto& Key:Actors) UpdateOutlineActor(*Data,*Capture,Key,Presentation.Get(),Team);
		if (FullOutline && Presentation.IsValid() && !Actors.Contains(Presentation))
			UpdateOutlineActor(*Data,*Capture,Presentation,Presentation.Get(),Team);
		if (auto* Perf=GetWorld()->GetSubsystem<UGuLiPerformanceSubsystem>();Perf && Perf->IsCapturing())
		{
			Perf->Record(TEXT("SceneUI.OutlineActorsChecked"),Actors.Num(),Player);
			Perf->Record(TEXT("SceneUI.OutlineFullRebuilds"),FullOutline ? 1 : 0,Player);
		}
		Data->DirtyOutlineActors.Reset();
		Data->OutlineTeam=Team;
		Data->OutlineViewTarget=PC->GetViewTarget();
		OutlineMembershipRevision=FMath::Max<uint64>(1,SourceMembershipRevision);
	}
	const auto& POV = PC->PlayerCameraManager->GetCameraCacheView();
	OutlineCapture->SetActorLocationAndRotation(POV.Location, POV.Rotation);
	Capture->FOVAngle = POV.FOV; Capture->ProjectionType = POV.ProjectionMode; Capture->OrthoWidth = POV.OrthoWidth;
	Capture->bUseCustomProjectionMatrix=true; Capture->CustomProjectionMatrix=Projection.ProjectionMatrix;
	if(GroundState)
	{
		// The pool admits individual objects; a far event never expands the whole
		// source ISM capture range. The camera projection keeps its ordinary far plane.
		Data->OutlineMaximumDistance=GetDefault<UGuLiGroundSceneUISettings>()->FadeEndCm;
		Capture->MaxViewDistanceOverride=-1;
		GroundState->Update(Projection,Presentation.Get(),*Capture,Data->WorldBars,Data->GroundBars);
		Capture->CaptureScene();return;
	}
	// A Ground/Air view has no commander height tier. Its outline pass must
	// still obey near-detail distance, including individual instances in one ISM.
	// The finite projection clips geometry as well as culling primitive bounds.
	Data->OutlineMaximumDistance=0;
	if (!Camera && POV.ProjectionMode==ECameraProjectionMode::Perspective)
		if (const auto* Policy=GetWorld()->GetSubsystem<UGuLiCommanderLODSubsystem>())
		{
			auto& Matrix=Capture->CustomProjectionMatrix;
			const double Near=Matrix.M[3][2]/(1.-Matrix.M[2][2]);
			const double Far=Policy->GetSettings().NearHoldDistance;
			if (Near>0 && Far>Near && Matrix.M[2][3]==1 && Matrix.M[3][3]==0)
			{
				Matrix.M[2][2]=Near/(Near-Far);
				Matrix.M[3][2]=-Far*Near/(Near-Far);
				Data->OutlineMaximumDistance=float(Far);
			}
		}
	Capture->MaxViewDistanceOverride=Data->OutlineMaximumDistance>0 ? Data->OutlineMaximumDistance : -1.f;
	Capture->CaptureScene();
}

void UGuLiSceneUIWidget::DestroyPlacementCapture()
{
	if (IsValid(PlacementCapture)) PlacementCapture->Destroy();
	PlacementCapture=nullptr; PlacementTarget=nullptr; PlacementMaterialInstance=nullptr;
	PlacementListSource.Reset(); PlacementMeshes.Reset();
    if (Data->PlacementBrush) BackgroundChanged();
	Data->PlacementBrush.Reset();Data->LastPlacementTint.Reset();
}

void UGuLiSceneUIWidget::RefreshPlacement()
{
	FGuLiPerformanceScope Timing(GetWorld(), TEXT("SceneUI.PlacementCaptureMs"), LocalController.IsValid() ? LocalController->GetLocalPlayer() : nullptr);
	auto* PC=LocalController.Get();
	const auto* Placement=PC ? PC->FindComponentByClass<UGuLiBuildingPlacementComponent>() : nullptr;
	const auto* Preview=Placement && Placement->IsBuildModeActive() ? Placement->GetSceneUIPreview() : nullptr;
	if (!Preview || Preview->IsHidden() || bModalHidden || !PC->PlayerCameraManager)
	{ DestroyPlacementCapture(); return; }
	const auto* Player=PC->GetLocalPlayer(); FSceneViewProjectionData Projection;
	if (!Player || !Player->ViewportClient || !Player->ViewportClient->Viewport
		|| !Player->GetProjectionData(Player->ViewportClient->Viewport,Projection)) return;
	const auto Rect=Projection.GetConstrainedViewRect();
	if (Rect.Width()<=0 || Rect.Height()<=0) return;
	if (!PlacementCapture)
	{
		auto* Material=EnemyOutlineMaterial.LoadSynchronous(); if (!Material) return;
		PlacementTarget=NewObject<UTextureRenderTarget2D>(this);
		PlacementTarget->ClearColor=FLinearColor(0,0,0,1);
		PlacementTarget->InitCustomFormat(Rect.Width(),Rect.Height(),PF_FloatRGBA,true);
		PlacementMaterialInstance=UMaterialInstanceDynamic::Create(Material,this);
		PlacementMaterialInstance->SetTextureParameterValue(TEXT("Silhouette"),PlacementTarget);
		PlacementMaterialInstance->SetScalarParameterValue(TEXT("SolidFill"),1);
		Data->PlacementBrush=MakeShared<FSlateMaterialBrush>(*PlacementMaterialInstance,FVector2D(Rect.Width(),Rect.Height()));
        BackgroundChanged();
		FActorSpawnParameters Params; Params.Owner=PC; Params.ObjectFlags|=RF_Transient;
		PlacementCapture=GetWorld()->SpawnActor<ASceneCapture2D>(ASceneCapture2D::StaticClass(),FTransform::Identity,Params);
		if (!PlacementCapture) { DestroyPlacementCapture(); return; }
		ConfigureMaskCapture(*PlacementCapture->GetCaptureComponent2D(),PlacementTarget);
	}
	if (PlacementTarget->SizeX!=Rect.Width() || PlacementTarget->SizeY!=Rect.Height())
		PlacementTarget->ResizeTarget(Rect.Width(),Rect.Height());
    const bool PlacementValid=Preview->IsSceneUIPlacementValid();
    if (!bCachePaint || !Data->LastPlacementTint.IsSet() || Data->LastPlacementTint.GetValue()!=PlacementValid)
    {
        PlacementMaterialInstance->SetVectorParameterValue(TEXT("TintColor"),PlacementValid
            ? FLinearColor(.04f,1,.12f) : FLinearColor(1,.03f,.02f));
        Data->LastPlacementTint=PlacementValid;
    }
	auto* Capture=PlacementCapture->GetCaptureComponent2D();
	const auto Meshes = Preview->GetSceneUIMeshes();
	bool Changed = PlacementListSource.Get() != Preview || PlacementMeshes.Num() != Meshes.Num();
	for (int32 I=0; !Changed && I<Meshes.Num(); ++I) Changed = PlacementMeshes[I].Get() != Meshes[I];
	if (Changed)
	{
		Capture->ClearShowOnlyComponents(); PlacementMeshes.Reset(); PlacementListSource = const_cast<AGuLiBuildingPlacementPreview*>(Preview);
		for (UMeshComponent* Mesh : Meshes) if (Mesh) { Capture->ShowOnlyComponent(Mesh); PlacementMeshes.Add(Mesh); }
	}
	const auto& POV=PC->PlayerCameraManager->GetCameraCacheView();
	PlacementCapture->SetActorLocationAndRotation(POV.Location,POV.Rotation);
	Capture->FOVAngle=POV.FOV; Capture->ProjectionType=POV.ProjectionMode; Capture->OrthoWidth=POV.OrthoWidth;
	Capture->bUseCustomProjectionMatrix=true; Capture->CustomProjectionMatrix=Projection.ProjectionMatrix;
	Capture->CaptureScene();
}

UMaterialInstanceDynamic* UGuLiSceneUIWidget::GetSurfaceInstance(UTexture* Texture)
{
	if (!Texture) return nullptr;
	if (const auto* Existing=SurfaceInstances.Find(Texture)) return Existing->Get();
	auto* Material=WidgetSurfaceMaterial.LoadSynchronous(); if (!Material) return nullptr;
	auto* Instance=UMaterialInstanceDynamic::Create(Material,this);
	Instance->SetTextureParameterValue(TEXT("WidgetTexture"),Texture);
	SurfaceInstances.Add(Texture,Instance);
	Data->SurfaceBrushes.Add(Texture,MakeShared<FSlateMaterialBrush>(*Instance,FVector2D(1)));
	return Instance;
}

void UGuLiSceneUIWidget::RefreshWorldWidgets()
{
	FGuLiPerformanceScope Timing(GetWorld(), TEXT("SceneUI.WorldPanelsMs"), LocalController.IsValid() ? LocalController->GetLocalPlayer() : nullptr);
	TArray<FGuLiSceneUIWorldWidget> Previous = MoveTemp(Data->WorldWidgets); Data->WorldWidgets.Reset();
	auto* PC=LocalController.Get();
	const APawn* Pawn=PC ? PC->GetPawn() : nullptr;
	const auto* Source=Pawn && !bModalHidden ? Pawn->FindComponentByClass<UGuLiShipWorldHUDComponent>() : nullptr;
	if (Source) Source->GatherSceneUIWidgets(Data->WorldWidgets);
	for (const auto& W : Data->WorldWidgets) if (auto* Texture=W.Texture.Get())
		GetSurfaceInstance(Texture);
	if (Previous != Data->WorldWidgets) { ++Data->ContentRevision; ++Data->SurfaceRevision; InvalidatePaintPart(EGuLiSceneUIPaintPart::Panels); }
	// Surface instances are released after Slate resources during NativeDestruct.
}

void UGuLiSceneUIWidget::BeginHUDFrame()
{
	Data->PendingHUDShapes.Reset();
	Data->OverviewBars.Reset();
	Data->bPendingHUD = true;
}
void UGuLiSceneUIWidget::AddOverviewHealthBar(const FGuLiSceneUIHealthBar& Bar)
{
	if (Data->bPendingHUD) Data->OverviewBars.Add(Bar);
}
void UGuLiSceneUIWidget::EndHUDFrame()
{
	if (!Data->bPendingHUD) return;
	Data->bPendingHUD = false;
	if (Data->HUDShapes != Data->PendingHUDShapes)
	{
		Swap(Data->HUDShapes, Data->PendingHUDShapes); ++Data->ContentRevision; ++Data->HUDRevision;
		InvalidatePaintPart(EGuLiSceneUIPaintPart::HUD);
	}
	Data->HUDFrame = GFrameCounter;
}
void UGuLiSceneUIWidget::AddScreenLine(float X1, float Y1, float X2, float Y2, FLinearColor Color, float Width)
{
	if (Color.A <= 0) return;
	auto& S = Data->PendingHUDShapes.AddDefaulted_GetRef(); S.A={X1,Y1}; S.B={X2,Y2}; S.Color=Opaque(Color); S.Width=Width;
}
void UGuLiSceneUIWidget::AddScreenRect(FLinearColor Color, float X, float Y, float W, float H)
{
	if (Color.A <= 0 || W<=0 || H<=0) return;
	auto& S=Data->PendingHUDShapes.AddDefaulted_GetRef(); S.Kind=FGuLiSceneUIWidgetData::EShape::Rect; S.A={X,Y}; S.B={W,H}; S.Color=Opaque(Color);
}
void UGuLiSceneUIWidget::AddScreenDisc(FVector2D Center, float Radius, FLinearColor Color)
{
	if (Color.A<=0) return;
	auto& S=Data->PendingHUDShapes.AddDefaulted_GetRef(); S.Kind=FGuLiSceneUIWidgetData::EShape::Disc; S.A=Center; S.Width=Radius; S.Color=Opaque(Color);
}
void UGuLiSceneUIWidget::AddScreenImage(UTexture2D* Texture, FVector2D Position, FVector2D Size)
{
	if (!Texture || !GetSurfaceInstance(Texture)) return;
	auto& S=Data->PendingHUDShapes.AddDefaulted_GetRef(); S.Kind=FGuLiSceneUIWidgetData::EShape::Image; S.Texture=Texture; S.A=Position; S.B=Size;
}
void UGuLiSceneUIWidget::AddScreenText(const FString& Text, FLinearColor Color, float X, float Y)
{
	if (Color.A<=0) return;
	auto& S=Data->PendingHUDShapes.AddDefaulted_GetRef(); S.Kind=FGuLiSceneUIWidgetData::EShape::Text; S.Text=Text; S.Color=Opaque(Color); S.A={X,Y};
}

void UGuLiSceneUIWidget::AddWorldLine(const FVector& Start, const FVector& End, FLinearColor Color, float Width)
{
	if (Color.A<=0) return;
	auto& S=Data->PendingHUDShapes.AddDefaulted_GetRef(); S.Kind=FGuLiSceneUIWidgetData::EShape::WorldLine;
	S.WorldA=Start; S.WorldB=End; S.Color=Opaque(Color); S.Width=Width;
}

bool UGuLiSceneUIWidget::ProjectWorldLineToScreen(const FVector& Start, const FVector& End, FVector2D& A, FVector2D& B) const
{
	const auto* PC=LocalController.Get(); const auto* Player=PC ? PC->GetLocalPlayer() : nullptr;
	FSceneViewProjectionData Projection;
	if (!Player || !Player->ViewportClient || !Player->ViewportClient->Viewport
		|| !Player->GetProjectionData(Player->ViewportClient->Viewport,Projection)) return false;
	FVector4 P,Q;
	if (!ClipLine(Projection.ComputeViewProjectionMatrix(),Start,End,P,Q)) return false;
	const auto Rect=Projection.GetConstrainedViewRect();
	auto Pixels=[&Rect](const FVector4& V) { return FVector2D((V.X/V.W*.5+.5)*Rect.Width(),(.5-V.Y/V.W*.5)*Rect.Height()); };
	A=Pixels(P); B=Pixels(Q); return !A.ContainsNaN() && !B.ContainsNaN();
}

FVector2D UGuLiSceneUIWidget::ToPlayerScreen(const FVector2D& ViewportPosition) const
{
	const auto* PC=LocalController.Get(); const auto* Player=PC ? PC->GetLocalPlayer() : nullptr;
	FSceneViewProjectionData Projection;
	return Player && Player->ViewportClient && Player->ViewportClient->Viewport
		&& Player->GetProjectionData(Player->ViewportClient->Viewport,Projection)
		? ViewportPosition-FVector2D(Projection.GetConstrainedViewRect().Min) : ViewportPosition;
}

void UGuLiSceneUIWidget::PaintSceneUI(const FGeometry& Geometry, FSlateWindowElementList& Elements, int32 Layer, EGuLiSceneUIPaintPart Part) const
{
	TRACE_CPUPROFILER_EVENT_SCOPE(GuLiSceneUI_Paint);
    ++Data->PaintCalls[uint8(Part)];
	FGuLiPerformanceScope Timing(GetWorld(), TEXT("SceneUI.PaintMs"), LocalController.IsValid() ? LocalController->GetLocalPlayer() : nullptr);
	auto* PC=LocalController.Get();
	if (!PC || !PC->PlayerCameraManager || bModalHidden || Geometry.GetLocalSize().X<=0 || Geometry.GetLocalSize().Y<=0) return;
	const auto* Player=PC->GetLocalPlayer(); FSceneViewProjectionData Projection;
	if (!Player || !Player->ViewportClient || !Player->ViewportClient->Viewport
		|| !Player->GetProjectionData(Player->ViewportClient->Viewport, Projection)) return;
	const bool Combined = Part == EGuLiSceneUIPaintPart::Combined;
	const bool Background = Combined || Part == EGuLiSceneUIPaintPart::Background;
	const bool World = Combined || Part == EGuLiSceneUIPaintPart::World;
	const bool HUD = Combined || Part == EGuLiSceneUIPaintPart::HUD;
	const bool Panels = Combined || Part == EGuLiSceneUIPaintPart::Panels;
	const uint64 Revision = Combined ? Data->ContentRevision : HUD ? Data->HUDRevision : Panels ? Data->SurfaceRevision : Background ? Data->BackgroundRevision : Data->WorldRevision;
	const auto* Camera=Cast<AGuLiCommanderCameraPawn>(PC->GetViewTarget());
	FVector4f UIRange(0,0,0,0);
	if(GroundState)
	{
		const auto* Settings=GetDefault<UGuLiGroundSceneUISettings>();
		UIRange=FVector4f(Settings->FadeStartCm,Settings->FadeEndCm,0,0);
	}
	else if (!Camera) if (const auto* Policy=GetWorld()->GetSubsystem<UGuLiCommanderLODSubsystem>())
	{
		const auto& Settings=Policy->GetSettings();
		UIRange=FVector4f(Settings.NearEnterDistance,Settings.NearHoldDistance,Settings.NearEnterScreen,Settings.NearHoldScreen);
	}
	FViewBatch View(Geometry, Elements, Data->GeometryCaches[uint8(Part)], Revision, Projection, Layer+1,UIRange);
	const bool PrepareGeometry = View.bBuild || !View.bOptimizedPaint;
	const bool bOverview=Camera && Camera->IsOverviewPresentation();
	Elements.PushClip(FSlateClippingZone(Geometry));
	if (Background && Data->OutlineBrush && !bOverview && GuLiLocalTeamColors::IsAssigned(GuLiLocalTeamColors::GetViewTeam(PC)))
	{
		const FVector2D Size(View.Rect.Width(), View.Rect.Height());
		FSlateDrawElement::MakeBox(Elements, Layer, Geometry.ToPaintGeometry(FVector2f(Size*View.Scale),
			FSlateLayoutTransform(FVector2f(View.Inset*View.Scale))), Data->OutlineBrush.Get());
	}
	if (Background && Data->PlacementBrush)
	{
		const FVector2D Size(View.Rect.Width(), View.Rect.Height());
		FSlateDrawElement::MakeBox(Elements,Layer,Geometry.ToPaintGeometry(FVector2f(Size*View.Scale),
			FSlateLayoutTransform(FVector2f(View.Inset*View.Scale))),Data->PlacementBrush.Get());
	}
	if (World && PrepareGeometry && !bOverview && Presentation.IsValid())
	{

		const EGuLiTeam Team=GuLiLocalTeamColors::GetViewTeam(PC);
		for (bool SelectedPass : {false, true}) for (const auto& Ring : Data->Rings)
			if (Ring.bSelected==SelectedPass)
			{
				const float Opacity=View.WorldUIOpacity(Ring.Center,Ring.OuterRadiusCm,Ring.bSelected);
				TGuardValue<float> Detail(View.DetailOpacity,Opacity);
				if (Opacity>0) View.Ring(Ring,GuLiLocalTeamColors::GetUI(Ring.Team,Team).CopyWithNewOpacity(Opacity));
			}
		if (const auto* Commander=Cast<AGuLiCommanderPlayerController>(PC); Commander && Commander->IsCommanderViewActive()) if (const auto* Routes=RouteData.Get())
		{

			for (const auto& Line : Data->Routes) View.WorldLine(Line.Start, Line.End, 1.5f, FLinearColor(.08f,.94f,.20f,1));
		}
	}
	if (World && PrepareGeometry && !bOverview)
	{
		const auto ViewTeam=GuLiLocalTeamColors::GetViewTeam(PC);
		const FRotationMatrix CameraAxes(PC->PlayerCameraManager->GetCameraRotation());
		static const TArray<FVector2D> HaloDirections=[] { TArray<FVector2D> R; for (int32 I=0; I<48; ++I) { const double A=I*2.0*PI/48; R.Add({FMath::Cos(A),FMath::Sin(A)}); } return R; }();
		for (const auto& Halo : Data->Halos)
		{
			const float Opacity=View.WorldUIOpacity(Halo.Center,float(Halo.Radii.GetMax()));
			if (Opacity<=0) continue;
			TGuardValue<float> Detail(View.DetailOpacity,Opacity);
			const FLinearColor Color=GuLiLocalTeamColors::GetUI(Halo.Team,ViewTeam).CopyWithNewOpacity(Opacity);
			const FVector Right=CameraAxes.GetScaledAxis(EAxis::Y)*Halo.Radii.X, Up=CameraAxes.GetScaledAxis(EAxis::Z)*Halo.Radii.Y;
			for (int32 I=0; I<48; ++I)
			{ const auto A=HaloDirections[I], B=HaloDirections[(I+1)%48]; View.WorldLine(Halo.Center+Right*A.X+Up*A.Y,Halo.Center+Right*B.X+Up*B.Y,2.f,Color); }
		}
		for (const auto& Ring : Data->ActorRings)
		{
			const float Opacity=View.WorldUIOpacity(Ring.Center,Ring.OuterRadiusCm,Ring.bSelected);
			TGuardValue<float> Detail(View.DetailOpacity,Opacity);
			if (Opacity>0) View.Ring(Ring,GuLiLocalTeamColors::GetUI(Ring.Team,ViewTeam).CopyWithNewOpacity(Opacity));
		}
	}
	if (World && View.bBuild) for (const auto& Line : Data->PlacementLocalLines)
		View.WorldLine(Data->PlacementTransform.TransformPosition(Line.Key),Data->PlacementTransform.TransformPosition(Line.Value),1,
			Data->bPlacementValid ? FLinearColor(.04f,1,.12f) : FLinearColor(1,.03f,.02f));
	if (HUD && Data->HUDFrame!=MAX_uint64 && GFrameCounter-Data->HUDFrame<=1) for (const auto& S : Data->HUDShapes)
	{
		if (!PrepareGeometry && S.Kind != FGuLiSceneUIWidgetData::EShape::Image
			&& S.Kind != FGuLiSceneUIWidgetData::EShape::Text) continue;
		switch (S.Kind)
		{
		case FGuLiSceneUIWidgetData::EShape::Line: View.Line(S.A+View.Inset,S.B+View.Inset,S.Width,S.Color); break;
		case FGuLiSceneUIWidgetData::EShape::WorldLine: View.WorldLine(S.WorldA,S.WorldB,S.Width,S.Color); break;
		case FGuLiSceneUIWidgetData::EShape::Rect: View.Box(S.A+View.Inset,S.B,S.Color); break;
		case FGuLiSceneUIWidgetData::EShape::Disc:
		{
			static const TArray<FVector2D> Directions=[] { TArray<FVector2D> R; for (int32 I=0; I<=32; ++I) { const double A=I*PI/16; R.Add({FMath::Cos(A),FMath::Sin(A)}); } return R; }();
			if (View.bBuild) for (int32 I=0; I<32; ++I)
				View.Triangle(S.A+View.Inset,S.A+View.Inset+Directions[I]*S.Width,S.A+View.Inset+Directions[I+1]*S.Width,S.Color);
			break;
		}
		case FGuLiSceneUIWidgetData::EShape::Image:
			if (const auto* Brush=Data->SurfaceBrushes.Find(S.Texture.Get()); Brush && Brush->IsValid()) {
				FSlateDrawElement::MakeBox(Elements,Layer+2,Geometry.ToPaintGeometry(FVector2f(S.B*View.Scale),
					FSlateLayoutTransform(FVector2f((S.A+View.Inset)*View.Scale))), Brush->Get()); } break;
		case FGuLiSceneUIWidgetData::EShape::Text:
			FSlateDrawElement::MakeText(Elements,Layer+2,Geometry.ToPaintGeometry(FSlateLayoutTransform(FVector2f((S.A+View.Inset)*View.Scale))),
				S.Text,FCoreStyle::GetDefaultFontStyle("Regular",10),ESlateDrawEffect::None,S.Color); break;
		}
	}
	if (World || HUD) View.Submit();
	if (World)
	{
		const float DPI = bOverview ? UWidgetLayoutLibrary::GetViewportScale(this) : 1.f;
		const FBox2D Viewport(View.Inset, View.Inset + FVector2D(View.Rect.Width(), View.Rect.Height()));
		const GuLiHealthGrid::FCanvas Canvas(Geometry, View.Scale, Viewport);
		auto& Cache = Data->WorldBarCache;
		if (Cache.Begin(View.Matrix,Canvas,Data->BarRevision,DPI,bOverview,
			CVarSceneUIProjectionCache.GetValueOnGameThread()!=0))
		{
			const FGuLiHealthBarView BarView(Projection, FVector2D(Projection.GetViewRect().Size()), &View.Matrix);
			Data->BarLayout.ProjectVisible(Data->Bars, Viewport, [&](int32 Index, FBox2D& Bounds, float& Opacity)
			{
				const auto& Bar = Data->Bars[Index];
				Opacity = Bar.Opacity;
				if (Opacity <= 0) return false;
				if (!bOverview) return Data->BarLayout.WorldBounds(BarView, Bar, Bounds);
				FVector2D Anchor;
				if (!View.Project(Bar.Center, Anchor)) return false;
				Bounds = FGuLiHealthBarLayout::OverviewBounds(Bar, Anchor, DPI);
				return true;
			});
			for (const auto& Item : Data->BarLayout.Visible)
			{
				const auto& Bar = Data->Bars[Item.Index];
				Cache.Mesh.Add(Canvas, Item.Bounds.Min, Item.Bounds.GetSize(),
					{Bar.Fraction * Bar.MaxHealth, Bar.MaxHealth}, {Bar.ShieldFraction * Bar.MaxShield, Bar.MaxShield},
					Item.Opacity, bOverview ? DPI : GuLiHealthGrid::FMarkerSize::StylePixel(Item.Bounds.GetSize().X));
			}
		}
		if (!Data->BarLayout.Visible.IsEmpty())
		{
			Cache.Mesh.Submit(Elements, View.Layer);
			++Cache.Submissions;
		}
	}
	if (World && PrepareGeometry) {Data->WorldUIDetailed=View.WorldUIDetailed;Data->WorldUICulled=View.WorldUICulled;}
	if (const auto* Commander=Cast<AGuLiCommanderPlayerController>(PC); World && Commander && Commander->IsCommanderViewActive())
		if (!Data->Routes.IsEmpty() && RouteData && !bOverview && GuLiMoveLatency::IsEnabled())
		{
			TArray<FGuLiSceneUILine,TInlineAllocator<64>> VisibleLines;
			for (const auto& Line:Data->Routes)
			{
				FVector4 P,Q;
				if (ClipLine(View.Matrix,Line.Start,Line.End,P,Q) && !View.ToPixels(P).Equals(View.ToPixels(Q),UE_SMALL_NUMBER))
					VisibleLines.Add(Line);
			}
			RouteData->RecordSceneUISubmission(VisibleLines);
		}
	if (Panels) for (const auto& W : Data->WorldWidgets)
		if (const auto* Brush=Data->SurfaceBrushes.Find(W.Texture.Get()); Brush && Brush->IsValid())
			View.WidgetSurface(W,FSlateApplication::Get().GetRenderer()->GetResourceHandle(**Brush));
	Elements.PopClip();
}
bool UGuLiSceneUIWidget::HasLocalMovePreview() const
{ return RouteData && RouteData->HasLocalMovePreview(); }

FString UGuLiSceneUIWidget::GetFrameStatsJson() const
{
 if (!Data) return TEXT("{}");
 int32 Vertices=0,Indices=0,Batches=0; uint64 Builds=0,Hits=0,Submissions=0; SIZE_T CapacityBytes=0;
 for (const auto& Cache:Data->GeometryCaches)
 {
     Builds+=Cache.Builds; Hits+=Cache.Hits; Submissions+=Cache.Submissions;
     for (const auto& B:Cache.Batches)
     { Vertices+=B->Vertices.Num(); Indices+=B->Indices.Num(); Batches+=!B->Indices.IsEmpty();
       CapacityBytes+=B->Vertices.GetAllocatedSize()+B->Indices.GetAllocatedSize(); }
 }
 FString Result=FString::Printf(TEXT("{\"hud_shapes\":%d,\"hud_expired\":%s,\"rings\":%d,\"health_bars\":%d,\"route_lines\":%d,\"world_panels\":%d,\"content_revision\":%llu,\"cached_vertices\":%d,\"surface_resources\":%d,\"background_revision\":%llu,\"world_revision\":%llu,\"hud_revision\":%llu,\"panel_revision\":%llu,\"ring_samples\":%llu,\"ring_immediate_samples\":%llu,\"ring_cache_hits\":%llu,\"paint_calls\":[%llu,%llu,%llu,%llu,%llu],\"invalidations\":[%llu,%llu,%llu,%llu,%llu],\"cached_indices\":%d,\"cached_batches\":%d,\"geometry_builds\":%llu,\"geometry_cache_hits\":%llu,\"geometry_submissions\":%llu,\"geometry_capacity_bytes\":%llu,\"indexed_geometry\":%s,\"optimized_paint\":%s}"),
 Data->HUDShapes.Num(), Data->HUDFrame==MAX_uint64 ? TEXT("true"):TEXT("false"), Data->Rings.Num()+Data->ActorRings.Num(),Data->Bars.Num(),Data->Routes.Num(),Data->WorldWidgets.Num(),Data->ContentRevision,Vertices,SurfaceInstances.Num(),Data->BackgroundRevision,Data->WorldRevision,Data->HUDRevision,Data->SurfaceRevision,
 Data->RingPositions.OrdinarySamples+Data->UnitRingPositions.OrdinarySamples,Data->RingPositions.ImmediateSamples+Data->UnitRingPositions.ImmediateSamples,Data->RingPositions.Hits+Data->UnitRingPositions.Hits,
 Data->PaintCalls[0],Data->PaintCalls[1],Data->PaintCalls[2],Data->PaintCalls[3],Data->PaintCalls[4],
 Data->InvalidationCalls[0],Data->InvalidationCalls[1],Data->InvalidationCalls[2],Data->InvalidationCalls[3],Data->InvalidationCalls[4],
 Indices,Batches,Builds,Hits,Submissions,uint64(CapacityBytes),
 CVarSceneUIIndexedGeometry.GetValueOnGameThread() ? TEXT("true"):TEXT("false"),
 CVarSceneUIOptimizedPaint.GetValueOnGameThread() ? TEXT("true"):TEXT("false"));
 Result.LeftChopInline(1);
 Result+=FString::Printf(TEXT(",\"world_ui_detailed\":%u,\"world_ui_culled\":%u,\"outline_max_distance_cm\":%.1f}"),Data->WorldUIDetailed,Data->WorldUICulled,Data->OutlineMaximumDistance);
 Result.LeftChopInline(1);
 Result+=FString::Printf(TEXT(",\"health_bar_drawn\":%d,\"health_bar_projected\":%d,\"health_bar_publications\":%llu,\"health_bar_builds\":%llu,\"health_bar_cache_hits\":%llu,\"health_bar_submissions\":%llu}"),
     Data->BarLayout.Visible.Num(),Data->BarLayout.Projected,Data->BarLayout.Publications,
     Data->WorldBarCache.Builds,Data->WorldBarCache.Hits,Data->WorldBarCache.Submissions);
 if(GroundState){Result.LeftChopInline(1);Result+=TEXT(",\"ground_feedback\":")+GroundState->GetStatsJson()+TEXT("}");}
 return Result;
}

const FGuLiPilotHealthFrame& UGuLiSceneUIWidget::GetPilotHealthFrame(const UGuLiXuntianGunnery& Gun,
	const FGuLiHealthBarView& View, const GuLiHealthGrid::FCanvas& Canvas, FVector Hull) const
{
	const auto* Presented = Presentation.Get();
	const auto* Roster = Presented ? Presented->GetSoldierRoster() : nullptr;
	auto Vitals = [&](const FGuLiCombatTargetSnapshot& C) -> const FGuLiSceneUIHealthBar*
	{
		if (bModalHidden || !IsVisible()) return nullptr;
		return C.Handle.Kind == EGuLiTargetKind::CommanderSoldier ? Data->PilotSoldierBars.Find(C.Handle.LocalId)
			: Data->PilotActorBars.Find(C.CollisionActor.Get());
	};
	auto ReadModel = [&](const FGuLiCombatTargetSnapshot& C, FGuLiHealthBarModel& Model)
	{
		if (const auto* Bar = Vitals(C)) { Model = *Bar; return true; }
		if (C.Handle.Kind != EGuLiTargetKind::CommanderSoldier) return FGuLiWorldHealthBars::ReadActorModel(C.CollisionActor.Get(), Model);
		const FGuLiSoldierId Id(C.Handle.LocalId);
		const auto* State = Roster ? Roster->FindSoldierState(Id) : nullptr;
		return State && Data->WorldBars.ReadSoldierModel(*Presented, Id, State->UnitTypeId, Model);
	};
	return Data->BarLayout.PilotFrame(Gun, View, Canvas, Hull, Data->PilotVitalRevision, GetWorld()->GetTimeSeconds(), ReadModel, Vitals);
}

FString UGuLiSceneUIWidget::GetHealthBarLayoutJson(bool bIncludeCandidates) const
{
	return Data ? Data->BarLayout.Describe(Data->Bars, bIncludeCandidates) : TEXT("{}");
}

void UGuLiSceneUIWidget::BackgroundChanged()
{
    ++Data->BackgroundRevision;++Data->ContentRevision;
    InvalidatePaintPart(EGuLiSceneUIPaintPart::Background);
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Widgets/SWindow.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGuLiSceneUIIndexedGeometryTest,
    "GuLiStrike.Commander.UI.SceneUI.IndexedGeometryEquivalence",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGuLiSceneUIIndexedGeometryTest::RunTest(const FString&)
{
    auto* Option=CVarSceneUIIndexedGeometry.AsVariable();
    const int32 Previous=Option->GetInt();
    ON_SCOPE_EXIT { Option->Set(Previous,ECVF_SetByConsole); };
    const FGeometry Geometry=FGeometry::MakeRoot(FVector2D(1920,1080),FSlateLayoutTransform(1.25f),
        FSlateRenderTransform(FScale2D(1.2f,.8f),FVector2f(3.25f,-8.5f)));
    FSlateWindowElementList Elements(SNew(SWindow));
    FSceneViewProjectionData Projection;
    Projection.SetViewRectangle(FIntRect(0,0,1600,900));
    Projection.SetConstrainedViewRectangle(FIntRect(50,30,1550,870));
    Projection.ViewOrigin=FVector::ZeroVector;
    Projection.ViewRotationMatrix=FMatrix::Identity;
    Projection.ProjectionMatrix=FScaleMatrix(FVector(.001));
    FGuLiSceneUIWidgetData::FGeometryCache Cache;
    TArray<FSlateVertex> Reference;
    int32 ReferenceVertices=0;
    for (int32 Indexed : {0,1})
    {
        Option->Set(Indexed,ECVF_SetByConsole);
        FViewBatch View(Geometry,Elements,Cache,1,Projection,0);
        TestTrue(TEXT("Changing representation invalidates the existing geometry cache"),View.bBuild);
        for (int32 I=0;I<600;++I)
        {
            FGuLiSceneUIRing Ring;
            Ring.Center=FVector((I%5)*80-160,(I%7)*60-180,500);
            Ring.OuterRadiusCm=100;Ring.bSelected=I%3==0;
            View.Ring(Ring,FLinearColor(.1f,.6f,.9f,1));
        }
        // Boundary clipping, near-plane rejection, zero radius and transparent input
        // all retain the original triangle path and submission order.
        for (const FVector Center : {FVector(980,0,500),FVector(0,980,500),FVector(0,0,-50),FVector(3000,0,500)})
        {
            FGuLiSceneUIRing Ring;Ring.Center=Center;Ring.OuterRadiusCm=100;Ring.bSelected=true;
            View.Ring(Ring,FLinearColor(.8f,.2f,.1f,.5f));
            Ring.OuterRadiusCm=0;View.Ring(Ring,FLinearColor::White);
        }
        View.Line(FVector2D(10,15),FVector2D(200,250),2,FLinearColor::White);
        View.Line(FVector2D(20,20),FVector2D(20,20),3,FLinearColor::White);
        View.Box(FVector2D(100,150),FVector2D(180,20),FLinearColor(.2f,.3f,.4f));
        View.Box(FVector2D(100,150),FVector2D(180,20),FLinearColor::Transparent);
        TArray<FSlateVertex> Expanded;int32 VertexCount=0;
        for (const auto& Batch:Cache.Batches)
        {
            TestTrue(TEXT("Every batch respects the existing index limit"),Batch->Vertices.Num()<=60000);
            VertexCount+=Batch->Vertices.Num();
            for (const SlateIndex Index:Batch->Indices)
            {
                if (!Batch->Vertices.IsValidIndex(Index)) {AddError(TEXT("Out-of-range Slate vertex index"));return false;}
                Expanded.Add(Batch->Vertices[Index]);
            }
        }
        if (!Indexed) {Reference=MoveTemp(Expanded);ReferenceVertices=VertexCount;}
        else
        {
            TestTrue(TEXT("Shared vertices reduce vertex work by at least half"),VertexCount<ReferenceVertices/2);
            if (!TestEqual(TEXT("Triangle count and order are preserved"),Expanded.Num(),Reference.Num())) return false;
            bool Equal=true;
            for (int32 I=0;I<Expanded.Num() && Equal;++I)
            {
                const auto& A=Reference[I];const auto& B=Expanded[I];
                Equal=A.Position==B.Position && A.Color==B.Color && A.SecondaryColor==B.SecondaryColor;
                for (int32 UV=0;UV<4;++UV) Equal=Equal && A.TexCoords[UV]==B.TexCoords[UV];
            }
            TestTrue(TEXT("Every submitted triangle has identical transformed positions, UVs and colors"),Equal);
        }
        FViewBatch Reuse(Geometry,Elements,Cache,1,Projection,0);
        TestFalse(TEXT("Unchanged input reuses geometry"),Reuse.bBuild);
    }
    FViewBatch Removed(Geometry,Elements,Cache,2,Projection,0);
    TestTrue(TEXT("Source removal invalidates geometry"),Removed.bBuild);
    for (const auto& Batch:Cache.Batches) TestTrue(TEXT("No stale triangles after source removal"),Batch->Indices.IsEmpty());
    return !HasAnyErrors();
}
#endif
