// Munkbay Centraal in 3D from genesis::StationLayout: the rail deck (+1) with 15 island platforms,
// the grand hall with tram and bus platforms (0), the metro (-1), columns, roof and canopy,
// working escalators (they carry characters), stairs with real treads, lifts with call
// buttons, departure boards fed by the timetable, and the trains, metros, trams and buses that
// stand at their platforms according to the timetable and can be boarded.
//
// STATUS: written against the UE 5.7 API but NOT compiled or run. Layout, reachability,
// boards, vehicle positions and round trips are tested in GenesisCore (Tests/Core/TestStation.cpp).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GenesisInteractable.h"
#include "GenesisStationActor.generated.h"

class UInstancedStaticMeshComponent;
class UBoxComponent;
class UTextRenderComponent;
class UStaticMesh;
class UMaterialInterface;
class AGenesisCharacter;
namespace genesis { class StationLayout; }

UCLASS()
class METROPOLISGAME_API AGenesisStationActor : public AActor, public IGenesisInteractable
{
	GENERATED_BODY()

public:
	AGenesisStationActor();
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Interact near an open door: rides to the last stop of that trip and back (see header comment). */
	virtual void Interact_Implementation(AGenesisCharacter* User) override;
	virtual FText GetInteractionText_Implementation() const override;

	UFUNCTION(CallInEditor, BlueprintCallable, Category = "Station") void Rebuild();

	UPROPERTY(EditAnywhere, Category = "Station") int64 WorldSeed = 2027;
	/** Materials per genesis::StationSolidKind: Slab, PlatformDeck, TrackBed, Column, Roof, Wall, Canopy. */
	UPROPERTY(EditAnywhere, Category = "Station|Look") TArray<TObjectPtr<UMaterialInterface>> SolidMaterials;
	UPROPERTY(EditAnywhere, Category = "Station|Look") TObjectPtr<UMaterialInterface> EscalatorMaterial;
	UPROPERTY(EditAnywhere, Category = "Station|Look") TObjectPtr<UMaterialInterface> RailMaterial;
	/** Vehicle bodies per transit mode (rail, tram, bus, metro), 1 m cube convention; empty = cube. */
	UPROPERTY(EditAnywhere, Category = "Station|Look") TArray<TObjectPtr<UStaticMesh>> VehicleMeshes;
	UPROPERTY(EditAnywhere, Category = "Station") float BoardingRadius = 600.f; // cm

	UPROPERTY(VisibleAnywhere, Category = "Station") FString BuildReport;

private:
	void BuildSolids();
	void BuildCirculation();
	void BuildBoards();
	void UpdateBoards();
	void UpdateVehicles();
	void MoveEscalatorRiders(float DeltaSeconds);
	UInstancedStaticMeshComponent* Layer(const FName& Name, UStaticMesh* Mesh, UMaterialInterface* Material, bool bCollision);
	FVector Local(double X, double Y, double Z) const; // station-local metres -> actor-relative cm

	TSharedPtr<genesis::StationLayout> Layout;

	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> Layers;
	UPROPERTY() TArray<TObjectPtr<UTextRenderComponent>> BoardTexts;
	UPROPERTY() TArray<TObjectPtr<UBoxComponent>> EscalatorVolumes;
	UPROPERTY() TArray<TObjectPtr<AActor>> SpawnedActors;
	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> VehicleLayers;
	UPROPERTY() TObjectPtr<UStaticMesh> FallbackCube;

	struct FEscalator { FVector Dir; float SpeedCmS; };
	TArray<FEscalator> EscalatorDirs;
	float BoardTimer = 0.f;
	int32 NearestOpenTrip = -1;
	FText InteractionText;
};
