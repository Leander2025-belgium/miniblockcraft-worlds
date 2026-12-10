// Owns the GreenIsland clock and weather simulation for a world and drives the
// sun/moon lights, height fog, precipitation effects, material parameters and lightning.
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Genesis/WorldClock.h"
#include "Genesis/Weather.h"
#include "GenesisWorldSubsystem.generated.h"

class ADirectionalLight;
class AExponentialHeightFog;
class UMaterialParameterCollection;
class UNiagaraComponent;
class UAudioComponent;

UENUM(BlueprintType)
enum class EGenesisWeather : uint8
{
	Clear, PartlyCloudy, Overcast, Fog, Rain, HeavyRain, Thunderstorm, Snow
};

UCLASS()
class METROPOLISGAME_API UGenesisWorldSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

	UFUNCTION(BlueprintCallable, Category = "Genesis|Time")
	void SetTimeScale(double GameSecondsPerRealSecond);

	UFUNCTION(BlueprintCallable, Category = "Genesis|Time")
	void SetLocalTime(int32 Year, int32 Month, int32 Day, int32 Hour, int32 Minute);

	UFUNCTION(BlueprintPure, Category = "Genesis|Time")
	FText GetClockText() const;

	UFUNCTION(BlueprintPure, Category = "Genesis|Time")
	float GetHourOfDay() const { return float(Clock.GetHourOfDay()); }

	UFUNCTION(BlueprintCallable, Category = "Genesis|Weather")
	void ForceWeather(EGenesisWeather Weather, bool bInstant);

	UFUNCTION(BlueprintPure, Category = "Genesis|Weather")
	FText GetWeatherText() const;

	UFUNCTION(BlueprintPure, Category = "Genesis|Weather")
	float GetRoadGrip() const { return float(Effects.RoadGrip); }

	UFUNCTION(BlueprintPure, Category = "Genesis|Weather")
	bool ShouldUseHeadlights() const { return Effects.HeadlightsOn > 0.5; }

	const genesis::WorldClock& GetClock() const { return Clock; }
	genesis::WorldClock& GetClockMutable() { return Clock; }
	const genesis::WeatherSim& GetWeather() const { return Weather; }
	genesis::WeatherSim& GetWeatherMutable() { return Weather; }
	const genesis::WeatherEffects& GetEffects() const { return Effects; }

	/** Optional external weather feed (see IWeatherProvider). Not owned. */
	void SetWeatherProvider(genesis::IWeatherProvider* Provider) { Weather.SetProvider(Provider); }

private:
	void FindSceneActors();
	void ApplySun();
	void ApplyAtmosphere();
	void UpdateLightning(float RealDeltaTime);

	genesis::WorldClock Clock;
	genesis::WeatherSim Weather{1};
	genesis::WeatherEffects Effects;

	TWeakObjectPtr<ADirectionalLight> Sun;
	TWeakObjectPtr<ADirectionalLight> Moon;
	TWeakObjectPtr<AExponentialHeightFog> Fog;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialParameterCollection> ParameterCollection;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> Precipitation;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> RainAudio;

	struct FPendingThunder
	{
		double PlayAtRealTime;
		float Volume;
	};
	TArray<FPendingThunder> PendingThunder;
	float LightningFlash = 0.f;
	double RealTime = 0.0;
};
