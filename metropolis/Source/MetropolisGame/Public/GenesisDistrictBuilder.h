// Builds a district from the GenesisCore layout (roads, lots, landmark buildings) into the
// level as streamable chunk actors with hierarchical instanced meshes (one draw call per
// mesh type per chunk). Meshes per building use are configurable: start with the layout
// pass, then assign the modular facade/interior kits per use without touching code.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GenesisDistrictBuilder.generated.h"

class UHierarchicalInstancedStaticMeshComponent;
class UMaterialInterface;
class UStaticMesh;

/** Mirrors genesis::BuildingUse (order must match; checked by static_assert). */
UENUM(BlueprintType)
enum class EGenesisBuildingUse : uint8
{
	Station, OfficeTower, MixedUse, Apartments, Townhouse, Villa, Mall, Hotel, Hospital, Police, FireStation, Cinema, Nightclub,
	Restaurant, Cafe, ParkingGarage, MarinaClub, ParkPavilion, BeachClub
};

USTRUCT(BlueprintType)
struct FGenesisMeshStyle
{
	GENERATED_BODY()

	/** Mesh normalised to a 1 m cube with its pivot in the centre (scaled to the lot and height). */
	UPROPERTY(EditAnywhere) TObjectPtr<UStaticMesh> Mesh;
	UPROPERTY(EditAnywhere) TObjectPtr<UMaterialInterface> Material;
};

/** One streaming cell of a generated district. */
UCLASS()
class METROPOLISGAME_API AGenesisDistrictChunk : public AActor
{
	GENERATED_BODY()

public:
	AGenesisDistrictChunk();
	void AddInstance(int32 Layer, const FGenesisMeshStyle& Style, const FTransform& WorldTransform);

	UPROPERTY(VisibleAnywhere) TArray<TObjectPtr<UHierarchicalInstancedStaticMeshComponent>> Layers;
};

UCLASS()
class METROPOLISGAME_API AGenesisDistrictBuilder : public AActor
{
	GENERATED_BODY()

public:
	AGenesisDistrictBuilder();

	UFUNCTION(CallInEditor, BlueprintCallable, Category = "District")
	void BuildDistrict();

	UFUNCTION(CallInEditor, BlueprintCallable, Category = "District")
	void ClearDistrict();

	UPROPERTY(EditAnywhere, Category = "District") int64 Seed = 2027;
	UPROPERTY(EditAnywhere, Category = "District") double SizeEastM = 2400.0;
	UPROPERTY(EditAnywhere, Category = "District") double SizeNorthM = 2000.0;
	/** Edge length of the streaming chunks (World Partition cells load them by distance). */
	UPROPERTY(EditAnywhere, Category = "District") double ChunkSizeM = 400.0;

	UPROPERTY(EditAnywhere, Category = "Style") TMap<EGenesisBuildingUse, FGenesisMeshStyle> BuildingStyles;
	UPROPERTY(EditAnywhere, Category = "Style") FGenesisMeshStyle RoadStyle;
	UPROPERTY(EditAnywhere, Category = "Style") FGenesisMeshStyle SidewalkStyle;
	UPROPERTY(EditAnywhere, Category = "Style") FGenesisMeshStyle BeachStyle;

	UPROPERTY(VisibleAnywhere, Category = "District") FString LastReport;

private:
	UPROPERTY() TArray<TObjectPtr<AGenesisDistrictChunk>> Chunks;
	UPROPERTY() TObjectPtr<UStaticMesh> FallbackCube;
};
