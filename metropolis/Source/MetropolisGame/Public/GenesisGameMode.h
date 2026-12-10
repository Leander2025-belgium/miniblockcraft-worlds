#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GenesisGameMode.generated.h"

UCLASS()
class METROPOLISGAME_API AGenesisGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AGenesisGameMode();
	virtual UClass* GetDefaultPawnClassForController_Implementation(AController* InController) override;
};
