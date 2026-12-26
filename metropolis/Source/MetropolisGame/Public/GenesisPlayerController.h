#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "GenesisPlayerController.generated.h"

class SGenesisMainMenu;
class SGenesisHud;
class SGenesisPhone;

UCLASS()
class METROPOLISGAME_API AGenesisPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Genesis|UI")
	void ShowMainMenu(bool bShow);

	UFUNCTION(BlueprintPure, Category = "Genesis|UI")
	bool IsMainMenuOpen() const { return bMenuOpen; }

	UFUNCTION(BlueprintCallable, Category = "Genesis|UI")
	void ShowPhone(bool bShow);

	void SetStatusMessage(const FString& Message);
	FText GetStatusMessage() const;

	void MenuContinue();
	void MenuLoad();
	void MenuSave();
	void MenuQuit();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void SetupInputComponent() override;
	virtual void OnPossess(APawn* InPawn) override;

private:
	void ToggleMenu() { ShowMainMenu(!bMenuOpen); }
	void TogglePhone() { ShowPhone(!bPhoneOpen); }
	void QuickSave();
	void AutoSave();

	TSharedPtr<SGenesisMainMenu> MenuWidget;
	TSharedPtr<SGenesisHud> HudWidget;
	TSharedPtr<SGenesisPhone> PhoneWidget;
	bool bMenuOpen = false;
	bool bPhoneOpen = false;
	FString StatusMessage;
	double StatusTime = -100.0;
	FTimerHandle AutoSaveTimer;
};
