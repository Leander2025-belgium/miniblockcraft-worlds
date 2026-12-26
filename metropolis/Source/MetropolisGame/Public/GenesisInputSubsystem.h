// Builds all Enhanced Input actions and mapping contexts in C++ (no binary assets needed),
// so keyboard/mouse and gamepad controls work in a clean checkout.
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "GenesisInputSubsystem.generated.h"

class UInputAction;
class UInputMappingContext;
class APlayerController;

UCLASS()
class METROPOLISGAME_API UGenesisInputSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** Activates the contexts for walking or for driving on the given local player controller. */
	void ActivateContexts(APlayerController* PC, bool bDriving) const;

	// Common
	UPROPERTY() TObjectPtr<UInputAction> Look;
	UPROPERTY() TObjectPtr<UInputAction> ToggleView;
	UPROPERTY() TObjectPtr<UInputAction> EnterExit;
	UPROPERTY() TObjectPtr<UInputAction> Menu;
	UPROPERTY() TObjectPtr<UInputAction> QuickSave;
	UPROPERTY() TObjectPtr<UInputAction> Phone;
	// On foot
	UPROPERTY() TObjectPtr<UInputAction> Move;
	UPROPERTY() TObjectPtr<UInputAction> Jump;
	UPROPERTY() TObjectPtr<UInputAction> Sprint;
	UPROPERTY() TObjectPtr<UInputAction> Crouch;
	UPROPERTY() TObjectPtr<UInputAction> Interact;
	// Driving
	UPROPERTY() TObjectPtr<UInputAction> Throttle;
	UPROPERTY() TObjectPtr<UInputAction> Brake;
	UPROPERTY() TObjectPtr<UInputAction> Steer;
	UPROPERTY() TObjectPtr<UInputAction> Handbrake;
	UPROPERTY() TObjectPtr<UInputAction> Headlights;
	UPROPERTY() TObjectPtr<UInputAction> HighBeam;
	UPROPERTY() TObjectPtr<UInputAction> IndicatorLeft;
	UPROPERTY() TObjectPtr<UInputAction> IndicatorRight;
	UPROPERTY() TObjectPtr<UInputAction> Hazards;

	UPROPERTY() TObjectPtr<UInputMappingContext> CommonContext;
	UPROPERTY() TObjectPtr<UInputMappingContext> OnFootContext;
	UPROPERTY() TObjectPtr<UInputMappingContext> DrivingContext;
};
