#include "GenesisUI.h"

#include "GenesisCharacter.h"
#include "GenesisCitySubsystem.h"
#include "GenesisVehicleSystemsComponent.h"
#include "GenesisGameSubsystem.h"
#include "GenesisGraphicsSubsystem.h"
#include "GenesisPlayerController.h"
#include "GenesisVehiclePawn.h"
#include "GenesisWorldSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "GenesisUI"

namespace
{
const FLinearColor Ink(0.92f, 0.95f, 0.93f);
const FLinearColor Accent(0.36f, 0.78f, 0.52f); // GreenIsland green
}

// ------------------------------------------------------------------ Main menu
TSharedRef<SWidget> SGenesisMainMenu::MakeButton(const FText& Label, TFunction<void()> Action)
{
	return SNew(SBox).WidthOverride(360.f).Padding(FMargin(0.f, 4.f))
	[
		SNew(SButton)
		.HAlign(HAlign_Center)
		.ContentPadding(FMargin(12.f, 8.f))
		.OnClicked_Lambda([Action]() { Action(); return FReply::Handled(); })
		[
			SNew(STextBlock).Text(Label).Font(FCoreStyle::GetDefaultFontStyle("Regular", 16))
		]
	];
}

void SGenesisMainMenu::Construct(const FArguments& InArgs)
{
	Owner = InArgs._Owner;
	TWeakObjectPtr<AGenesisPlayerController> PCW = Owner;

	TSharedRef<SHorizontalBox> Quality = SNew(SHorizontalBox);
	const TCHAR* Names[] = {TEXT("Laag"), TEXT("Gemiddeld"), TEXT("Hoog"), TEXT("Ultra"), TEXT("Filmisch")};
	for (int32 I = 0; I < 5; ++I)
	{
		const FString TierName = Names[I];
		Quality->AddSlot().AutoWidth().Padding(3.f)
		[
			SNew(SButton)
			.OnClicked_Lambda([PCW, I, TierName]() {
				if (AGenesisPlayerController* PC = PCW.Get())
				{
					if (UGenesisGraphicsSubsystem* G = PC->GetGameInstance()->GetSubsystem<UGenesisGraphicsSubsystem>())
					{
						G->ApplyQuality(EGenesisQuality(I));
						FString Msg = FString::Printf(TEXT("Grafische kwaliteit: %s"), *TierName);
						for (const FString& F : G->GetFallbacks()) Msg += TEXT("\n- ") + F;
						PC->SetStatusMessage(Msg);
					}
				}
				return FReply::Handled();
			})
			[
				SNew(STextBlock).Text(FText::FromString(TierName))
			]
		];
	}

	ChildSlot
	[
		SNew(SBorder)
		.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
		.BorderBackgroundColor(FLinearColor(0.01f, 0.03f, 0.02f, 0.82f))
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, 4.f)
			[
				SNew(STextBlock).Text(LOCTEXT("Title", "METROPOLIS: BEYOND LIMITS")).Font(FCoreStyle::GetDefaultFontStyle("Bold", 40)).ColorAndOpacity(Ink)
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, 28.f)
			[
				SNew(STextBlock).Text(LOCTEXT("Sub", "GreenIsland  ·  Munkbay Centraal")).Font(FCoreStyle::GetDefaultFontStyle("Regular", 18)).ColorAndOpacity(Accent)
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
			[ MakeButton(LOCTEXT("Play", "Spelen"), [PCW]() { if (PCW.IsValid()) PCW->MenuContinue(); }) ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
			[ MakeButton(LOCTEXT("Load", "Opgeslagen spel laden"), [PCW]() { if (PCW.IsValid()) PCW->MenuLoad(); }) ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
			[ MakeButton(LOCTEXT("Save", "Spel opslaan"), [PCW]() { if (PCW.IsValid()) PCW->MenuSave(); }) ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 18.f, 0.f, 4.f)
			[
				SNew(STextBlock).Text(LOCTEXT("Gfx", "Grafische kwaliteit")).ColorAndOpacity(Ink)
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
			[ Quality ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 18.f, 0.f, 0.f)
			[ MakeButton(LOCTEXT("Quit", "Afsluiten"), [PCW]() { if (PCW.IsValid()) PCW->MenuQuit(); }) ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 16.f, 0.f, 0.f)
			[
				SNew(STextBlock)
				.Text_Lambda([PCW]() { return PCW.IsValid() ? PCW->GetStatusMessage() : FText::GetEmpty(); })
				.ColorAndOpacity(Accent)
				.Justification(ETextJustify::Center)
			]
		]
	];
}

// ------------------------------------------------------------------ HUD
void SGenesisHud::Construct(const FArguments& InArgs)
{
	Owner = InArgs._Owner;
	const FSlateFontInfo Small = FCoreStyle::GetDefaultFontStyle("Regular", 13);
	const FSlateFontInfo Big = FCoreStyle::GetDefaultFontStyle("Bold", 30);

	ChildSlot
	[
		SNew(SOverlay)
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(24.f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)[ SNew(STextBlock).Text(this, &SGenesisHud::GetClock).Font(FCoreStyle::GetDefaultFontStyle("Bold", 18)).ColorAndOpacity(Ink).ShadowOffset(FVector2D(1, 1)) ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)[ SNew(STextBlock).Text(this, &SGenesisHud::GetWeather).Font(Small).ColorAndOpacity(Ink).ShadowOffset(FVector2D(1, 1)) ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)[ SNew(STextBlock).Text(this, &SGenesisHud::GetMoney).Font(Small).ColorAndOpacity(Accent).ShadowOffset(FVector2D(1, 1)) ]
		]
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(24.f)
		[
			SNew(STextBlock).Text(this, &SGenesisHud::GetVitals).Font(Small).ColorAndOpacity(Ink).ShadowOffset(FVector2D(1, 1))
		]
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(32.f)
		[
			SNew(SVerticalBox).Visibility(this, &SGenesisHud::GetVehicleVisibility)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)[ SNew(STextBlock).Text(this, &SGenesisHud::GetVehicle).Font(Big).ColorAndOpacity(Ink).ShadowOffset(FVector2D(2, 2)) ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)[ SNew(STextBlock).Text(this, &SGenesisHud::GetDashboardLine).Font(Small).ColorAndOpacity(Ink).ShadowOffset(FVector2D(1, 1)) ]
		]
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(24.f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[ SNew(STextBlock).Text(this, &SGenesisHud::GetCityLine).Font(FCoreStyle::GetDefaultFontStyle("Bold", 15)).ColorAndOpacity(Ink).ShadowOffset(FVector2D(1, 1)) ]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f)[ SNew(STextBlock).Text(this, &SGenesisHud::GetObjective).Font(Small).ColorAndOpacity(Accent).ShadowOffset(FVector2D(1, 1)) ]
			+ SVerticalBox::Slot().AutoHeight()[ SNew(STextBlock).Text(this, &SGenesisHud::GetFeed).Font(Small).ColorAndOpacity(Ink).ShadowOffset(FVector2D(1, 1)) ]
		]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(0.f, 120.f, 0.f, 0.f)
		[
			SNew(STextBlock).Text(this, &SGenesisHud::GetPrompt).Font(Small).ColorAndOpacity(Ink).ShadowOffset(FVector2D(1, 1))
		]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(24.f)
		[
			SNew(STextBlock).Text(this, &SGenesisHud::GetStatus).Font(Small).ColorAndOpacity(Accent).ShadowOffset(FVector2D(1, 1))
		]
	];
}

FText SGenesisHud::GetClock() const
{
	const AGenesisPlayerController* PC = Owner.Get();
	const UGenesisWorldSubsystem* W = PC && PC->GetWorld() ? PC->GetWorld()->GetSubsystem<UGenesisWorldSubsystem>() : nullptr;
	return W ? W->GetClockText() : FText::GetEmpty();
}

FText SGenesisHud::GetWeather() const
{
	const AGenesisPlayerController* PC = Owner.Get();
	const UGenesisWorldSubsystem* W = PC && PC->GetWorld() ? PC->GetWorld()->GetSubsystem<UGenesisWorldSubsystem>() : nullptr;
	return W ? W->GetWeatherText() : FText::GetEmpty();
}

FText SGenesisHud::GetMoney() const
{
	const AGenesisPlayerController* PC = Owner.Get();
	const UGenesisGameSubsystem* G = PC ? PC->GetGameInstance()->GetSubsystem<UGenesisGameSubsystem>() : nullptr;
	return G ? G->GetMoneyText() : FText::GetEmpty();
}

FText SGenesisHud::GetVitals() const
{
	const AGenesisPlayerController* PC = Owner.Get();
	const AGenesisCharacter* C = PC ? Cast<AGenesisCharacter>(PC->GetPawn()) : nullptr;
	if (!C) return FText::GetEmpty();
	return FText::FromString(FString::Printf(TEXT("Gezondheid %3.0f   Uithouding %3.0f"), C->Health, C->Stamina));
}

FText SGenesisHud::GetVehicle() const
{
	const AGenesisPlayerController* PC = Owner.Get();
	const AGenesisVehiclePawn* V = PC ? Cast<AGenesisVehiclePawn>(PC->GetPawn()) : nullptr;
	if (!V) return FText::GetEmpty();
	if (const UGenesisVehicleSystemsComponent* S = V->GetSystems())
	{
		const FGenesisDashboard D = S->GetDashboard();
		return FText::FromString(FString::Printf(TEXT("%3d km/u   %s   %4d tpm"), D.SpeedKmh, *D.Gear, D.Rpm));
	}
	const int32 Gear = V->GetGear();
	const FString GearText = Gear < 0 ? TEXT("R") : Gear == 0 ? TEXT("N") : FString::FromInt(Gear);
	return FText::FromString(FString::Printf(TEXT("%3.0f km/u   %s   %4.0f tpm"), V->GetSpeedKmh(), *GearText, V->GetEngineRpm()));
}

EVisibility SGenesisHud::GetVehicleVisibility() const
{
	const AGenesisPlayerController* PC = Owner.Get();
	return PC && Cast<AGenesisVehiclePawn>(PC->GetPawn()) ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
}

FText SGenesisHud::GetPrompt() const
{
	const AGenesisPlayerController* PC = Owner.Get();
	const AGenesisCharacter* C = PC ? Cast<AGenesisCharacter>(PC->GetPawn()) : nullptr;
	return C ? C->GetFocusText() : FText::GetEmpty();
}

FText SGenesisHud::GetStatus() const
{
	const AGenesisPlayerController* PC = Owner.Get();
	return PC && !PC->IsMainMenuOpen() ? PC->GetStatusMessage() : FText::GetEmpty();
}

FText SGenesisHud::GetDashboardLine() const
{
	const AGenesisPlayerController* PC = Owner.Get();
	const AGenesisVehiclePawn* V = PC ? Cast<AGenesisVehiclePawn>(PC->GetPawn()) : nullptr;
	const UGenesisVehicleSystemsComponent* S = V ? V->GetSystems() : nullptr;
	if (!S) return FText::GetEmpty();
	const FGenesisDashboard D = S->GetDashboard();
	FString Line = FString::Printf(TEXT("%s %3.0f%%  bereik %s  |  %s"), D.bElectric ? TEXT("Accu") : TEXT("Brandstof"), D.Fuel * 100.f, *D.Range, *D.Surface);
	if (D.bLeft) Line = TEXT("<-  ") + Line;
	if (D.bRight) Line += TEXT("  ->");
	if (D.bHeadlights) Line += D.bHighBeam ? TEXT("  [grootlicht]") : TEXT("  [licht]");
	if (D.bFog) Line += TEXT("  [mist]");
	if (D.bCheckEngine) Line += TEXT("  [motorstoring]");
	if (D.bLowFuel) Line += TEXT("  [tanken]");
	return FText::FromString(Line);
}

FText SGenesisHud::GetCityLine() const
{
	const AGenesisPlayerController* PC = Owner.Get();
	const UGenesisCitySubsystem* C = PC && PC->GetWorld() ? PC->GetWorld()->GetSubsystem<UGenesisCitySubsystem>() : nullptr;
	if (!C || !C->IsReady()) return FText::GetEmpty();
	FString Line = C->GetLocationText().ToString();
	const int32 Stars = C->GetWantedStars();
	if (Stars > 0)
	{
		Line += TEXT("   ");
		for (int32 I = 0; I < 5; ++I) Line += I < Stars ? TEXT("*") : TEXT("-");
	}
	return FText::FromString(Line);
}

FText SGenesisHud::GetObjective() const
{
	const AGenesisPlayerController* PC = Owner.Get();
	const UGenesisCitySubsystem* C = PC && PC->GetWorld() ? PC->GetWorld()->GetSubsystem<UGenesisCitySubsystem>() : nullptr;
	if (!C) return FText::GetEmpty();
	const FText O = C->GetObjectiveText(), G = C->GetGpsInstruction();
	if (O.IsEmpty()) return G;
	return G.IsEmpty() ? O : FText::FromString(O.ToString() + TEXT("\n") + G.ToString());
}

FText SGenesisHud::GetFeed() const
{
	const AGenesisPlayerController* PC = Owner.Get();
	const UGenesisCitySubsystem* C = PC && PC->GetWorld() ? PC->GetWorld()->GetSubsystem<UGenesisCitySubsystem>() : nullptr;
	if (!C) return FText::GetEmpty();
	FString Lines;
	for (const FGenesisNotification& N : C->GetRecentNotifications(8.f)) Lines += N.Text.ToString() + TEXT("\n");
	return FText::FromString(Lines);
}

#undef LOCTEXT_NAMESPACE
