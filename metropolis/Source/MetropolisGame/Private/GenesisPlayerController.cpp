#include "GenesisPlayerController.h"

#include "GenesisCitySubsystem.h"
#include "GenesisPhoneUI.h"

#include "GenesisGameSubsystem.h"
#include "GenesisInputSubsystem.h"
#include "GenesisSettings.h"
#include "GenesisUI.h"
#include "GenesisVehiclePawn.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "Kismet/KismetSystemLibrary.h"
#include "TimerManager.h"

void AGenesisPlayerController::BeginPlay()
{
	Super::BeginPlay();
	if (!IsLocalController()) return;
	if (UGameViewportClient* Viewport = GetWorld()->GetGameViewport())
	{
		HudWidget = SNew(SGenesisHud).Owner(this);
		Viewport->AddViewportWidgetContent(HudWidget.ToSharedRef(), 10);
	}
	GetWorldTimerManager().SetTimer(AutoSaveTimer, this, &AGenesisPlayerController::AutoSave, 300.f, true);
	ShowMainMenu(true);
}

void AGenesisPlayerController::EndPlay(const EEndPlayReason::Type Reason)
{
	if (UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr)
	{
		if (HudWidget) Viewport->RemoveViewportWidgetContent(HudWidget.ToSharedRef());
		if (MenuWidget) Viewport->RemoveViewportWidgetContent(MenuWidget.ToSharedRef());
		if (PhoneWidget) Viewport->RemoveViewportWidgetContent(PhoneWidget.ToSharedRef());
	}
	PhoneWidget.Reset();
	HudWidget.Reset();
	MenuWidget.Reset();
	Super::EndPlay(Reason);
}

void AGenesisPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(InputComponent);
	const UGenesisInputSubsystem* Actions = GetGameInstance()->GetSubsystem<UGenesisInputSubsystem>();
	if (!Input || !Actions) return;
	Input->BindAction(Actions->Menu, ETriggerEvent::Started, this, &AGenesisPlayerController::ToggleMenu);
	Input->BindAction(Actions->QuickSave, ETriggerEvent::Started, this, &AGenesisPlayerController::QuickSave);
	Input->BindAction(Actions->Phone, ETriggerEvent::Started, this, &AGenesisPlayerController::TogglePhone);
}

void AGenesisPlayerController::ShowPhone(bool bShow)
{
	UGameViewportClient* Viewport = GetWorld()->GetGameViewport();
	if (!Viewport || bShow == bPhoneOpen || bMenuOpen) return;
	bPhoneOpen = bShow;
	if (UGenesisCitySubsystem* City = GetWorld()->GetSubsystem<UGenesisCitySubsystem>()) City->SetPhoneScreenOn(bShow);
	if (bShow)
	{
		// The world keeps running while you use the phone (as in real life).
		PhoneWidget = SNew(SGenesisPhone).Owner(this);
		Viewport->AddViewportWidgetContent(PhoneWidget.ToSharedRef(), 50);
		FInputModeGameAndUI Mode;
		Mode.SetWidgetToFocus(PhoneWidget);
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		Mode.SetHideCursorDuringCapture(false);
		SetInputMode(Mode);
		SetShowMouseCursor(true);
	}
	else
	{
		if (PhoneWidget) Viewport->RemoveViewportWidgetContent(PhoneWidget.ToSharedRef());
		PhoneWidget.Reset();
		SetInputMode(FInputModeGameOnly());
		SetShowMouseCursor(false);
	}
}

void AGenesisPlayerController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);
	if (const UGenesisInputSubsystem* Actions = GetGameInstance()->GetSubsystem<UGenesisInputSubsystem>())
	{
		Actions->ActivateContexts(this, Cast<AGenesisVehiclePawn>(InPawn) != nullptr);
	}
}

void AGenesisPlayerController::ShowMainMenu(bool bShow)
{
	UGameViewportClient* Viewport = GetWorld()->GetGameViewport();
	if (!Viewport || bShow == bMenuOpen) return;
	bMenuOpen = bShow;
	if (bShow)
	{
		MenuWidget = SNew(SGenesisMainMenu).Owner(this);
		Viewport->AddViewportWidgetContent(MenuWidget.ToSharedRef(), 100);
		FInputModeGameAndUI Mode;
		Mode.SetWidgetToFocus(MenuWidget);
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		SetInputMode(Mode);
		SetShowMouseCursor(true);
		SetPause(true);
	}
	else
	{
		if (MenuWidget) Viewport->RemoveViewportWidgetContent(MenuWidget.ToSharedRef());
		MenuWidget.Reset();
		SetInputMode(FInputModeGameOnly());
		SetShowMouseCursor(false);
		SetPause(false);
	}
}

void AGenesisPlayerController::SetStatusMessage(const FString& Message)
{
	StatusMessage = Message;
	StatusTime = FPlatformTime::Seconds();
}

FText AGenesisPlayerController::GetStatusMessage() const
{
	return FPlatformTime::Seconds() - StatusTime < 6.0 ? FText::FromString(StatusMessage) : FText::GetEmpty();
}

void AGenesisPlayerController::MenuContinue()
{
	ShowMainMenu(false);
}

void AGenesisPlayerController::MenuLoad()
{
	FString Error;
	UGenesisGameSubsystem* Game = GetGameInstance()->GetSubsystem<UGenesisGameSubsystem>();
	if (Game && Game->LoadGame(UGenesisSettings::Get()->DefaultSaveSlot, Error))
	{
		SetStatusMessage(TEXT("Spel geladen."));
		ShowMainMenu(false);
	}
	else
	{
		SetStatusMessage(Error);
	}
}

void AGenesisPlayerController::MenuSave()
{
	FString Error;
	UGenesisGameSubsystem* Game = GetGameInstance()->GetSubsystem<UGenesisGameSubsystem>();
	const bool bOk = Game && Game->SaveGame(UGenesisSettings::Get()->DefaultSaveSlot, Error);
	SetStatusMessage(bOk ? FString(TEXT("Spel opgeslagen.")) : Error);
}

void AGenesisPlayerController::MenuQuit()
{
	UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false);
}

void AGenesisPlayerController::QuickSave()
{
	MenuSave();
}

void AGenesisPlayerController::AutoSave()
{
	if (bMenuOpen) return;
	FString Error;
	if (UGenesisGameSubsystem* Game = GetGameInstance()->GetSubsystem<UGenesisGameSubsystem>())
	{
		Game->SaveGame(TEXT("Genesis_Autosave"), Error);
	}
}
