// Main menu and HUD built in Slate (C++), so they work without UMG assets.
#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

class AGenesisPlayerController;

class SGenesisMainMenu : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SGenesisMainMenu) {}
	SLATE_ARGUMENT(TWeakObjectPtr<AGenesisPlayerController>, Owner)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	TSharedRef<SWidget> MakeButton(const FText& Label, TFunction<void()> Action);
	TWeakObjectPtr<AGenesisPlayerController> Owner;
};

class SGenesisHud : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SGenesisHud) {}
	SLATE_ARGUMENT(TWeakObjectPtr<AGenesisPlayerController>, Owner)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	FText GetClock() const;
	FText GetWeather() const;
	FText GetMoney() const;
	FText GetVitals() const;
	FText GetVehicle() const;
	FText GetPrompt() const;
	FText GetStatus() const;
	FText GetCityLine() const;     // street name, wanted stars
	FText GetObjective() const;    // active mission objective and GPS instruction
	FText GetFeed() const;         // fines, mission results, police
	FText GetDashboardLine() const; // fuel, range, indicators, surface
	EVisibility GetVehicleVisibility() const;
	TWeakObjectPtr<AGenesisPlayerController> Owner;
};
