#include "GenesisWorldSubsystem.h"

#include "GenesisSettings.h"
#include "Components/AudioComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/LightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Sound/SoundBase.h"

DEFINE_LOG_CATEGORY_STATIC(LogGenesisWorld, Log, All);

void UGenesisWorldSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	const UGenesisSettings* S = UGenesisSettings::Get();
	Clock.SetTimeScale(S->DefaultTimeScale);
	Weather = genesis::WeatherSim(uint64(S->WorldSeed));
}

bool UGenesisWorldSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UGenesisWorldSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UGenesisWorldSubsystem, STATGROUP_Tickables);
}

void UGenesisWorldSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	FindSceneActors();
	ParameterCollection = UGenesisSettings::Get()->WeatherParameterCollection.LoadSynchronous();
	if (!ParameterCollection)
	{
		UE_LOG(LogGenesisWorld, Warning, TEXT("No WeatherParameterCollection set (Project Settings > Genesis): materials will not react to weather."));
	}
}

void UGenesisWorldSubsystem::FindSceneActors()
{
	UWorld* World = GetWorld();
	for (TActorIterator<ADirectionalLight> It(World); It; ++It)
	{
		ADirectionalLight* L = *It;
		if (L->ActorHasTag(TEXT("Moon"))) Moon = L;
		else if (L->ActorHasTag(TEXT("Sun")) || !Sun.IsValid()) Sun = L;
	}
	for (TActorIterator<AExponentialHeightFog> It(World); It; ++It)
	{
		Fog = *It;
		break;
	}
	if (!Sun.IsValid())
	{
		UE_LOG(LogGenesisWorld, Warning, TEXT("No directional light found: add one (Movable, tag 'Sun', 'Atmosphere Sun Light' on)."));
	}
}

void UGenesisWorldSubsystem::SetTimeScale(double GameSecondsPerRealSecond)
{
	Clock.SetTimeScale(GameSecondsPerRealSecond);
}

void UGenesisWorldSubsystem::SetLocalTime(int32 Year, int32 Month, int32 Day, int32 Hour, int32 Minute)
{
	genesis::CivilDateTime T;
	T.Date = {Year, Month, Day};
	T.Hour = Hour;
	T.Minute = Minute;
	Clock.SetDateTime(T);
}

void UGenesisWorldSubsystem::ForceWeather(EGenesisWeather InWeather, bool bInstant)
{
	Weather.ForceRegime(genesis::WeatherKind(uint8(InWeather)), bInstant);
}

FText UGenesisWorldSubsystem::GetClockText() const
{
	const genesis::CivilDateTime T = Clock.GetDateTime();
	return FText::FromString(FString::Printf(TEXT("%02d:%02d  %02d-%02d-%04d"), T.Hour, T.Minute, T.Date.Day, T.Date.Month, T.Date.Year));
}

FText UGenesisWorldSubsystem::GetWeatherText() const
{
	static const TCHAR* Names[] = {TEXT("Zonnig"), TEXT("Licht bewolkt"), TEXT("Bewolkt"), TEXT("Mist"), TEXT("Regen"), TEXT("Zware regen"), TEXT("Onweer"), TEXT("Sneeuw")};
	const genesis::WeatherState& S = Weather.GetState();
	const int32 Idx = FMath::Clamp(int32(S.Regime), 0, 7);
	return FText::FromString(FString::Printf(TEXT("%s  %.0f\u00B0C  wind %.0f km/u"), Names[Idx], S.TemperatureC, S.WindSpeedMs * 3.6));
}

void UGenesisWorldSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	RealTime += DeltaTime;
	const double GameDelta = Clock.Advance(DeltaTime);
	Weather.Tick(Clock, GameDelta);
	Effects = genesis::ComputeWeatherEffects(Weather.GetState(), Clock.GetDaylightFactor());

	ApplySun();
	ApplyAtmosphere();
	UpdateLightning(DeltaTime);
}

void UGenesisWorldSubsystem::ApplySun()
{
	const genesis::SunPosition SunPos = Clock.GetSun();
	const genesis::WeatherState& W = Weather.GetState();
	const UGenesisSettings* S = UGenesisSettings::Get();
	const double Day = Clock.GetDaylightFactor();

	if (ADirectionalLight* L = Sun.Get())
	{
		// Light travels from the sun towards the ground: yaw = azimuth + 180, pitch = -elevation.
		L->SetActorRotation(FRotator(-SunPos.ElevationDeg, SunPos.AzimuthDeg + 180.0, 0.0));
		const double CloudDim = 1.0 - 0.65 * W.CloudCover;
		L->GetLightComponent()->SetIntensity(float(S->SunIlluminanceLux * Day * CloudDim));
	}
	if (ADirectionalLight* M = Moon.Get())
	{
		// Phase-1 approximation: the moon stands roughly opposite the sun (full moon geometry).
		const double MoonElevation = FMath::Clamp(-SunPos.ElevationDeg, 5.0, 60.0);
		M->SetActorRotation(FRotator(-MoonElevation, SunPos.AzimuthDeg, 0.0));
		M->GetLightComponent()->SetIntensity(float(S->MoonIlluminanceLux * (1.0 - Day) * (1.0 - 0.8 * W.CloudCover)));
	}
}

void UGenesisWorldSubsystem::ApplyAtmosphere()
{
	const genesis::WeatherState& W = Weather.GetState();
	const UGenesisSettings* S = UGenesisSettings::Get();
	UWorld* World = GetWorld();

	if (AExponentialHeightFog* F = Fog.Get())
	{
		const double Haze = FMath::Clamp(W.PrecipitationMmH / 10.0, 0.0, 1.0) * 0.3;
		const double Density = FMath::Lerp(double(S->ClearFogDensity), double(S->DenseFogDensity), FMath::Clamp(FMath::Pow(W.FogDensity, 1.5) + Haze, 0.0, 1.0));
		F->GetComponent()->SetFogDensity(float(Density));
	}

	if (ParameterCollection)
	{
		if (UMaterialParameterCollectionInstance* Inst = World->GetParameterCollectionInstance(ParameterCollection))
		{
			Inst->SetScalarParameterValue(TEXT("Wetness"), float(W.SurfaceWetness));
			Inst->SetScalarParameterValue(TEXT("Puddles"), float(W.PuddleAmount));
			Inst->SetScalarParameterValue(TEXT("SnowCover"), float(W.SnowCover));
			Inst->SetScalarParameterValue(TEXT("Rain"), float(FMath::Clamp(W.PrecipitationMmH / 10.0, 0.0, 1.0)));
			Inst->SetScalarParameterValue(TEXT("CloudCover"), float(W.CloudCover));
			Inst->SetScalarParameterValue(TEXT("FogDensity"), float(W.FogDensity));
			Inst->SetScalarParameterValue(TEXT("WindSpeed"), float(W.WindSpeedMs));
			Inst->SetScalarParameterValue(TEXT("WindGust"), float(W.WindGustMs));
			Inst->SetScalarParameterValue(TEXT("WindDirection"), float(W.WindDirectionDeg));
			Inst->SetScalarParameterValue(TEXT("Temperature"), float(W.TemperatureC));
			Inst->SetScalarParameterValue(TEXT("NightFactor"), float(1.0 - Clock.GetDaylightFactor()));
			Inst->SetScalarParameterValue(TEXT("LightningFlash"), LightningFlash);
		}
	}

	// Precipitation follows the active camera (on foot or in a vehicle).
	APlayerController* PC = World->GetFirstPlayerController();
	APlayerCameraManager* Cam = PC ? PC->PlayerCameraManager.Get() : nullptr;
	if (!Precipitation && Cam)
	{
		if (UNiagaraSystem* Sys = S->PrecipitationSystem.LoadSynchronous())
		{
			Precipitation = UNiagaraFunctionLibrary::SpawnSystemAttached(Sys, Cam->GetRootComponent(), NAME_None, FVector(0, 0, 400), FRotator::ZeroRotator,
				EAttachLocation::KeepRelativeOffset, false);
		}
		if (USoundBase* Loop = S->RainLoopSound.LoadSynchronous())
		{
			RainAudio = UGameplayStatics::SpawnSound2D(World, Loop, 0.001f, 1.f, 0.f, nullptr, true, false);
		}
	}
	const float Intensity = float(FMath::Clamp(W.PrecipitationMmH / 10.0, 0.0, 1.0));
	if (Precipitation)
	{
		Precipitation->SetVariableFloat(TEXT("Intensity"), Intensity);
		Precipitation->SetVariableFloat(TEXT("SnowFraction"), float(W.SnowFraction));
		const double Rad = FMath::DegreesToRadians(W.WindDirectionDeg + 180.0); // blowing towards
		Precipitation->SetVariableVec3(TEXT("Wind"), FVector(FMath::Cos(Rad), FMath::Sin(Rad), 0.0) * W.WindSpeedMs * 100.0);
	}
	if (RainAudio)
	{
		RainAudio->SetVolumeMultiplier(FMath::Max(0.001f, Intensity * float(1.0 - W.SnowFraction)));
	}
}

void UGenesisWorldSubsystem::UpdateLightning(float RealDeltaTime)
{
	LightningFlash = FMath::Max(0.f, LightningFlash - RealDeltaTime * 6.f);
	for (const genesis::LightningStrike& Strike : Weather.ConsumeStrikes())
	{
		LightningFlash = FMath::Max(LightningFlash, float(Strike.Intensity * FMath::Clamp(3000.0 / Strike.DistanceM, 0.15, 1.0)));
		// Thunder delay is physical (speed of sound) in real seconds, independent of the time scale.
		PendingThunder.Add({RealTime + Strike.ThunderDelayS, float(FMath::Clamp(2000.0 / Strike.DistanceM, 0.1, 1.0))});
	}
	if (PendingThunder.Num() == 0) return;
	USoundBase* Thunder = UGenesisSettings::Get()->ThunderSound.LoadSynchronous();
	for (int32 I = PendingThunder.Num() - 1; I >= 0; --I)
	{
		if (RealTime < PendingThunder[I].PlayAtRealTime) continue;
		if (Thunder) UGameplayStatics::PlaySound2D(GetWorld(), Thunder, PendingThunder[I].Volume);
		PendingThunder.RemoveAtSwap(I);
	}
}
