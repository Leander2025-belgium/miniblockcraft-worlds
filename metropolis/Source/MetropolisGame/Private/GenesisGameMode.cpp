#include "GenesisGameMode.h"

#include "GenesisCharacter.h"
#include "GenesisPlayerController.h"
#include "GenesisSettings.h"

AGenesisGameMode::AGenesisGameMode()
{
	DefaultPawnClass = AGenesisCharacter::StaticClass();
	PlayerControllerClass = AGenesisPlayerController::StaticClass();
}

UClass* AGenesisGameMode::GetDefaultPawnClassForController_Implementation(AController* InController)
{
	if (UClass* Custom = UGenesisSettings::Get()->PlayerCharacterClass.LoadSynchronous())
	{
		return Custom;
	}
	return Super::GetDefaultPawnClassForController_Implementation(InController);
}
