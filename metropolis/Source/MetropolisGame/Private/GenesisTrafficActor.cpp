// STATUS: not compiled (see header).
#include "GenesisTrafficActor.h"

#include "GenesisCitySubsystem.h"
#include "GenesisVehiclePawn.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
// Body size (width, height in metres) per genesis::VehicleKind: car, taxi, van, bus, scooter.
const FVector2D KindSize[5] = {{1.82, 1.48}, {1.82, 1.52}, {2.02, 2.25}, {2.55, 3.15}, {0.72, 1.25}};
constexpr int32 NumKinds = 5;
} // namespace

AGenesisTrafficActor::AGenesisTrafficActor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics; // after the player moved, before rendering
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	FallbackCube = Cube.Object;
	FallbackCylinder = Cylinder.Object;
}

UInstancedStaticMeshComponent* AGenesisTrafficActor::MakeLayer(const TCHAR* Name, UStaticMesh* Mesh, int32 CustomFloats)
{
	UInstancedStaticMeshComponent* L = NewObject<UInstancedStaticMeshComponent>(this, Name);
	L->SetStaticMesh(Mesh);
	L->SetMobility(EComponentMobility::Movable);
	L->SetCollisionEnabled(ECollisionEnabled::NoCollision); // collision comes from the proxies
	L->NumCustomDataFloats = CustomFloats;
	L->SetCastShadow(true);
	L->SetupAttachment(RootComponent);
	L->RegisterComponent();
	AddInstanceComponent(L);
	return L;
}

void AGenesisTrafficActor::BeginPlay()
{
	Super::BeginPlay();
	City = GetWorld()->GetSubsystem<UGenesisCitySubsystem>();
	for (int32 K = 0; K < NumKinds; ++K)
	{
		UStaticMesh* Mesh = VehicleMeshes.IsValidIndex(K) && VehicleMeshes[K] ? VehicleMeshes[K].Get() : FallbackCube.Get();
		UInstancedStaticMeshComponent* L = MakeLayer(*FString::Printf(TEXT("Vehicles_%d"), K), Mesh, 3);
		if (VehicleMaterial) L->SetMaterial(0, VehicleMaterial);
		VehicleLayers.Add(L);
	}
	PedestrianLayer = MakeLayer(TEXT("Pedestrians"), PedestrianMesh ? PedestrianMesh.Get() : FallbackCylinder.Get(), 0);
	PoliceLayer = MakeLayer(TEXT("Police"), PoliceMesh ? PoliceMesh.Get() : FallbackCube.Get(), 0);

	for (int32 I = 0; I < VehicleProxies; ++I)
	{
		UBoxComponent* B = NewObject<UBoxComponent>(this, *FString::Printf(TEXT("CarProxy_%d"), I));
		B->SetCollisionProfileName(TEXT("Vehicle"));
		B->SetSimulatePhysics(false); // kinematic: moved by the simulation, pushes the player's physics body
		B->SetNotifyRigidBodyCollision(true);
		B->OnComponentHit.AddDynamic(this, &AGenesisTrafficActor::OnProxyHit);
		B->SetupAttachment(RootComponent);
		B->RegisterComponent();
		B->SetWorldLocation(FVector(0, 0, -100000)); // parked below the world until used
		CarProxyPool.Add(B);
	}
	for (int32 I = 0; I < PedestrianProxies; ++I)
	{
		UCapsuleComponent* C = NewObject<UCapsuleComponent>(this, *FString::Printf(TEXT("PedProxy_%d"), I));
		C->InitCapsuleSize(28.f, 88.f);
		C->SetCollisionProfileName(TEXT("Pawn"));
		C->SetNotifyRigidBodyCollision(true);
		C->OnComponentHit.AddDynamic(this, &AGenesisTrafficActor::OnProxyHit);
		C->SetupAttachment(RootComponent);
		C->RegisterComponent();
		C->SetWorldLocation(FVector(0, 0, -100000));
		PedProxyPool.Add(C);
	}
}

void AGenesisTrafficActor::SyncLayer(UInstancedStaticMeshComponent* Layer, const TArray<FTransform>& Transforms)
{
	if (Layer->GetInstanceCount() != Transforms.Num())
	{
		Layer->ClearInstances();
		Layer->AddInstances(Transforms, false, true);
		return;
	}
	Layer->BatchUpdateInstancesTransforms(0, Transforms, true, true, true);
}

void AGenesisTrafficActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UGenesisCitySubsystem* C = City.Get();
	genesis::CityRuntime* R = C ? C->GetRuntime() : nullptr;
	if (!R) return;
	FVector Viewer = GetActorLocation();
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		FRotator Unused;
		PC->GetPlayerViewPoint(Viewer, Unused);
	}
	const double R2 = double(RenderRadius) * RenderRadius;
	const FTransform Hidden(FQuat::Identity, FVector(0, 0, -100000), FVector::ZeroVector);

	// Vehicles, grouped per kind (stable slots).
	const genesis::CitySim& Sim = R->Traffic();
	const std::vector<genesis::SimVehicle>& Cars = Sim.GetVehicles();
	TArray<TArray<FTransform>> PerKind;
	TArray<TArray<FVector>> PerKindData;
	PerKind.SetNum(NumKinds);
	PerKindData.SetNum(NumKinds);
	for (size_t I = 0; I < Cars.size(); ++I)
	{
		const genesis::SimVehicle& V = Cars[I];
		const int32 K = FMath::Clamp(int32(V.Kind), 0, NumKinds - 1);
		const genesis::Pose2 P = Sim.VehiclePose(I);
		// Pose is the front bumper; the mesh pivot is the centre of the body.
		const double Rad = FMath::DegreesToRadians(P.HeadingDeg);
		const genesis::Vec2 Centre{P.P.X - FMath::Cos(Rad) * V.LengthM * 0.5, P.P.Y - FMath::Sin(Rad) * V.LengthM * 0.5};
		const FVector W = C->PlanToWorld(Centre, KindSize[K].Y * 0.5);
		if (FVector::DistSquared(W, Viewer) > R2)
		{
			PerKind[K].Add(Hidden);
		}
		else
		{
			const FRotator Rot(0.0, UGenesisCitySubsystem::PlanHeadingToYaw(P.HeadingDeg), 0.0);
			PerKind[K].Add(FTransform(Rot, W, FVector(V.LengthM, KindSize[K].X, KindSize[K].Y)));
		}
		PerKindData[K].Add(FVector(V.bBraking ? 1.0 : 0.0, double(V.Indicator), double(V.Id % 97) / 97.0));
	}
	for (int32 K = 0; K < NumKinds; ++K)
	{
		UInstancedStaticMeshComponent* L = VehicleLayers[K];
		SyncLayer(L, PerKind[K]);
		for (int32 I = 0; I < PerKindData[K].Num(); ++I)
		{
			const FVector& D = PerKindData[K][I];
			L->SetCustomDataValue(I, 0, float(D.X), false);
			L->SetCustomDataValue(I, 1, float(D.Y), false);
			L->SetCustomDataValue(I, 2, float(D.Z), I + 1 == PerKindData[K].Num());
		}
	}

	// Pedestrians: 0.5 m wide, 1.75 m tall cylinders until a character mesh is assigned.
	TArray<FTransform> Peds;
	const size_t NumPeds = Sim.GetPedestrians().size();
	Peds.Reserve(int32(NumPeds));
	for (size_t I = 0; I < NumPeds; ++I)
	{
		const genesis::Pose2 P = Sim.PedestrianPose(I);
		const FVector W = C->PlanToWorld(P.P, 0.875 + 0.15); // standing on the 15 cm kerb
		if (FVector::DistSquared(W, Viewer) > R2) Peds.Add(Hidden);
		else Peds.Add(FTransform(FRotator(0.0, UGenesisCitySubsystem::PlanHeadingToYaw(P.HeadingDeg), 0.0), W, FVector(0.5, 0.5, 1.75)));
	}
	SyncLayer(PedestrianLayer, Peds);

	// Police cars.
	TArray<FTransform> Cops;
	for (const genesis::PoliceUnit& U : R->Police().Units())
	{
		const genesis::Vec2 Dir = U.Edge >= 0 ? R->Roads().Edges()[size_t(U.Edge)].Dir : genesis::Vec2{1.0, 0.0};
		const double Heading = FMath::RadiansToDegrees(FMath::Atan2(Dir.Y, Dir.X));
		Cops.Add(FTransform(FRotator(0.0, UGenesisCitySubsystem::PlanHeadingToYaw(Heading), 0.0), C->PlanToWorld(U.Pos, 0.75), FVector(4.9, 1.86, 1.5)));
	}
	SyncLayer(PoliceLayer, Cops);

	PlaceProxies(Viewer);
}

void AGenesisTrafficActor::PlaceProxies(const FVector& Viewer)
{
	UGenesisCitySubsystem* C = City.Get();
	genesis::CityRuntime* R = C->GetRuntime();
	const genesis::CitySim& Sim = R->Traffic();
	// Nearest vehicles get a box.
	struct FNear { double D2; int32 Index; };
	TArray<FNear> Near;
	const std::vector<genesis::SimVehicle>& Cars = Sim.GetVehicles();
	for (size_t I = 0; I < Cars.size(); ++I)
		Near.Add({FVector::DistSquared(C->PlanToWorld(Sim.VehiclePose(I).P), Viewer), int32(I)});
	Near.Sort([](const FNear& A, const FNear& B) { return A.D2 < B.D2; });
	for (int32 P = 0; P < CarProxyPool.Num(); ++P)
	{
		UBoxComponent* Box = CarProxyPool[P];
		if (!Near.IsValidIndex(P))
		{
			Box->SetWorldLocation(FVector(0, 0, -100000));
			continue;
		}
		const genesis::SimVehicle& V = Cars[size_t(Near[P].Index)];
		const int32 K = FMath::Clamp(int32(V.Kind), 0, NumKinds - 1);
		const genesis::Pose2 Pose = Sim.VehiclePose(size_t(Near[P].Index));
		const double Rad = FMath::DegreesToRadians(Pose.HeadingDeg);
		const genesis::Vec2 Centre{Pose.P.X - FMath::Cos(Rad) * V.LengthM * 0.5, Pose.P.Y - FMath::Sin(Rad) * V.LengthM * 0.5};
		Box->SetBoxExtent(FVector(V.LengthM * 50.0, KindSize[K].X * 50.0, KindSize[K].Y * 50.0), false);
		// Sweep so a car that drives into the player registers a hit instead of tunnelling through.
		Box->SetWorldLocationAndRotation(C->PlanToWorld(Centre, KindSize[K].Y * 0.5),
			FRotator(0.0, UGenesisCitySubsystem::PlanHeadingToYaw(Pose.HeadingDeg), 0.0), true);
	}
	// Nearest pedestrians get a capsule.
	Near.Reset();
	const size_t NumPeds = Sim.GetPedestrians().size();
	for (size_t I = 0; I < NumPeds; ++I) Near.Add({FVector::DistSquared(C->PlanToWorld(Sim.PedestrianPose(I).P), Viewer), int32(I)});
	Near.Sort([](const FNear& A, const FNear& B) { return A.D2 < B.D2; });
	for (int32 P = 0; P < PedProxyPool.Num(); ++P)
	{
		UCapsuleComponent* Cap = PedProxyPool[P];
		if (!Near.IsValidIndex(P))
		{
			Cap->SetWorldLocation(FVector(0, 0, -100000));
			continue;
		}
		Cap->SetWorldLocation(C->PlanToWorld(Sim.PedestrianPose(size_t(Near[P].Index)).P, 0.88 + 0.15), true);
	}
}

void AGenesisTrafficActor::OnProxyHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit)
{
	// Only the player's car counts, once per second (one impact produces several hit events).
	AGenesisVehiclePawn* Car = Cast<AGenesisVehiclePawn>(OtherActor);
	if (!Car || !Car->HasDriver() || GetWorld()->GetTimeSeconds() - LastHitTime < 1.f) return;
	LastHitTime = GetWorld()->GetTimeSeconds();
	if (UGenesisCitySubsystem* C = City.Get()) C->ReportVehicleCollision(HitComp && HitComp->IsA<UCapsuleComponent>());
}
