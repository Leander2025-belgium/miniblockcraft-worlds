// Drivable wheeled vehicle on Chaos Vehicles: enter/exit, chase and interior camera,
// throttle/brake/steer/handbrake, head- and brake lights, engine sound parameters,
// weather-dependent tyre grip and a collision damage model.
// One class covers cars, sports cars, supercars, EVs, vans, trucks and buses: the
// differences live in the Blueprint child (mesh, wheels, engine curve, mass, seats).
#pragma once

#include "CoreMinimal.h"
#include "WheeledVehiclePawn.h"
#include "GenesisVehiclePawn.generated.h"

class AGenesisCharacter;
class UAudioComponent;
class UCameraComponent;
class UChaosWheeledVehicleMovementComponent;
class UPointLightComponent;
class USpotLightComponent;
class USpringArmComponent;
class USoundBase;
class UGenesisVehicleSystemsComponent;
struct FInputActionValue;

UENUM(BlueprintType)
enum class EGenesisVehicleClass : uint8
{
	Sedan, SportsCar, Supercar, Electric, Van, Truck, Bus
};

UENUM(BlueprintType)
enum class EGenesisLightMode : uint8
{
	Auto, On, Off
};

UCLASS()
class METROPOLISGAME_API AGenesisVehiclePawn : public AWheeledVehiclePawn
{
	GENERATED_BODY()

public:
	AGenesisVehiclePawn(const FObjectInitializer& ObjectInitializer);
	UGenesisVehicleSystemsComponent* GetSystems() const { return Systems; }

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

	bool EnterVehicle(AGenesisCharacter* Character);
	bool ExitVehicle();
	bool HasDriver() const { return Driver.IsValid(); }
	AGenesisCharacter* GetDriver() const { return Driver.Get(); }

	UFUNCTION(BlueprintPure, Category = "Genesis|Vehicle") float GetSpeedKmh() const;
	UFUNCTION(BlueprintPure, Category = "Genesis|Vehicle") int32 GetGear() const;
	UFUNCTION(BlueprintPure, Category = "Genesis|Vehicle") float GetEngineRpm() const;
	UFUNCTION(BlueprintPure, Category = "Genesis|Vehicle") float GetCondition() const { return Condition; }
	UFUNCTION(BlueprintPure, Category = "Genesis|Vehicle") FText GetVehicleName() const { return DisplayName; }
	UFUNCTION(BlueprintPure, Category = "Genesis|Vehicle") bool IsInteriorView() const { return bInteriorView; }

	/** Asset id used by the economy and save system (e.g. "vehicle.zenvo_city"). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Genesis|Vehicle") FName VehicleId = TEXT("vehicle.zenvo_city");
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Genesis|Vehicle") FText DisplayName = FText::FromString(TEXT("Zenvo City"));
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Genesis|Vehicle") EGenesisVehicleClass VehicleClass = EGenesisVehicleClass::Sedan;

protected:
	void OnThrottle(const FInputActionValue& Value);
	void OnBrake(const FInputActionValue& Value);
	void OnSteer(const FInputActionValue& Value);
	void OnHandbrakeStarted();
	void OnHandbrakeCompleted();
	void OnLook(const FInputActionValue& Value);
	void OnToggleView();
	void OnEnterExit() { ExitVehicle(); }
	void OnHeadlights();
	void OnHighBeam();
	void OnIndicatorLeft();
	void OnIndicatorRight();
	void OnHazards();

	UFUNCTION()
	void OnVehicleHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit);

	UChaosWheeledVehicleMovementComponent* GetChaos() const;
	void ApplyLights();

	UPROPERTY(VisibleAnywhere, Category = "Genesis|Camera") TObjectPtr<USpringArmComponent> ChaseArm;
	UPROPERTY(VisibleAnywhere, Category = "Genesis|Camera") TObjectPtr<UCameraComponent> ChaseCamera;
	UPROPERTY(VisibleAnywhere, Category = "Genesis|Camera") TObjectPtr<UCameraComponent> InteriorCamera;
	UPROPERTY(VisibleAnywhere, Category = "Genesis|Lights") TObjectPtr<USpotLightComponent> HeadlightLeft;
	UPROPERTY(VisibleAnywhere, Category = "Genesis|Lights") TObjectPtr<USpotLightComponent> HeadlightRight;
	UPROPERTY(VisibleAnywhere, Category = "Genesis|Lights") TObjectPtr<UPointLightComponent> BrakeLightLeft;
	UPROPERTY(VisibleAnywhere, Category = "Genesis|Lights") TObjectPtr<UPointLightComponent> BrakeLightRight;
	UPROPERTY(VisibleAnywhere, Category = "Genesis|Audio") TObjectPtr<UAudioComponent> EngineAudio;
	/** Gearbox, lights, indicators, damage, mirrors and dashboard from GenesisCore (spec per Blueprint). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Genesis|Vehicle") TObjectPtr<UGenesisVehicleSystemsComponent> Systems;

	/** Driver eye point relative to the vehicle mesh (cm). */
	UPROPERTY(EditAnywhere, Category = "Genesis|Vehicle") FVector DriverEyeOffset = FVector(-15.f, -38.f, 118.f);
	UPROPERTY(EditAnywhere, Category = "Genesis|Vehicle") float ExitSideDistance = 190.f;
	UPROPERTY(EditAnywhere, Category = "Genesis|Vehicle") float MaxExitSpeedKmh = 12.f;
	/** Impact speed change (cm/s) below which collisions do no damage. */
	UPROPERTY(EditAnywhere, Category = "Genesis|Damage") float DamageThreshold = 350.f;
	UPROPERTY(EditAnywhere, Category = "Genesis|Damage") float DamagePerCmPerSecond = 0.02f;
	/** MetaSound/SoundCue with float inputs "RPM", "Throttle" and "Speed". */
	UPROPERTY(EditAnywhere, Category = "Genesis|Audio") TObjectPtr<USoundBase> EngineSound;

private:
	TWeakObjectPtr<AGenesisCharacter> Driver;
	bool bInteriorView = false;
	float LookYaw = 0.f;
	float LookPitch = 0.f;
	float LookIdle = 0.f;
	float ThrottleInput = 0.f;
	float BrakeInput = 0.f;
	float SteerInput = 0.f;
	bool bHandbrakeHeld = false;
	float Condition = 1.f; // 1 = new, 0 = wrecked
	EGenesisLightMode LightMode = EGenesisLightMode::Auto;
};
