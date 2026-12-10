#include "GenesisDistrictBuilder.h"

#include "GenesisTypes.h"
#include "Genesis/District.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

static_assert(int32(EGenesisBuildingUse::BeachClub) + 1 == int32(genesis::BuildingUse::Count), "EGenesisBuildingUse must mirror genesis::BuildingUse");

AGenesisDistrictChunk::AGenesisDistrictChunk()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent->SetMobility(EComponentMobility::Static);
}

void AGenesisDistrictChunk::AddInstance(int32 Layer, const FGenesisMeshStyle& Style, const FTransform& WorldTransform)
{
	if (!Style.Mesh) return;
	if (Layers.Num() <= Layer) Layers.SetNum(Layer + 1);
	TObjectPtr<UHierarchicalInstancedStaticMeshComponent>& Comp = Layers[Layer];
	if (!Comp)
	{
		Comp = NewObject<UHierarchicalInstancedStaticMeshComponent>(this, *FString::Printf(TEXT("Layer_%d"), Layer));
		Comp->SetMobility(EComponentMobility::Static);
		Comp->SetStaticMesh(Style.Mesh);
		if (Style.Material) Comp->SetMaterial(0, Style.Material);
		Comp->SetupAttachment(RootComponent);
		Comp->RegisterComponent();
		AddInstanceComponent(Comp);
	}
	Comp->AddInstance(WorldTransform, true);
}

AGenesisDistrictBuilder::AGenesisDistrictBuilder()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	FallbackCube = Cube.Object;
}

void AGenesisDistrictBuilder::ClearDistrict()
{
	for (AGenesisDistrictChunk* C : Chunks)
	{
		if (IsValid(C)) C->Destroy();
	}
	Chunks.Reset();
}

void AGenesisDistrictBuilder::BuildDistrict()
{
	ClearDistrict();
	genesis::DistrictSpec Spec;
	Spec.Seed = uint64(Seed);
	Spec.SizeXM = SizeEastM;
	Spec.SizeYM = SizeNorthM;
	const genesis::DistrictPlan Plan = genesis::GenerateDistrict(Spec);
	const std::string Error = genesis::ValidateDistrict(Plan);
	if (!Error.empty())
	{
		LastReport = TEXT("Layout invalid: ") + GenesisConv::ToF(Error);
		return;
	}

	const FVector Origin = GetActorLocation();
	const int32 Cx = FMath::Max(1, FMath::CeilToInt(SizeEastM / ChunkSizeM));
	const int32 Cy = FMath::Max(1, FMath::CeilToInt(SizeNorthM / ChunkSizeM));
	TArray<AGenesisDistrictChunk*> Grid;
	Grid.SetNumZeroed(Cx * Cy);
	auto ChunkAt = [&](double EastM, double NorthM) {
		const int32 I = FMath::Clamp(int32(EastM / ChunkSizeM), 0, Cx - 1);
		const int32 J = FMath::Clamp(int32(NorthM / ChunkSizeM), 0, Cy - 1);
		AGenesisDistrictChunk*& C = Grid[J * Cx + I];
		if (!C)
		{
			FActorSpawnParameters P;
			P.Name = MakeUniqueObjectName(GetWorld(), AGenesisDistrictChunk::StaticClass(), *FString::Printf(TEXT("DistrictChunk_%d_%d"), I, J));
			const FVector Center = GenesisConv::DistrictToWorld((I + 0.5) * ChunkSizeM, (J + 0.5) * ChunkSizeM, 0.0, Origin);
			C = GetWorld()->SpawnActor<AGenesisDistrictChunk>(Center, FRotator::ZeroRotator, P);
#if WITH_EDITOR
			C->SetActorLabel(FString::Printf(TEXT("Munkbay_Chunk_%02d_%02d"), I, J));
			C->SetFolderPath(TEXT("District/Munkbay Centraal"));
#endif
			Chunks.Add(C);
		}
		return C;
	};
	auto StyleOr = [this](const FGenesisMeshStyle& S) {
		FGenesisMeshStyle Out = S;
		if (!Out.Mesh) Out.Mesh = FallbackCube;
		return Out;
	};

	// Buildings: one layer per use, box scaled to footprint and height.
	for (const genesis::Lot& L : Plan.Lots)
	{
		const EGenesisBuildingUse Use = EGenesisBuildingUse(uint8(L.Use));
		const FGenesisMeshStyle* Found = BuildingStyles.Find(Use);
		const FGenesisMeshStyle Style = StyleOr(Found ? *Found : FGenesisMeshStyle());
		const genesis::Vec2 C = L.Footprint.Center();
		const FVector Loc = GenesisConv::DistrictToWorld(C.X, C.Y, L.HeightM * 0.5, Origin);
		const FVector Scale(L.Footprint.Height(), L.Footprint.Width(), L.HeightM); // X north (m), Y east (m), Z up (m)
		ChunkAt(C.X, C.Y)->AddInstance(int32(L.Use), Style, FTransform(FRotator::ZeroRotator, Loc, Scale));
	}

	// Roads: flat slabs along each segment, sidewalks as slightly raised slabs either side.
	const int32 RoadLayer = int32(genesis::BuildingUse::Count);
	for (const genesis::RoadSegment& R : Plan.Roads)
	{
		const genesis::Vec2& A = Plan.Nodes[size_t(R.NodeA)];
		const genesis::Vec2& B = Plan.Nodes[size_t(R.NodeB)];
		const double Width = genesis::RoadWidthM(R.Class);
		const double Length = std::hypot(B.X - A.X, B.Y - A.Y) + Width; // overlap at junctions
		const bool bNorthSouth = std::fabs(B.Y - A.Y) > std::fabs(B.X - A.X);
		const genesis::Vec2 Mid{(A.X + B.X) * 0.5, (A.Y + B.Y) * 0.5};
		const FVector Scale = bNorthSouth ? FVector(Length, Width, 0.3) : FVector(Width, Length, 0.3);
		ChunkAt(Mid.X, Mid.Y)->AddInstance(RoadLayer, StyleOr(RoadStyle), FTransform(FRotator::ZeroRotator, GenesisConv::DistrictToWorld(Mid.X, Mid.Y, -0.15, Origin), Scale));
	}
	for (const genesis::Block& Bk : Plan.Blocks)
	{
		const double Pad = Spec.SidewalkM;
		const genesis::Vec2 C = Bk.Bounds.Center();
		const FVector Scale(Bk.Bounds.Height() + 2 * Pad, Bk.Bounds.Width() + 2 * Pad, 0.15);
		ChunkAt(C.X, C.Y)->AddInstance(RoadLayer + 1, StyleOr(SidewalkStyle), FTransform(FRotator::ZeroRotator, GenesisConv::DistrictToWorld(C.X, C.Y, 0.075, Origin), Scale));
	}
	{
		const genesis::Vec2 C = Plan.BeachArea.Center();
		const FVector Scale(Plan.BeachArea.Height(), Plan.BeachArea.Width(), 0.5);
		ChunkAt(C.X, C.Y)->AddInstance(RoadLayer + 2, StyleOr(BeachStyle), FTransform(FRotator::ZeroRotator, GenesisConv::DistrictToWorld(C.X, C.Y, -0.25, Origin), Scale));
	}

	int32 Interiors = 0;
	for (const genesis::Lot& L : Plan.Lots) Interiors += L.bInterior ? 1 : 0;
	LastReport = FString::Printf(TEXT("%d lots, %d blocks, %d road segments (%.1f km), %d interiors, %d chunks"), int32(Plan.Lots.size()), int32(Plan.Blocks.size()),
		int32(Plan.Roads.size()), Plan.TotalRoadLengthM() / 1000.0, Interiors, Chunks.Num());
}
