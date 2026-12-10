#include "GenesisInteractables.h"

#include "GenesisCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "EngineUtils.h"

// ---------------------------------------------------------------- Door
AGenesisDoor::AGenesisDoor()
{
	PrimaryActorTick.bCanEverTick = true;
	Hinge = CreateDefaultSubobject<USceneComponent>(TEXT("Hinge"));
	RootComponent = Hinge;
	Leaf = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Leaf"));
	Leaf->SetupAttachment(Hinge);
	Leaf->SetMobility(EComponentMobility::Movable);
}

void AGenesisDoor::Interact_Implementation(AGenesisCharacter* User)
{
	if (!User) return;
	if (!RequiredKey.IsNone() && User->GetItemCount(RequiredKey) == 0) return;
	if (!FMath::IsNearlyZero(TargetAngle))
	{
		TargetAngle = 0.f;
		return;
	}
	// Open away from the user.
	const FVector ToUser = (User->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
	const float Side = FVector::DotProduct(ToUser, GetActorForwardVector()) > 0.f ? -1.f : 1.f;
	TargetAngle = Side * OpenAngle;
}

FText AGenesisDoor::GetInteractionText_Implementation() const
{
	if (!RequiredKey.IsNone()) return FText::FromString(TEXT("[E] Deur (sleutel nodig)"));
	return FText::FromString(FMath::IsNearlyZero(TargetAngle) ? TEXT("[E] Deur openen") : TEXT("[E] Deur sluiten"));
}

void AGenesisDoor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bAutomatic)
	{
		bool bNear = false;
		for (TActorIterator<APawn> It(GetWorld()); It && !bNear; ++It)
		{
			bNear = FVector::DistSquared(It->GetActorLocation(), GetActorLocation()) < FMath::Square(250.f);
		}
		TargetAngle = bNear ? OpenAngle : 0.f;
	}
	if (!FMath::IsNearlyEqual(CurrentAngle, TargetAngle))
	{
		CurrentAngle = FMath::FixedTurn(CurrentAngle, TargetAngle, OpenSpeedDegPerSec * DeltaSeconds);
		Leaf->SetRelativeRotation(FRotator(0.f, CurrentAngle, 0.f));
	}
}

// ---------------------------------------------------------------- Elevator
AGenesisElevator::AGenesisElevator()
{
	PrimaryActorTick.bCanEverTick = true;
	ShaftRoot = CreateDefaultSubobject<USceneComponent>(TEXT("ShaftRoot"));
	RootComponent = ShaftRoot;
	Car = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Car"));
	Car->SetupAttachment(ShaftRoot);
	Car->SetMobility(EComponentMobility::Movable);
}

void AGenesisElevator::CallToFloor(int32 Floor)
{
	if (!FloorHeights.IsValidIndex(Floor) || Queue.Contains(Floor)) return;
	if (Queue.Num() == 0 && Floor == CurrentFloor && FMath::IsNearlyEqual(float(Car->GetRelativeLocation().Z), FloorHeights[Floor], 1.f)) return;
	Queue.Add(Floor);
}

void AGenesisElevator::Interact_Implementation(AGenesisCharacter* User)
{
	// Inside the car the panel cycles to the next floor (a floor-select UI comes with the interior kit).
	if (FloorHeights.Num() > 1) CallToFloor((CurrentFloor + 1) % FloorHeights.Num());
}

FText AGenesisElevator::GetInteractionText_Implementation() const
{
	if (FloorHeights.Num() < 2) return FText::GetEmpty();
	const int32 Next = (CurrentFloor + 1) % FloorHeights.Num();
	const FText Name = FloorNames.IsValidIndex(Next) ? FloorNames[Next] : FText::AsNumber(Next);
	return FText::Format(FText::FromString(TEXT("[E] Lift naar {0}")), Name);
}

void AGenesisElevator::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Queue.Num() == 0) return;
	if (Wait > 0.f)
	{
		Wait -= DeltaSeconds;
		return;
	}
	const int32 Target = Queue[0];
	FVector Loc = Car->GetRelativeLocation();
	const float Goal = FloorHeights[Target];
	const float Step = SpeedCmPerSec * DeltaSeconds;
	if (FMath::Abs(Goal - float(Loc.Z)) <= Step)
	{
		Loc.Z = Goal;
		CurrentFloor = Target;
		Queue.RemoveAt(0);
		Wait = DoorWaitSeconds;
	}
	else
	{
		Loc.Z += FMath::Sign(Goal - float(Loc.Z)) * Step;
	}
	// Sweep so the car pushes riders up instead of passing through them; riders stand on it as a moving base.
	Car->SetRelativeLocation(Loc, true);
}

// ---------------------------------------------------------------- Lift button
AGenesisElevatorButton::AGenesisElevatorButton()
{
	Panel = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Panel"));
	RootComponent = Panel;
}

void AGenesisElevatorButton::Interact_Implementation(AGenesisCharacter* User)
{
	if (Elevator) Elevator->CallToFloor(Floor);
}

FText AGenesisElevatorButton::GetInteractionText_Implementation() const
{
	return FText::FromString(TEXT("[E] Lift roepen"));
}

// ---------------------------------------------------------------- Pickup
AGenesisPickup::AGenesisPickup()
{
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
	Mesh->SetSimulatePhysics(false);
}

void AGenesisPickup::Interact_Implementation(AGenesisCharacter* User)
{
	if (!User) return;
	User->AddItem(ItemId, Count);
	Destroy();
}

FText AGenesisPickup::GetInteractionText_Implementation() const
{
	return FText::Format(FText::FromString(TEXT("[E] Oppakken: {0}")), ItemName);
}
