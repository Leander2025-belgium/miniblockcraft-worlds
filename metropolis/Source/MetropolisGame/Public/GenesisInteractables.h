// Interactive building parts for the modular interior system: doors, lifts with call
// buttons, and pickups. They take their meshes from the level (any static mesh), so
// interior kits can be swapped without code changes.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GenesisInteractable.h"
#include "GenesisInteractables.generated.h"

class UStaticMeshComponent;
class USceneComponent;

/** Hinged door that opens away from the user and closes again on the next use. */
UCLASS()
class METROPOLISGAME_API AGenesisDoor : public AActor, public IGenesisInteractable
{
	GENERATED_BODY()

public:
	AGenesisDoor();
	virtual void Tick(float DeltaSeconds) override;
	virtual void Interact_Implementation(AGenesisCharacter* User) override;
	virtual FText GetInteractionText_Implementation() const override;

	UPROPERTY(VisibleAnywhere, Category = "Door") TObjectPtr<USceneComponent> Hinge;
	UPROPERTY(VisibleAnywhere, Category = "Door") TObjectPtr<UStaticMeshComponent> Leaf;
	UPROPERTY(EditAnywhere, Category = "Door") float OpenAngle = 95.f;
	UPROPERTY(EditAnywhere, Category = "Door") float OpenSpeedDegPerSec = 160.f;
	/** Locked doors need this item in the inventory (e.g. "key.marina_loft_12"); None = unlocked. */
	UPROPERTY(EditAnywhere, Category = "Door") FName RequiredKey = NAME_None;
	/** Automatic sliding behaviour for shops/stations: opens when someone is near, no key. */
	UPROPERTY(EditAnywhere, Category = "Door") bool bAutomatic = false;

private:
	float CurrentAngle = 0.f;
	float TargetAngle = 0.f;
};

/** Lift car moving between floor heights; characters standing in it ride along (moving base). */
UCLASS()
class METROPOLISGAME_API AGenesisElevator : public AActor, public IGenesisInteractable
{
	GENERATED_BODY()

public:
	AGenesisElevator();
	virtual void Tick(float DeltaSeconds) override;
	virtual void Interact_Implementation(AGenesisCharacter* User) override;
	virtual FText GetInteractionText_Implementation() const override;

	UFUNCTION(BlueprintCallable, Category = "Elevator") void CallToFloor(int32 Floor);
	UFUNCTION(BlueprintPure, Category = "Elevator") int32 GetCurrentFloor() const { return CurrentFloor; }

	UPROPERTY(VisibleAnywhere, Category = "Elevator") TObjectPtr<USceneComponent> ShaftRoot;
	UPROPERTY(VisibleAnywhere, Category = "Elevator") TObjectPtr<UStaticMeshComponent> Car;
	/** Floor heights in cm relative to the actor (0 = ground floor; negative = basements such as -1 metro). */
	UPROPERTY(EditAnywhere, Category = "Elevator") TArray<float> FloorHeights = {0.f, 450.f, 900.f};
	UPROPERTY(EditAnywhere, Category = "Elevator") TArray<FText> FloorNames;
	UPROPERTY(EditAnywhere, Category = "Elevator") float SpeedCmPerSec = 250.f;
	UPROPERTY(EditAnywhere, Category = "Elevator") float DoorWaitSeconds = 2.5f;

private:
	TArray<int32> Queue;
	int32 CurrentFloor = 0;
	float Wait = 0.f;
};

/** Button next to a lift door that calls the car to its floor. */
UCLASS()
class METROPOLISGAME_API AGenesisElevatorButton : public AActor, public IGenesisInteractable
{
	GENERATED_BODY()

public:
	AGenesisElevatorButton();
	virtual void Interact_Implementation(AGenesisCharacter* User) override;
	virtual FText GetInteractionText_Implementation() const override;

	UPROPERTY(VisibleAnywhere, Category = "Elevator") TObjectPtr<UStaticMeshComponent> Panel;
	UPROPERTY(EditAnywhere, Category = "Elevator") TObjectPtr<AGenesisElevator> Elevator;
	UPROPERTY(EditAnywhere, Category = "Elevator") int32 Floor = 0;
};

/** Item lying in the world; adds itself to the inventory. */
UCLASS()
class METROPOLISGAME_API AGenesisPickup : public AActor, public IGenesisInteractable
{
	GENERATED_BODY()

public:
	AGenesisPickup();
	virtual void Interact_Implementation(AGenesisCharacter* User) override;
	virtual FText GetInteractionText_Implementation() const override;

	UPROPERTY(VisibleAnywhere, Category = "Pickup") TObjectPtr<UStaticMeshComponent> Mesh;
	UPROPERTY(EditAnywhere, Category = "Pickup") FName ItemId = TEXT("item.coffee");
	UPROPERTY(EditAnywhere, Category = "Pickup") FText ItemName = FText::FromString(TEXT("Koffie"));
	UPROPERTY(EditAnywhere, Category = "Pickup") int32 Count = 1;
};
