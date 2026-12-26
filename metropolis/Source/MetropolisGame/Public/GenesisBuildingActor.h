// One procedurally generated building of Munkbay: the GenesisCore design (style, massing,
// facade with recessed windows, roof, shopfronts) as a procedural mesh with six material slots,
// and for enterable buildings the interior: walls with door lintels, floor slabs, stairs, a lift,
// furniture, doors and ceiling lights, all aligned to the shell by GenesisCore.
// Two detail levels: the full building with interior near the camera, a box model far away.
//
// STATUS: written against the UE 5.7 API but NOT compiled or run. The geometry is checked in
// GenesisCore (closed meshes, walkable interiors); what is untested is this conversion to
// Unreal components, materials and collision.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GenesisBuildingActor.generated.h"

class UProceduralMeshComponent;
class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UStaticMesh;
class AGenesisDoor;
class AGenesisElevator;

namespace genesis { struct EnterableBuilding; struct DistrictPlan; }

UCLASS()
class METROPOLISGAME_API AGenesisBuildingActor : public AActor
{
	GENERATED_BODY()

public:
	AGenesisBuildingActor();
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;

	/** Which lot of the district plan this is (the actor stands on the lot centre). */
	UPROPERTY(EditAnywhere, Category = "Building") int32 LotIndex = 0;
	UPROPERTY(EditAnywhere, Category = "Building") int64 WorldSeed = 2027;
	UPROPERTY(EditAnywhere, Category = "Building") int32 InteriorFloors = 3;
	/** Distance (cm) beyond which the box model replaces the detailed building and its interior. */
	UPROPERTY(EditAnywhere, Category = "Building") float DetailDistance = 25000.f;
	UPROPERTY(EditAnywhere, Category = "Building") int32 MaxInteriorLights = 24;

	/** Materials per genesis::MeshMaterial: Wall, Glass, Frame, Trim, Roof, Shopfront. Vector parameter "Tint" gets the design colour. */
	UPROPERTY(EditAnywhere, Category = "Building|Look") TArray<TObjectPtr<UMaterialInterface>> FacadeMaterials;
	/** Furniture meshes per genesis::FurnitureKind (1 m cube convention); missing entries use a cube. */
	UPROPERTY(EditAnywhere, Category = "Building|Look") TMap<uint8, TObjectPtr<UStaticMesh>> FurnitureMeshes;
	UPROPERTY(EditAnywhere, Category = "Building|Look") TObjectPtr<UMaterialInterface> InteriorWallMaterial;
	UPROPERTY(EditAnywhere, Category = "Building|Look") TObjectPtr<UMaterialInterface> FloorMaterial;

	UFUNCTION(CallInEditor, BlueprintCallable, Category = "Building") void Rebuild();

	UPROPERTY(VisibleAnywhere, Category = "Building") FString BuildingName;
	UPROPERTY(VisibleAnywhere, Category = "Building") FString BuildReport;

	/** Shared district plan per seed (generated once, used by every building actor). */
	static TSharedPtr<const genesis::DistrictPlan> GetPlan(int64 Seed);

private:
	void BuildShell(const genesis::EnterableBuilding& B, UProceduralMeshComponent* Target, bool bCollision);
	void BuildInterior(const genesis::EnterableBuilding& B);
	void ClearSpawned();
	UInstancedStaticMeshComponent* Boxes(const FName& Name, UStaticMesh* Mesh, UMaterialInterface* Material, bool bCollision);
	void AddBox(UInstancedStaticMeshComponent* Layer, double MinX, double MinY, double MinZ, double MaxX, double MaxY, double MaxZ);
	void SetDetail(bool bNear);

	UPROPERTY(VisibleAnywhere) TObjectPtr<UProceduralMeshComponent> DetailMesh;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UProceduralMeshComponent> FarMesh;
	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> InteriorLayers;
	UPROPERTY() TArray<TObjectPtr<USceneComponent>> InteriorLights;
	UPROPERTY() TArray<TObjectPtr<AActor>> SpawnedActors;
	UPROPERTY() TObjectPtr<UStaticMesh> FallbackCube;

	bool bDetail = true;
	bool bHasInterior = false;
	float CheckTimer = 0.f;
};
