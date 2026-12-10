#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "GenesisSaveGame.generated.h"

/** Thin Unreal container around the GenesisCore "MBLG" save format (versioned, CRC-checked). */
UCLASS()
class METROPOLISGAME_API UGenesisSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY()
	TArray<uint8> Payload;

	UPROPERTY()
	FString Summary;

	UPROPERTY()
	FDateTime SavedAtUtc;
};
