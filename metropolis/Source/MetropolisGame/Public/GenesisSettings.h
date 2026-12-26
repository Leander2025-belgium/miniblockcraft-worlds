#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "GenesisSettings.generated.h"

class UMaterialParameterCollection;
class UNiagaraSystem;
class USoundBase;
class USkeletalMesh;
class AGenesisCharacter;

/** Project-wide settings (Project Settings > Game > Genesis). Stored in DefaultGame.ini. */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Genesis"))
class METROPOLISGAME_API UGenesisSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	/** Scalars written every frame: Wetness, Puddles, SnowCover, Rain, CloudCover, FogDensity,
	 *  WindSpeed, WindDirection, NightFactor, LightningFlash, Temperature. */
	UPROPERTY(Config, EditAnywhere, Category = "World")
	TSoftObjectPtr<UMaterialParameterCollection> WeatherParameterCollection;

	/** Camera-attached precipitation system. User parameters: User.Intensity (0..1), User.SnowFraction (0..1), User.Wind (vector). */
	UPROPERTY(Config, EditAnywhere, Category = "World")
	TSoftObjectPtr<UNiagaraSystem> PrecipitationSystem;

	UPROPERTY(Config, EditAnywhere, Category = "World")
	TSoftObjectPtr<USoundBase> ThunderSound;

	UPROPERTY(Config, EditAnywhere, Category = "World")
	TSoftObjectPtr<USoundBase> RainLoopSound;

	/** Game seconds per real second (30 = a game day lasts 48 minutes). */
	UPROPERTY(Config, EditAnywhere, Category = "World", meta = (ClampMin = "0"))
	double DefaultTimeScale = 30.0;

	UPROPERTY(Config, EditAnywhere, Category = "World")
	int64 WorldSeed = 2027;

	/** Simulated AI cars and pedestrians. They never despawn; only nearby ones get a mesh. */
	UPROPERTY(Config, EditAnywhere, Category = "City", meta = (ClampMin = "0", ClampMax = "5000"))
	int32 TrafficVehicles = 400;

	UPROPERTY(Config, EditAnywhere, Category = "City", meta = (ClampMin = "0", ClampMax = "10000"))
	int32 TrafficPedestrians = 600;

	/** Enterable floors per building with an interior. */
	UPROPERTY(Config, EditAnywhere, Category = "City", meta = (ClampMin = "0", ClampMax = "6"))
	int32 InteriorFloors = 3;

	/** Name of the level that hosts the generated city (others get no city simulation). */
	UPROPERTY(Config, EditAnywhere, Category = "City")
	FString CityMapName = TEXT("Munkbay");

	/** Peak sun illuminance in lux for the directional light (physically based exposure). */
	UPROPERTY(Config, EditAnywhere, Category = "Lighting")
	float SunIlluminanceLux = 110000.f;

	UPROPERTY(Config, EditAnywhere, Category = "Lighting")
	float MoonIlluminanceLux = 0.3f;

	/** Fog density of the exponential height fog at FogDensity = 1 (dense fog). */
	UPROPERTY(Config, EditAnywhere, Category = "Lighting")
	float DenseFogDensity = 0.25f;

	UPROPERTY(Config, EditAnywhere, Category = "Lighting")
	float ClearFogDensity = 0.008f;

	/** Clothing catalogue: item id (e.g. "outfit.linen_shirt") -> modular skeletal mesh sharing the player skeleton. */
	UPROPERTY(Config, EditAnywhere, Category = "Outfit")
	TMap<FName, TSoftObjectPtr<USkeletalMesh>> OutfitCatalogue;

	/** Player Blueprint (mesh, animation blueprint) derived from AGenesisCharacter. Empty = C++ class (capsule only). */
	UPROPERTY(Config, EditAnywhere, Category = "Player")
	TSoftClassPtr<AGenesisCharacter> PlayerCharacterClass;

	/** Save slot used by Continue / quick save. */
	UPROPERTY(Config, EditAnywhere, Category = "Save")
	FString DefaultSaveSlot = TEXT("Genesis_Slot1");

	static const UGenesisSettings* Get() { return GetDefault<UGenesisSettings>(); }
};
