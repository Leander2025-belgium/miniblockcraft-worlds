// STATUS: not compiled (see header).
#include "GenesisStationActor.h"

#include "GenesisBuildingActor.h"
#include "GenesisCharacter.h"
#include "GenesisCitySubsystem.h"
#include "GenesisInteractables.h"
#include "GenesisTypes.h"
#include "GenesisWorldSubsystem.h"
#include "Genesis/StationLayout.h"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
constexpr float EscalatorSpeedCmS = 50.f; // 0.5 m/s along the incline, as in the core model
const TCHAR* ModeNames[4] = {TEXT("Rail"), TEXT("Tram"), TEXT("Bus"), TEXT("Metro")};
// Vehicle body width and height per mode (rail, tram, bus, metro), metres.
const FVector2D BodySize[4] = {{2.9, 4.1}, {2.4, 3.4}, {2.55, 3.1}, {2.8, 3.6}};
} // namespace

AGenesisStationActor::AGenesisStationActor()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	FallbackCube = Cube.Object;
}

FVector AGenesisStationActor::Local(double X, double Y, double Z) const
{
	return FVector(Y * 100.0, X * 100.0, Z * 100.0); // station X east -> Unreal Y, station Y north -> Unreal X
}

UInstancedStaticMeshComponent* AGenesisStationActor::Layer(const FName& Name, UStaticMesh* Mesh, UMaterialInterface* Material, bool bCollision)
{
	UInstancedStaticMeshComponent* L = NewObject<UInstancedStaticMeshComponent>(this, Name);
	L->SetStaticMesh(Mesh ? Mesh : FallbackCube.Get());
	if (Material) L->SetMaterial(0, Material);
	L->SetCollisionEnabled(bCollision ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	L->SetupAttachment(RootComponent);
	L->RegisterComponent();
	AddInstanceComponent(L);
	Layers.Add(L);
	return L;
}

void AGenesisStationActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Rebuild();
}

void AGenesisStationActor::BeginPlay()
{
	Super::BeginPlay();
	if (!Layout.IsValid()) Rebuild();
	BuildCirculation(); // lifts and buttons are actors: only in the game world
}

void AGenesisStationActor::Rebuild()
{
	for (UInstancedStaticMeshComponent* L : Layers)
		if (L) L->DestroyComponent();
	Layers.Reset();
	VehicleLayers.Reset();
	for (UTextRenderComponent* T : BoardTexts)
		if (T) T->DestroyComponent();
	BoardTexts.Reset();
	for (UBoxComponent* B : EscalatorVolumes)
		if (B) B->DestroyComponent();
	EscalatorVolumes.Reset();
	EscalatorDirs.Reset();

	const TSharedPtr<const genesis::DistrictPlan> Plan = AGenesisBuildingActor::GetPlan(WorldSeed);
	Layout = MakeShared<genesis::StationLayout>(genesis::StationLayout::Build(genesis::MakeMunkbayCentraal(), Plan->StationFootprint));
	const std::string Error = Layout->Validate(genesis::MakeMunkbayCentraal());
	BuildSolids();
	BuildBoards();
	for (int32 M = 0; M < 4; ++M)
	{
		UStaticMesh* Mesh = VehicleMeshes.IsValidIndex(M) ? VehicleMeshes[M].Get() : nullptr;
		VehicleLayers.Add(Layer(*FString::Printf(TEXT("Vehicles_%s"), ModeNames[M]), Mesh, nullptr, true));
	}
	BuildReport = Error.empty() ? FString::Printf(TEXT("Munkbay Centraal: %d sporen, %d verbindingen, %d borden"), int32(Layout->Tracks().size()),
		int32(Layout->Links().size()), int32(Layout->Boards().size()))
	                            : TEXT("Ongeldige indeling: ") + GenesisConv::ToF(Error);
}

void AGenesisStationActor::BuildSolids()
{
	TArray<UInstancedStaticMeshComponent*> PerKind;
	for (int32 K = 0; K < 7; ++K)
	{
		UMaterialInterface* Mat = SolidMaterials.IsValidIndex(K) ? SolidMaterials[K].Get() : nullptr;
		PerKind.Add(Layer(*FString::Printf(TEXT("Solids_%d"), K), nullptr, Mat, true));
	}
	for (const genesis::StationSolid& S : Layout->Solids())
	{
		const genesis::Box3& B = S.Box;
		const FVector Centre = Local((B.Min.X + B.Max.X) * 0.5, (B.Min.Y + B.Max.Y) * 0.5, (B.Min.Z + B.Max.Z) * 0.5);
		const FVector Scale(B.Max.Y - B.Min.Y, B.Max.X - B.Min.X, B.Max.Z - B.Min.Z);
		PerKind[FMath::Clamp(int32(S.Kind), 0, 6)]->AddInstance(FTransform(FRotator::ZeroRotator, Centre, Scale), false);
	}
	// Two rails per track (standard gauge 1435 mm; buses get none).
	UInstancedStaticMeshComponent* Rails = Layer(TEXT("Rails"), nullptr, RailMaterial, false);
	for (const genesis::StationTrack& T : Layout->Tracks())
	{
		if (T.Mode == genesis::TransitMode::Bus) continue;
		for (double Side : {-0.7175, 0.7175})
		{
			const FVector C = Local((T.MinX + T.MaxX) * 0.5, T.Y + Side, T.RailZ + 0.08);
			Rails->AddInstance(FTransform(FRotator::ZeroRotator, C, FVector(0.07, T.MaxX - T.MinX, 0.16)), false);
		}
	}

	// Escalators: an inclined walkway the character stands on, plus a volume that carries riders.
	UInstancedStaticMeshComponent* Steps = Layer(TEXT("Escalators"), nullptr, EscalatorMaterial, true);
	UInstancedStaticMeshComponent* Treads = Layer(TEXT("StairTreads"), nullptr, SolidMaterials.IsValidIndex(1) ? SolidMaterials[1].Get() : nullptr, true);
	for (const genesis::VerticalLink& V : Layout->Links())
	{
		const bool bEscalator = V.Kind == genesis::VerticalKind::EscalatorUp || V.Kind == genesis::VerticalKind::EscalatorDown;
		if (bEscalator)
		{
			const double Dir = V.Top.X > V.Bottom.X ? 1.0 : -1.0;
			const double X0 = Dir > 0 ? V.Opening.MinX : V.Opening.MaxX, X1 = Dir > 0 ? V.Opening.MaxX : V.Opening.MinX;
			const double Y = V.Opening.Center().Y;
			const FVector A = Local(X0, Y, V.Bottom.Z), B = Local(X1, Y, V.Top.Z);
			const FVector Mid = (A + B) * 0.5;
			const FVector Along = (B - A);
			const FRotator Rot = Along.Rotation();
			Steps->AddInstance(FTransform(Rot, Mid - FVector(0, 0, 5.0), FVector(Along.Size() / 100.0, V.WidthM - 0.1, 0.1)), false);
			// Landing plates at both ends (2.5 m, flush with the floors).
			Steps->AddInstance(FTransform(FRotator::ZeroRotator, Local(X0 - Dir * 1.25, Y, V.Bottom.Z - 0.05), FVector(V.WidthM - 0.1, 2.5, 0.1)), false);
			Steps->AddInstance(FTransform(FRotator::ZeroRotator, Local(X1 + Dir * 1.25, Y, V.Top.Z - 0.05), FVector(V.WidthM - 0.1, 2.5, 0.1)), false);
			UBoxComponent* Volume = NewObject<UBoxComponent>(this);
			Volume->SetupAttachment(RootComponent);
			Volume->SetRelativeLocationAndRotation(Mid + FVector(0, 0, 100.0), Rot);
			Volume->SetBoxExtent(FVector(Along.Size() * 0.5, (V.WidthM - 0.2) * 50.0, 120.0));
			Volume->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
			Volume->RegisterComponent();
			EscalatorVolumes.Add(Volume);
			const FVector Travel = (V.Kind == genesis::VerticalKind::EscalatorUp ? Along : -Along).GetSafeNormal();
			EscalatorDirs.Add({Travel, EscalatorSpeedCmS});
		}
		else if (V.Kind == genesis::VerticalKind::Stair)
		{
			// Rebuild the treads exactly as StationLayout sized them: flights of up to 16 risers, 1.5 m landings.
			const double Dir = V.Top.X > V.Bottom.X ? 1.0 : -1.0;
			const double Y = V.Opening.Center().Y;
			double X = V.Bottom.X + Dir * 1.5, Z = V.Bottom.Z;
			int32 Left = V.Steps;
			while (Left > 0)
			{
				const int32 Flight = FMath::Min(16, Left);
				for (int32 I = 0; I < Flight - 1; ++I)
				{
					Z += V.RiserM;
					const double X0 = X, X1 = X + Dir * V.TreadM;
					Treads->AddInstance(FTransform(FRotator::ZeroRotator, Local((X0 + X1) * 0.5, Y, (V.Bottom.Z + Z) * 0.5 - 0.0),
						FVector(V.WidthM, V.TreadM, FMath::Max(0.05, Z - V.Bottom.Z + 0.0))), false);
					X = X1;
				}
				Z += V.RiserM; // last riser of the flight reaches the landing (or the upper floor)
				Left -= Flight;
				if (Left > 0)
				{
					Treads->AddInstance(FTransform(FRotator::ZeroRotator, Local(X + Dir * 0.75, Y, (V.Bottom.Z + Z) * 0.5), FVector(V.WidthM, 1.5, Z - V.Bottom.Z)), false);
					X += Dir * 1.5;
				}
			}
		}
	}
}

void AGenesisStationActor::BuildCirculation()
{
	if (!GetWorld() || !GetWorld()->IsGameWorld()) return;
	for (AActor* A : SpawnedActors)
		if (IsValid(A)) A->Destroy();
	SpawnedActors.Reset();
	FActorSpawnParameters SP;
	SP.Owner = this;
	for (const genesis::VerticalLink& V : Layout->Links())
	{
		if (V.Kind != genesis::VerticalKind::Lift) continue;
		const genesis::Vec2 C = V.Opening.Center();
		AGenesisElevator* Lift = GetWorld()->SpawnActor<AGenesisElevator>(GetActorTransform().TransformPosition(Local(C.X, C.Y, 0.0)), GetActorRotation(), SP);
		if (!Lift) continue;
		Lift->FloorHeights = {float(V.Bottom.Z * 100.0), float(V.Top.Z * 100.0)};
		Lift->FloorNames = {FText::FromString(V.LowerLevel < 0 ? TEXT("-1 Metro") : TEXT("0 Hal")),
			FText::FromString(V.UpperLevel > 0 ? TEXT("+1 Sporen") : TEXT("0 Hal"))};
		Lift->Car->SetStaticMesh(FallbackCube);
		Lift->Car->SetRelativeScale3D(FVector(V.Opening.Height() - 0.1, V.Opening.Width() - 0.1, 0.08));
		Lift->Car->SetRelativeLocation(FVector(0.0, 0.0, V.Bottom.Z * 100.0 - 4.0));
		SpawnedActors.Add(Lift);
		const genesis::Vec3 Doors[2] = {V.Bottom, V.Top};
		for (int32 F = 0; F < 2; ++F)
		{
			AGenesisElevatorButton* Btn = GetWorld()->SpawnActor<AGenesisElevatorButton>(
				GetActorTransform().TransformPosition(Local(Doors[F].X, Doors[F].Y + 1.6, Doors[F].Z + 1.1)), GetActorRotation(), SP);
			if (!Btn) continue;
			Btn->Elevator = Lift;
			Btn->Floor = F;
			SpawnedActors.Add(Btn);
		}
	}
}

void AGenesisStationActor::BuildBoards()
{
	for (const genesis::DepartureBoard& B : Layout->Boards())
	{
		UTextRenderComponent* T = NewObject<UTextRenderComponent>(this);
		T->SetupAttachment(RootComponent);
		T->SetRelativeLocation(Local(B.Pos.X, B.Pos.Y, B.Pos.Z));
		// The text faces along the board's plan facing (Unreal yaw = 90 - plan angle).
		T->SetRelativeRotation(FRotator(0.0, 90.0 - B.FacingDeg, 0.0));
		T->SetHorizontalAlignment(EHTA_Center);
		T->SetVerticalAlignment(EVRTA_TextTop);
		T->SetWorldSize(B.Rows > 5 ? 22.f : 30.f);
		T->SetTextRenderColor(FColor(255, 214, 90));
		T->SetText(FText::FromString(GenesisConv::ToF(B.Title)));
		T->RegisterComponent();
		BoardTexts.Add(T);
	}
}

void AGenesisStationActor::UpdateBoards()
{
	UGenesisCitySubsystem* City = GetWorld()->GetSubsystem<UGenesisCitySubsystem>();
	UGenesisWorldSubsystem* WorldSys = GetWorld()->GetSubsystem<UGenesisWorldSubsystem>();
	genesis::CityRuntime* R = City ? City->GetRuntime() : nullptr;
	if (!R || !WorldSys) return;
	const double Now = WorldSys->GetClock().GetLocalSeconds();
	for (int32 I = 0; I < BoardTexts.Num() && I < int32(Layout->Boards().size()); ++I)
	{
		const genesis::DepartureBoard& B = Layout->Boards()[size_t(I)];
		FString Text = GenesisConv::ToF(B.Title) + TEXT("\n");
		for (const std::string& Row : genesis::StationLayout::BoardRows(R->Transit(), "MBC", B, std::fmod(Now, 86400.0)))
			Text += GenesisConv::ToF(Row) + TEXT("\n");
		BoardTexts[I]->SetText(FText::FromString(Text));
	}
}

void AGenesisStationActor::UpdateVehicles()
{
	UGenesisCitySubsystem* City = GetWorld()->GetSubsystem<UGenesisCitySubsystem>();
	UGenesisWorldSubsystem* WorldSys = GetWorld()->GetSubsystem<UGenesisWorldSubsystem>();
	genesis::CityRuntime* R = City ? City->GetRuntime() : nullptr;
	if (!R || !WorldSys) return;
	TArray<TArray<FTransform>> PerMode;
	PerMode.SetNum(4);
	ACharacter* Player = Cast<ACharacter>(GetWorld()->GetFirstPlayerController() ? GetWorld()->GetFirstPlayerController()->GetPawn() : nullptr);
	double BestD = BoardingRadius;
	NearestOpenTrip = -1;
	for (const genesis::PlatformVehicle& V : genesis::VehiclesAtStation(R->Transit(), *Layout, "MBC", WorldSys->GetClock().GetLocalSeconds()))
	{
		const genesis::StationTrack* T = Layout->FindTrack(V.Mode, V.Number);
		if (!T) continue;
		const int32 M = int32(V.Mode);
		const double CentreX = V.FrontX - T->Heading * T->VehicleLengthM * 0.5;
		const double Floor = T->RailZ + (V.Mode == genesis::TransitMode::Bus ? 0.0 : 0.2);
		const FVector C = Local(CentreX, T->Y, Floor + BodySize[M].Y * 0.5);
		PerMode[M].Add(FTransform(FRotator::ZeroRotator, C, FVector(BodySize[M].X, T->VehicleLengthM, BodySize[M].Y)));
		if (V.bDoorsOpen && Player)
		{
			const double D = FVector::Dist(GetActorTransform().TransformPosition(C), Player->GetActorLocation()) - T->VehicleLengthM * 50.0;
			if (D < BestD)
			{
				BestD = D;
				NearestOpenTrip = V.TripIndex;
				InteractionText = FText::FromString(FString::Printf(TEXT("Instappen: %s naar %s (%s)"), *GenesisConv::ToF(V.LineId),
					*GenesisConv::ToF(V.Destination), *GenesisConv::ToF(T->Label)));
			}
		}
	}
	for (int32 M = 0; M < 4; ++M)
	{
		VehicleLayers[M]->ClearInstances();
		if (PerMode[M].Num() > 0) VehicleLayers[M]->AddInstances(PerMode[M], false, false);
	}
}

void AGenesisStationActor::MoveEscalatorRiders(float DeltaSeconds)
{
	for (int32 I = 0; I < EscalatorVolumes.Num(); ++I)
	{
		TArray<AActor*> Riders;
		EscalatorVolumes[I]->GetOverlappingActors(Riders, ACharacter::StaticClass());
		const FVector Step = GetActorTransform().TransformVector(EscalatorDirs[I].Dir) * EscalatorDirs[I].SpeedCmS * DeltaSeconds;
		for (AActor* A : Riders) A->AddActorWorldOffset(Step, true);
	}
}

void AGenesisStationActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	MoveEscalatorRiders(DeltaSeconds);
	UpdateVehicles(); // vehicles move while braking in and pulling out: every frame
	BoardTimer -= DeltaSeconds;
	if (BoardTimer <= 0.f)
	{
		BoardTimer = 5.f;
		UpdateBoards();
	}
}

FText AGenesisStationActor::GetInteractionText_Implementation() const
{
	return NearestOpenTrip >= 0 ? InteractionText : FText::GetEmpty();
}

void AGenesisStationActor::Interact_Implementation(AGenesisCharacter* User)
{
	UGenesisCitySubsystem* City = GetWorld()->GetSubsystem<UGenesisCitySubsystem>();
	UGenesisWorldSubsystem* WorldSys = GetWorld()->GetSubsystem<UGenesisWorldSubsystem>();
	genesis::CityRuntime* R = City ? City->GetRuntime() : nullptr;
	if (!User || !R || !WorldSys || NearestOpenTrip < 0) return;
	// Only Munkbay Centraal exists in 3D: ride to the last stop of this trip and come back with the
	// first return trip. The clock jumps to the return arrival; you step out on that platform.
	const std::vector<int32_t> Ahead = genesis::StopsAhead(R->Transit(), NearestOpenTrip, "MBC");
	if (Ahead.empty()) return;
	const genesis::RoundTrip Trip = genesis::PlanRoundTrip(R->Transit(), "MBC", NearestOpenTrip, Ahead.back());
	if (!Trip.bFound) return;
	genesis::WorldClock& Clock = WorldSys->GetClockMutable();
	const double Now = Clock.GetLocalSeconds();
	const double DayStart = Now - std::fmod(Now, 86400.0);
	double Back = DayStart + Trip.BackAtStationS;
	if (Back < Now) Back += 86400.0;
	Clock.SetLocalSeconds(Back);
	const int32_t Node = Layout->BoardingNode(Trip.Mode, Trip.BackPlatform);
	if (Node >= 0)
	{
		const genesis::Vec3& P = Layout->WalkNodes()[size_t(Node)];
		User->TeleportTo(GetActorTransform().TransformPosition(Local(P.X, P.Y, P.Z + 1.0)), User->GetActorRotation());
	}
}
