// Vehicle systems on top of the Chaos physics of AGenesisVehiclePawn, driven by GenesisCore:
// gearbox and engine (rpm, gear, fuel, shift timing), weather-dependent tyre grip with
// aquaplaning, automatic headlights, fog lights, brake and reverse lights, self-cancelling
// indicators and hazards, zone damage with its effects (power, steering pull, smoke), audio
// parameters, the dashboard and three planar mirrors (scene captures aimed by ComputeMirror).
//
// Chaos keeps doing the rigid-body physics; this component sets Chaos' engine torque, top speed,
// steering offset and tyre friction from the GenesisCore model each frame, and reads the real
// speed back, so the dashboard and sounds follow what the car actually does.
//
// STATUS: written against the UE 5.7 API but NOT compiled or run. The models are tested in
// GenesisCore (Tests/Core/TestVehicles.cpp); the coupling to Chaos is untested and will need
// tuning per vehicle Blueprint.
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Genesis/VehicleSystems.h"
#include "GenesisVehicleSystemsComponent.generated.h"

class USceneCaptureComponent2D;
class UTextureRenderTarget2D;
class UPointLightComponent;

USTRUCT(BlueprintType)
struct FGenesisDashboard
{
	GENERATED_BODY()
	UPROPERTY(BlueprintReadOnly) int32 SpeedKmh = 0;
	UPROPERTY(BlueprintReadOnly) int32 Rpm = 0;
	UPROPERTY(BlueprintReadOnly) FString Gear;
	UPROPERTY(BlueprintReadOnly) float Fuel = 1.f;
	UPROPERTY(BlueprintReadOnly) float OdometerKm = 0.f;
	UPROPERTY(BlueprintReadOnly) FString Range;
	UPROPERTY(BlueprintReadOnly) bool bLeft = false;
	UPROPERTY(BlueprintReadOnly) bool bRight = false;
	UPROPERTY(BlueprintReadOnly) bool bHeadlights = false;
	UPROPERTY(BlueprintReadOnly) bool bHighBeam = false;
	UPROPERTY(BlueprintReadOnly) bool bFog = false;
	UPROPERTY(BlueprintReadOnly) bool bCheckEngine = false;
	UPROPERTY(BlueprintReadOnly) bool bLowFuel = false;
	UPROPERTY(BlueprintReadOnly) bool bElectric = false;
	UPROPERTY(BlueprintReadOnly) FString Surface;
};

UCLASS(ClassGroup = (Genesis), meta = (BlueprintSpawnableComponent))
class METROPOLISGAME_API UGenesisVehicleSystemsComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UGenesisVehicleSystemsComponent();
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Spec id from genesis::StandardFleet (zenvo_city, zenvo_gt, greenline_citybus, ...). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Genesis|Vehicle") FName SpecId = TEXT("zenvo_city");

	// Mirror geometry in vehicle space (cm, X forward, Y right, Z up) and their render targets.
	UPROPERTY(EditAnywhere, Category = "Genesis|Mirrors") FVector LeftMirror = FVector(60.f, -98.f, 105.f);
	UPROPERTY(EditAnywhere, Category = "Genesis|Mirrors") FVector RightMirror = FVector(60.f, 98.f, 105.f);
	UPROPERTY(EditAnywhere, Category = "Genesis|Mirrors") FVector RearMirror = FVector(30.f, 0.f, 128.f);
	UPROPERTY(EditAnywhere, Category = "Genesis|Mirrors") TObjectPtr<UTextureRenderTarget2D> LeftMirrorTarget;
	UPROPERTY(EditAnywhere, Category = "Genesis|Mirrors") TObjectPtr<UTextureRenderTarget2D> RightMirrorTarget;
	UPROPERTY(EditAnywhere, Category = "Genesis|Mirrors") TObjectPtr<UTextureRenderTarget2D> RearMirrorTarget;
	/** Mirror captures per second (they are expensive; 0 disables them, e.g. on the Low profile). */
	UPROPERTY(EditAnywhere, Category = "Genesis|Mirrors") float MirrorUpdateHz = 20.f;

	UFUNCTION(BlueprintCallable, Category = "Genesis|Vehicle") void SetInputs(float Throttle, float Brake, float Steer, bool bHandbrake);
	UFUNCTION(BlueprintCallable, Category = "Genesis|Vehicle") void IndicatorLeft();
	UFUNCTION(BlueprintCallable, Category = "Genesis|Vehicle") void IndicatorRight();
	UFUNCTION(BlueprintCallable, Category = "Genesis|Vehicle") void ToggleHazards();
	UFUNCTION(BlueprintCallable, Category = "Genesis|Vehicle") void CycleHeadlightMode();
	UFUNCTION(BlueprintCallable, Category = "Genesis|Vehicle") void ToggleHighBeam();
	/** Impact from the physics layer: speed change (m/s) and direction in vehicle space (X forward, Y right). */
	void ApplyImpact(double DeltaVMs, double DirForward, double DirRight);
	UFUNCTION(BlueprintCallable, Category = "Genesis|Vehicle") void Repair();

	UFUNCTION(BlueprintPure, Category = "Genesis|Vehicle") FGenesisDashboard GetDashboard() const { return Dash; }
	UFUNCTION(BlueprintPure, Category = "Genesis|Vehicle") float GetCondition() const { return float(Damage.Condition()); }
	UFUNCTION(BlueprintPure, Category = "Genesis|Vehicle") bool IsLeftLampOn() const { return Lights.LeftLampOn(); }
	UFUNCTION(BlueprintPure, Category = "Genesis|Vehicle") bool IsRightLampOn() const { return Lights.RightLampOn(); }
	UFUNCTION(BlueprintPure, Category = "Genesis|Vehicle") bool AreHeadlightsOn() const { return Lights.HeadlightsOn(); }
	UFUNCTION(BlueprintPure, Category = "Genesis|Vehicle") bool AreBrakeLightsOn() const { return Lights.BrakeLightsOn(); }
	UFUNCTION(BlueprintPure, Category = "Genesis|Vehicle") bool AreReverseLightsOn() const { return Lights.ReverseLightsOn(); }

	const genesis::VehicleSpec& GetSpec() const { return Spec; }
	const genesis::VehicleAudioParams& GetAudio() const { return Audio; }

private:
	void ApplyToChaos(const genesis::GripInfo& Grip, const genesis::DamageEffects& Fx);
	void ApplyToMaterials();
	void UpdateMirrors(float DeltaTime);
	USceneCaptureComponent2D* MakeMirror(const TCHAR* Name, UTextureRenderTarget2D* Target);

	genesis::VehicleSpec Spec;
	TUniquePtr<genesis::Drivetrain> Engine;
	genesis::VehicleLights Lights;
	genesis::VehicleDamage Damage;
	genesis::VehicleAudioParams Audio;
	FGenesisDashboard Dash;
	genesis::DriveInput Input;
	double OdometerStartKm = 0.0;
	double PrevSpeedMs = 0.0;
	float MirrorTimer = 0.f;
	int32 PrevShiftCount = 0;

	UPROPERTY() TObjectPtr<USceneCaptureComponent2D> LeftCapture;
	UPROPERTY() TObjectPtr<USceneCaptureComponent2D> RightCapture;
	UPROPERTY() TObjectPtr<USceneCaptureComponent2D> RearCapture;
	UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> IndicatorLamps; // left front/rear, right front/rear
};
