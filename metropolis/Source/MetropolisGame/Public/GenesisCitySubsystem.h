// Owns the living city (genesis::CityRuntime) for a game world: traffic, transit, the address
// book, markets, jobs, police, phone and map. It feeds the runtime with the player's position,
// speed and collisions every frame and exposes the results to HUD, phone and Blueprints.
//
// STATUS: written against the UE 5.7 API but NOT compiled or run (no Unreal Engine in the
// environment this was written in). All decisions it forwards are tested in GenesisCore
// (Tests/Core/TestCityRuntime.cpp); this class only converts units and owns objects.
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Genesis/CityRuntime.h"
#include "GenesisCitySubsystem.generated.h"

/** One line of the HUD feed (fines, mission results, police). */
USTRUCT(BlueprintType)
struct FGenesisNotification
{
	GENERATED_BODY()
	UPROPERTY(BlueprintReadOnly) FText Text;
	UPROPERTY(BlueprintReadOnly) float RealTimeSeconds = 0.f;
};

UCLASS()
class METROPOLISGAME_API UGenesisCitySubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

	/** True once the city was generated and validated. */
	UFUNCTION(BlueprintPure, Category = "Genesis|City") bool IsReady() const { return Runtime.IsValid(); }
	UFUNCTION(BlueprintPure, Category = "Genesis|City") FString GetValidationReport() const { return ValidationReport; }

	// Plan (metres, X east, Y north) <-> Unreal world (cm, X north, Y east) around CityOrigin.
	FVector PlanToWorld(const genesis::Vec2& P, double UpM = 0.0) const;
	genesis::Vec2 WorldToPlan(const FVector& W) const;
	/** Unreal yaw (0 = north, clockwise) for a plan heading (0 = east, counter-clockwise). */
	static double PlanHeadingToYaw(double PlanDeg) { return 90.0 - PlanDeg; }

	// HUD
	UFUNCTION(BlueprintPure, Category = "Genesis|City") int32 GetWantedStars() const;
	UFUNCTION(BlueprintPure, Category = "Genesis|City") FText GetObjectiveText() const;
	UFUNCTION(BlueprintPure, Category = "Genesis|City") FText GetGpsInstruction() const;
	UFUNCTION(BlueprintPure, Category = "Genesis|City") FText GetLocationText() const;
	UFUNCTION(BlueprintPure, Category = "Genesis|City") TArray<FGenesisNotification> GetRecentNotifications(float MaxAgeSeconds = 8.f) const;

	// Phone actions (return a Dutch message for the UI; empty = success)
	UFUNCTION(BlueprintCallable, Category = "Genesis|City") void RefreshJobs();
	UFUNCTION(BlueprintCallable, Category = "Genesis|City") FText AcceptMission(int32 MissionId);
	UFUNCTION(BlueprintCallable, Category = "Genesis|City") void AbandonMission();
	UFUNCTION(BlueprintCallable, Category = "Genesis|City") FText BuyVehicle(const FString& SpecId);
	UFUNCTION(BlueprintCallable, Category = "Genesis|City") FText BuyProperty(const FString& ListingId);
	UFUNCTION(BlueprintCallable, Category = "Genesis|City") void SetWaypointWorld(const FVector& WorldTarget);

	/** Physics layer reports: set for one frame. */
	void ReportVehicleCollision(bool bWithPedestrian) { (bWithPedestrian ? bHitPedestrianThisFrame : bHitVehicleThisFrame) = true; }
	void ReportRedLight() { bRedLightThisFrame = true; }
	void SetPhoneScreenOn(bool bOn) { bPhoneOn = bOn; }

	genesis::CityRuntime* GetRuntime() const { return Runtime.Get(); }
	const FVector& GetCityOrigin() const { return CityOrigin; }

	/** World position of the plan origin (south-west corner of the district). */
	UPROPERTY(EditAnywhere, Category = "Genesis|City") FVector CityOrigin = FVector::ZeroVector;

private:
	genesis::PlayerFrame SamplePlayer(float DeltaTime);
	void TeleportPlayer(const genesis::Vec2& P);
	void Notify(const FString& Text);

	TUniquePtr<genesis::CityRuntime> Runtime;
	FString ValidationReport;
	TArray<FGenesisNotification> Feed;
	FVector LastPlayerLocation = FVector::ZeroVector;
	bool bHaveLastLocation = false;
	bool bHitVehicleThisFrame = false;
	bool bHitPedestrianThisFrame = false;
	bool bRedLightThisFrame = false;
	bool bPhoneOn = false;
	double RealTime = 0.0;
};
