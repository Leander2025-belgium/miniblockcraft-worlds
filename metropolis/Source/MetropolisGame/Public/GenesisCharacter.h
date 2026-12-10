// The player on foot: walk, run (stamina), jump, crouch, swim, mantle/climb ledges, stairs,
// first/third person, interaction (doors, lifts, pickups), inventory, outfit, health.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "GenesisCharacter.generated.h"

class UCameraComponent;
class USpringArmComponent;
class USkeletalMeshComponent;
struct FInputActionValue;

UCLASS()
class METROPOLISGAME_API AGenesisCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AGenesisCharacter();

	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void Landed(const FHitResult& Hit) override;
	virtual float TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

	// Camera
	UFUNCTION(BlueprintCallable, Category = "Genesis|Camera")
	void SetFirstPerson(bool bEnable);
	UFUNCTION(BlueprintPure, Category = "Genesis|Camera")
	bool IsFirstPerson() const { return bFirstPerson; }

	// Vitals
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Genesis|Vitals") float Health = 100.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Genesis|Vitals") float MaxHealth = 100.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Genesis|Vitals") float Stamina = 100.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Genesis|Vitals") float MaxStamina = 100.f;

	// Inventory and outfit
	UFUNCTION(BlueprintCallable, Category = "Genesis|Inventory")
	void AddItem(FName ItemId, int32 Count = 1);
	UFUNCTION(BlueprintCallable, Category = "Genesis|Inventory")
	bool RemoveItem(FName ItemId, int32 Count = 1);
	UFUNCTION(BlueprintPure, Category = "Genesis|Inventory")
	int32 GetItemCount(FName ItemId) const;
	const TMap<FName, int32>& GetInventory() const { return Inventory; }
	void SetInventory(const TMap<FName, int32>& In) { Inventory = In; }

	/** Equips a clothing item ("torso", "legs", "feet") from the outfit catalogue in Project Settings > Genesis. */
	UFUNCTION(BlueprintCallable, Category = "Genesis|Outfit")
	bool EquipOutfit(FName Slot, FName ItemId);
	const TMap<FName, FName>& GetOutfit() const { return Outfit; }

	/** Text for the HUD prompt of the interactable currently aimed at (empty when none). */
	FText GetFocusText() const { return FocusText; }

protected:
	virtual void BeginPlay() override;

	void OnMove(const FInputActionValue& Value);
	void OnLook(const FInputActionValue& Value);
	void OnJumpStarted();
	void OnJumpCompleted();
	void OnSprintStarted() { bWantsSprint = true; }
	void OnSprintCompleted() { bWantsSprint = false; }
	void OnCrouchToggled();
	void OnInteract();
	void OnToggleView() { SetFirstPerson(!bFirstPerson); }
	void OnEnterExit();

	bool TryMantle();
	void UpdateFocus();
	void UpdateStamina(float DeltaSeconds);
	void Respawn();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Genesis|Camera") TObjectPtr<USpringArmComponent> CameraBoom;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Genesis|Camera") TObjectPtr<UCameraComponent> ThirdPersonCamera;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Genesis|Camera") TObjectPtr<UCameraComponent> FirstPersonCamera;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Genesis|Outfit") TObjectPtr<USkeletalMeshComponent> TorsoMesh;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Genesis|Outfit") TObjectPtr<USkeletalMeshComponent> LegsMesh;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Genesis|Outfit") TObjectPtr<USkeletalMeshComponent> FeetMesh;

	UPROPERTY(EditAnywhere, Category = "Genesis|Movement") float WalkSpeed = 180.f;
	UPROPERTY(EditAnywhere, Category = "Genesis|Movement") float RunSpeed = 620.f;
	UPROPERTY(EditAnywhere, Category = "Genesis|Movement") float StaminaDrainPerSecond = 16.f;
	UPROPERTY(EditAnywhere, Category = "Genesis|Movement") float StaminaRegenPerSecond = 12.f;
	UPROPERTY(EditAnywhere, Category = "Genesis|Movement") float MaxMantleHeight = 190.f;
	UPROPERTY(EditAnywhere, Category = "Genesis|Movement") float SafeFallSpeed = 1100.f; // cm/s; above: damage
	UPROPERTY(EditAnywhere, Category = "Genesis|Interaction") float InteractDistance = 260.f;
	UPROPERTY(EditAnywhere, Category = "Genesis|Interaction") float VehicleEnterDistance = 350.f;

private:
	bool bFirstPerson = false;
	bool bWantsSprint = false;
	float StaminaCooldown = 0.f;
	float LowestFallSpeed = 0.f;

	// Mantle interpolation
	bool bMantling = false;
	FVector MantleStart = FVector::ZeroVector;
	FVector MantleTarget = FVector::ZeroVector;
	float MantleAlpha = 0.f;

	TWeakObjectPtr<AActor> FocusedActor;
	FText FocusText;
	TMap<FName, int32> Inventory;
	TMap<FName, FName> Outfit;
};
