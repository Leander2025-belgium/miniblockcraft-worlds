// Shows the city simulation: every AI car, bus, scooter, pedestrian and police car of
// genesis::CitySim / PoliceDispatch as an instance of an instanced static mesh (one draw call per
// kind), updated every frame from the simulation. Agents never despawn; beyond RenderRadius their
// instance is collapsed (scale 0) and comes back when you approach.
// The nearest agents also get a kinematic collision proxy (box for vehicles, capsule for people)
// so the player cannot drive or walk through them; hits are reported to the city as offences.
//
// STATUS: written against the UE 5.7 API but NOT compiled or run. Uses engine cubes/cylinders
// until real vehicle and character meshes are assigned (see Docs/03-assets-en-licenties.md).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GenesisTrafficActor.generated.h"

class UInstancedStaticMeshComponent;
class UBoxComponent;
class UCapsuleComponent;
class UStaticMesh;
class UMaterialInterface;
class UGenesisCitySubsystem;

UCLASS()
class METROPOLISGAME_API AGenesisTrafficActor : public AActor
{
	GENERATED_BODY()

public:
	AGenesisTrafficActor();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Meshes are authored 1 m long/wide/high around the origin and scaled per agent. Index: car, taxi, van, bus, scooter. */
	UPROPERTY(EditAnywhere, Category = "Traffic") TArray<TObjectPtr<UStaticMesh>> VehicleMeshes;
	UPROPERTY(EditAnywhere, Category = "Traffic") TObjectPtr<UStaticMesh> PedestrianMesh;
	UPROPERTY(EditAnywhere, Category = "Traffic") TObjectPtr<UStaticMesh> PoliceMesh;
	/** Body material; reads PerInstanceCustomData[0] = brake light, [1] = left/right indicator (-1..1), [2] = colour seed. */
	UPROPERTY(EditAnywhere, Category = "Traffic") TObjectPtr<UMaterialInterface> VehicleMaterial;
	UPROPERTY(EditAnywhere, Category = "Traffic") float RenderRadius = 60000.f; // cm
	UPROPERTY(EditAnywhere, Category = "Traffic") int32 VehicleProxies = 24;
	UPROPERTY(EditAnywhere, Category = "Traffic") int32 PedestrianProxies = 32;

private:
	UFUNCTION()
	void OnProxyHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit);

	UInstancedStaticMeshComponent* MakeLayer(const TCHAR* Name, UStaticMesh* Mesh, int32 CustomFloats);
	void SyncLayer(UInstancedStaticMeshComponent* Layer, const TArray<FTransform>& Transforms);
	void PlaceProxies(const FVector& Viewer);

	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> VehicleLayers;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> PedestrianLayer;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> PoliceLayer;
	UPROPERTY() TArray<TObjectPtr<UBoxComponent>> CarProxyPool;
	UPROPERTY() TArray<TObjectPtr<UCapsuleComponent>> PedProxyPool;
	UPROPERTY() TObjectPtr<UStaticMesh> FallbackCube;
	UPROPERTY() TObjectPtr<UStaticMesh> FallbackCylinder;

	TWeakObjectPtr<UGenesisCitySubsystem> City;
	float LastHitTime = -10.f;
};
