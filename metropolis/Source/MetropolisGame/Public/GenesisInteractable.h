#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "GenesisInteractable.generated.h"

class AGenesisCharacter;

UINTERFACE(MinimalAPI, BlueprintType)
class UGenesisInteractable : public UInterface
{
	GENERATED_BODY()
};

/** Anything the player can use with the interact key: doors, lift buttons, pickups, NPCs, shop counters. */
class METROPOLISGAME_API IGenesisInteractable
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Genesis|Interaction")
	void Interact(AGenesisCharacter* User);

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Genesis|Interaction")
	FText GetInteractionText() const;
};
