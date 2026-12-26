// STATUS: not compiled (see header).
#include "GenesisBuildingActor.h"

#include "GenesisInteractables.h"
#include "GenesisTypes.h"
#include "Genesis/Interior.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
// Lot-local plan metres (X east, Y north, Z up) -> actor-relative Unreal cm (X north, Y east, Z up).
FVector ToUE(const genesis::Vec3& P) { return FVector(P.Y * 100.0, P.X * 100.0, P.Z * 100.0); }
FVector NormalToUE(const genesis::Vec3& N) { return FVector(N.Y, N.X, N.Z); }
FLinearColor ToColor(const genesis::LinearColor& C) { return FLinearColor(float(C.R), float(C.G), float(C.B), 1.f); }

FCriticalSection PlanLock;
TMap<int64, TSharedPtr<const genesis::DistrictPlan>> PlanCache;
} // namespace

TSharedPtr<const genesis::DistrictPlan> AGenesisBuildingActor::GetPlan(int64 Seed)
{
	FScopeLock Lock(&PlanLock);
	if (const TSharedPtr<const genesis::DistrictPlan>* Found = PlanCache.Find(Seed)) return *Found;
	genesis::DistrictSpec Spec;
	Spec.Seed = uint64(Seed);
	TSharedPtr<const genesis::DistrictPlan> Plan = MakeShared<genesis::DistrictPlan>(genesis::GenerateDistrict(Spec));
	PlanCache.Add(Seed, Plan);
	return Plan;
}

AGenesisBuildingActor::AGenesisBuildingActor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.5f; // the detail switch needs no per-frame precision
	DetailMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("DetailMesh"));
	RootComponent = DetailMesh;
	DetailMesh->bUseComplexAsSimpleCollision = true; // walls and glass block exactly where they are drawn
	FarMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("FarMesh"));
	FarMesh->SetupAttachment(DetailMesh);
	FarMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	FallbackCube = Cube.Object;
}

void AGenesisBuildingActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Rebuild();
}

void AGenesisBuildingActor::BeginPlay()
{
	Super::BeginPlay();
	if (DetailMesh->GetNumSections() == 0) Rebuild();
	SetDetail(true);
}

void AGenesisBuildingActor::EndPlay(const EEndPlayReason::Type Reason)
{
	ClearSpawned();
	Super::EndPlay(Reason);
}

void AGenesisBuildingActor::ClearSpawned()
{
	for (AActor* A : SpawnedActors)
		if (IsValid(A)) A->Destroy();
	SpawnedActors.Reset();
	for (UInstancedStaticMeshComponent* L : InteriorLayers)
		if (L) L->DestroyComponent();
	InteriorLayers.Reset();
	for (USceneComponent* L : InteriorLights)
		if (L) L->DestroyComponent();
	InteriorLights.Reset();
}

void AGenesisBuildingActor::Rebuild()
{
	ClearSpawned();
	DetailMesh->ClearAllMeshSections();
	FarMesh->ClearAllMeshSections();
	const TSharedPtr<const genesis::DistrictPlan> Plan = GetPlan(WorldSeed);
	if (!Plan.IsValid() || LotIndex < 0 || LotIndex >= int32(Plan->Lots.size()))
	{
		BuildReport = TEXT("Ongeldig kavelnummer");
		return;
	}
	const genesis::Lot& L = Plan->Lots[size_t(LotIndex)];
	if (L.Use == genesis::BuildingUse::Station)
	{
		BuildReport = TEXT("Station: wordt gebouwd door AGenesisStationActor");
		return;
	}
	const int32 Floors = L.bInterior ? FMath::Min(L.Floors, InteriorFloors) : 0;
	const genesis::EnterableBuilding B = Floors > 0 ? genesis::BuildEnterableBuilding(L, LotIndex, uint64(WorldSeed), Floors) : [&]
	{
		genesis::EnterableBuilding Closed;
		Closed.Design = genesis::DesignBuilding(L, LotIndex, uint64(WorldSeed));
		Closed.Mesh = genesis::BuildBuildingMesh(Closed.Design, Closed.Options);
		Closed.Error = "gesloten gebouw";
		return Closed;
	}();
	BuildingName = GenesisConv::ToF(B.Design.Name);
	BuildShell(B, DetailMesh, true);
	{
		genesis::MeshOptions Far;
		Far.Lod = 2;
		genesis::EnterableBuilding Boxes;
		Boxes.Design = B.Design;
		Boxes.Mesh = genesis::BuildBuildingMesh(B.Design, Far);
		BuildShell(Boxes, FarMesh, false);
	}
	bHasInterior = B.Error.empty();
	if (bHasInterior) BuildInterior(B);
	BuildReport = FString::Printf(TEXT("%s: %d driehoeken, %d ramen, %s"), *BuildingName, int32(B.Mesh.TriangleCount()), B.Mesh.WindowCount,
		bHasInterior ? TEXT("met interieur") : *GenesisConv::ToF(B.Error));
#if WITH_EDITOR
	if (!BuildingName.IsEmpty()) SetActorLabel(FString::Printf(TEXT("Lot%04d_%s"), LotIndex, *BuildingName.Replace(TEXT(" "), TEXT("_"))));
#endif
}

void AGenesisBuildingActor::BuildShell(const genesis::EnterableBuilding& B, UProceduralMeshComponent* Target, bool bCollision)
{
	const genesis::LinearColor* Colors[6] = {&B.Design.WallColor, &B.Design.GlassTint, &B.Design.FrameColor, &B.Design.TrimColor,
		&B.Design.RoofColor, &B.Design.TrimColor};
	for (int32 M = 0; M < int32(genesis::MeshMaterial::Count); ++M)
	{
		const genesis::MeshSection& S = B.Mesh.Get(genesis::MeshMaterial(M));
		if (S.Indices.empty()) continue;
		TArray<FVector> Positions;
		TArray<FVector> Normals;
		TArray<FVector2D> UVs;
		TArray<int32> Triangles;
		Positions.Reserve(int32(S.Positions.size()));
		for (const genesis::Vec3& P : S.Positions) Positions.Add(ToUE(P));
		for (const genesis::Vec3& N : S.Normals) Normals.Add(NormalToUE(N));
		for (const genesis::Vec2& T : S.UVs) UVs.Add(FVector2D(T.X, T.Y));
		// Swapping X and Y mirrors the mesh, so the winding is reversed to keep faces pointing outwards.
		Triangles.Reserve(int32(S.Indices.size()));
		for (size_t I = 0; I + 2 < S.Indices.size(); I += 3)
		{
			Triangles.Add(int32(S.Indices[I]));
			Triangles.Add(int32(S.Indices[I + 2]));
			Triangles.Add(int32(S.Indices[I + 1]));
		}
		Target->CreateMeshSection_LinearColor(M, Positions, Triangles, Normals, UVs, TArray<FLinearColor>(), TArray<FProcMeshTangent>(), bCollision);
		if (FacadeMaterials.IsValidIndex(M) && FacadeMaterials[M])
		{
			UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(FacadeMaterials[M], this);
			Mid->SetVectorParameterValue(TEXT("Tint"), ToColor(*Colors[M]));
			Mid->SetScalarParameterValue(TEXT("Roughness"), float(B.Design.WallRoughness));
			Mid->SetScalarParameterValue(TEXT("Reflectivity"), float(B.Design.GlassReflectivity));
			Target->SetMaterial(M, Mid);
		}
	}
}

UInstancedStaticMeshComponent* AGenesisBuildingActor::Boxes(const FName& Name, UStaticMesh* Mesh, UMaterialInterface* Material, bool bCollision)
{
	UInstancedStaticMeshComponent* L = NewObject<UInstancedStaticMeshComponent>(this, Name);
	L->SetStaticMesh(Mesh ? Mesh : FallbackCube.Get());
	if (Material) L->SetMaterial(0, Material);
	L->SetCollisionEnabled(bCollision ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	L->SetupAttachment(RootComponent);
	L->RegisterComponent();
	AddInstanceComponent(L);
	InteriorLayers.Add(L);
	return L;
}

void AGenesisBuildingActor::AddBox(UInstancedStaticMeshComponent* Layer, double MinX, double MinY, double MinZ, double MaxX, double MaxY, double MaxZ)
{
	if (MaxX - MinX < 1e-3 || MaxY - MinY < 1e-3 || MaxZ - MinZ < 1e-3) return;
	const genesis::Vec3 C{(MinX + MaxX) * 0.5, (MinY + MaxY) * 0.5, (MinZ + MaxZ) * 0.5};
	// The engine cube is 1 m: scale = size in metres (Unreal X = plan Y).
	Layer->AddInstance(FTransform(FRotator::ZeroRotator, ToUE(C), FVector(MaxY - MinY, MaxX - MinX, MaxZ - MinZ)), false);
}

void AGenesisBuildingActor::BuildInterior(const genesis::EnterableBuilding& B)
{
	const genesis::InteriorPlan& P = B.Plan;
	UInstancedStaticMeshComponent* Walls = Boxes(TEXT("InteriorWalls"), nullptr, InteriorWallMaterial, true);
	UInstancedStaticMeshComponent* Slabs = Boxes(TEXT("InteriorSlabs"), nullptr, FloorMaterial, true);
	UInstancedStaticMeshComponent* Stairs = Boxes(TEXT("Stairs"), nullptr, FloorMaterial, true);
	TMap<uint8, UInstancedStaticMeshComponent*> FurnitureLayers;
	int32 Lights = 0;

	for (const genesis::Box3& S : P.StairSteps) AddBox(Stairs, S.Min.X, S.Min.Y, S.Min.Z, S.Max.X, S.Max.Y, S.Max.Z);
	for (const genesis::Box3& S : P.StairGuards) AddBox(Walls, S.Min.X, S.Min.Y, S.Min.Z, S.Max.X, S.Max.Y, S.Max.Z);

	for (const genesis::FloorInterior& F : P.Floors)
	{
		for (const genesis::Box3& S : F.Slabs) AddBox(Slabs, S.Min.X, S.Min.Y, S.Min.Z, S.Max.X, S.Max.Y, S.Max.Z);
		for (const genesis::WallSegment& W : F.Walls)
		{
			const double H = W.ThicknessM * 0.5;
			if (W.bAlongX) AddBox(Walls, W.From, W.Fixed - H, F.FloorZ, W.To, W.Fixed + H, F.CeilingZ);
			else AddBox(Walls, W.Fixed - H, W.From, F.FloorZ, W.Fixed + H, W.To, F.CeilingZ);
		}
		for (const genesis::DoorPlacement& D : F.Doors)
		{
			// Lintel above the doorway up to the ceiling (walls stop at the door's edges).
			const double H = 0.06, Half = D.WidthM * 0.5;
			if (D.bAlongX) AddBox(Walls, D.Center - Half, D.Fixed - H, F.FloorZ + D.HeightM, D.Center + Half, D.Fixed + H, F.CeilingZ);
			else AddBox(Walls, D.Fixed - H, D.Center - Half, F.FloorZ + D.HeightM, D.Fixed + H, D.Center + Half, F.CeilingZ);
			// The door leaf: hinged doors between rooms, automatic sliding doors stay open (lobbies, shops).
			if (D.bAutomatic || !GetWorld() || !GetWorld()->IsGameWorld()) continue;
			const genesis::Vec3 Hinge = D.bAlongX ? genesis::Vec3{D.Center - Half, D.Fixed, F.FloorZ} : genesis::Vec3{D.Fixed, D.Center - Half, F.FloorZ};
			// Plan direction of the wall -> Unreal yaw (plan +X east = yaw 90, plan +Y north = yaw 0).
			const double Yaw = D.bAlongX ? 90.0 : 0.0;
			FActorSpawnParameters SP;
			SP.Owner = this;
			AGenesisDoor* Door = GetWorld()->SpawnActor<AGenesisDoor>(GetActorTransform().TransformPosition(ToUE(Hinge)),
				FRotator(0.0, GetActorRotation().Yaw + Yaw, 0.0), SP);
			if (Door)
			{
				Door->Leaf->SetStaticMesh(FallbackCube);
				Door->Leaf->SetRelativeLocation(FVector(D.WidthM * 50.0, 0.0, D.HeightM * 50.0));
				Door->Leaf->SetRelativeScale3D(FVector(D.WidthM - 0.02, 0.04, D.HeightM - 0.01));
				SpawnedActors.Add(Door);
			}
		}
		for (const genesis::FurnitureItem& It : F.Furniture)
		{
			UInstancedStaticMeshComponent*& Layer = FurnitureLayers.FindOrAdd(uint8(It.Kind));
			if (!Layer)
			{
				const TObjectPtr<UStaticMesh>* Mesh = FurnitureMeshes.Find(uint8(It.Kind));
				Layer = Boxes(*FString::Printf(TEXT("Furniture_%s"), UTF8_TO_TCHAR(genesis::FurnitureKindName(It.Kind))), Mesh ? Mesh->Get() : nullptr,
					nullptr, It.bBlocking);
			}
			const genesis::Vec2 C = It.Footprint.Center();
			const bool bTurned = FMath::Abs(FMath::Fmod(It.FacingDeg, 180.0)) > 45.0 && FMath::Abs(FMath::Fmod(It.FacingDeg, 180.0)) < 135.0;
			// Meshes face their local +X (Unreal convention); scale X = depth along the facing, Y = width.
			const double SizeAlong = bTurned ? It.Footprint.Height() : It.Footprint.Width();
			const double SizeAcross = bTurned ? It.Footprint.Width() : It.Footprint.Height();
			const FRotator Rot(0.0, 90.0 - It.FacingDeg, 0.0);
			Layer->AddInstance(FTransform(Rot, ToUE({C.X, C.Y, F.FloorZ + It.HeightM * 0.5}), FVector(SizeAlong, SizeAcross, It.HeightM)), false);
		}
		for (const genesis::LightPoint& Lp : F.Lights)
		{
			if (Lights >= MaxInteriorLights) break; // the rest is carried by emissive ceiling panels / Lumen
			UPointLightComponent* Light = NewObject<UPointLightComponent>(this);
			Light->SetupAttachment(RootComponent);
			Light->SetRelativeLocation(ToUE(Lp.Position));
			Light->SetIntensityUnits(ELightUnits::Lumens);
			Light->SetIntensity(float(Lp.Lumens));
			Light->SetAttenuationRadius(800.f);
			Light->SetCastShadows(false);
			Light->RegisterComponent();
			InteriorLights.Add(Light);
			++Lights;
		}
	}

	// Lift: a car platform that travels between the stops of the shaft, with a call button per floor.
	if (P.LiftStopsZ.size() >= 2 && GetWorld() && GetWorld()->IsGameWorld())
	{
		const genesis::Vec2 C = P.LiftShaft.Center();
		FActorSpawnParameters SP;
		SP.Owner = this;
		AGenesisElevator* Lift = GetWorld()->SpawnActor<AGenesisElevator>(GetActorTransform().TransformPosition(ToUE({C.X, C.Y, 0.0})), GetActorRotation(), SP);
		if (Lift)
		{
			Lift->FloorHeights.Reset();
			for (double Z : P.LiftStopsZ) Lift->FloorHeights.Add(float(Z * 100.0));
			Lift->Car->SetStaticMesh(FallbackCube);
			Lift->Car->SetRelativeScale3D(FVector(P.LiftShaft.Height() - 0.1, P.LiftShaft.Width() - 0.1, 0.08));
			Lift->Car->SetRelativeLocation(FVector(0.0, 0.0, P.LiftStopsZ.front() * 100.0 - 4.0));
			SpawnedActors.Add(Lift);
			for (size_t I = 0; I < P.Floors.size() && I < P.LiftStopsZ.size(); ++I)
			{
				const genesis::Vec2 D = P.Floors[I].LiftDoor;
				AGenesisElevatorButton* Btn = GetWorld()->SpawnActor<AGenesisElevatorButton>(
					GetActorTransform().TransformPosition(ToUE({D.X, D.Y, P.LiftStopsZ[I] + 1.1})), GetActorRotation(), SP);
				if (Btn)
				{
					Btn->Elevator = Lift;
					Btn->Floor = int32(I);
					SpawnedActors.Add(Btn);
				}
			}
		}
	}
}

void AGenesisBuildingActor::SetDetail(bool bNear)
{
	bDetail = bNear;
	// The detailed mesh keeps its collision even when hidden, so nothing becomes walk-through.
	DetailMesh->SetVisibility(bNear, false);
	FarMesh->SetVisibility(!bNear, false);
	for (UInstancedStaticMeshComponent* L : InteriorLayers) L->SetVisibility(bNear);
	for (USceneComponent* L : InteriorLights) L->SetVisibility(bNear);
	for (AActor* A : SpawnedActors)
		if (IsValid(A)) A->SetActorHiddenInGame(!bNear);
}

void AGenesisBuildingActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC) return;
	FVector Eye;
	FRotator Unused;
	PC->GetPlayerViewPoint(Eye, Unused);
	const bool bNear = FVector::Dist(Eye, GetActorLocation()) < DetailDistance;
	if (bNear != bDetail) SetDetail(bNear);
}
