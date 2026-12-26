// Smartphone (Slate, no UMG assets): map with GPS route, destination search, bank, messages,
// jobs, car dealer, property market and public transport departures; plus the city map widget.
//
// STATUS: written against the UE 5.7 Slate API but NOT compiled or run. Every number and text it
// shows comes from genesis::CityRuntime (tested in GenesisCore).
#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SLeafWidget.h"

class AGenesisPlayerController;
class SWidgetSwitcher;
class SVerticalBox;
class UGenesisCitySubsystem;

/** Draws the street network, the GPS route, the player and street labels in map space. */
class SGenesisMapWidget : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SGenesisMapWidget) {}
	SLATE_ARGUMENT(TWeakObjectPtr<AGenesisPlayerController>, Owner)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Culling, FSlateWindowElementList& Out, int32 Layer,
		const FWidgetStyle& Style, bool bParentEnabled) const override;
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(360.0, 360.0); }
	/** Click on the map sets a waypoint there. */
	virtual FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;

private:
	UGenesisCitySubsystem* City() const;
	TWeakObjectPtr<AGenesisPlayerController> Owner;
};

class SGenesisPhone : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SGenesisPhone) {}
	SLATE_ARGUMENT(TWeakObjectPtr<AGenesisPlayerController>, Owner)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	/** Rebuilds the lists of the current app (called when the app opens and after actions). */
	void Refresh();

private:
	enum class EApp : int32 { Home, Map, Search, Bank, Messages, Jobs, Dealer, Property, Transit };
	void Open(EApp App);
	TSharedRef<SWidget> AppButton(const FText& Label, EApp App);
	TSharedRef<SWidget> Line(const FString& Text, bool bAccent = false);
	TSharedRef<SWidget> ActionLine(const FString& Text, const FText& Button, TFunction<FText()> Action);
	UGenesisCitySubsystem* City() const;

	TWeakObjectPtr<AGenesisPlayerController> Owner;
	TSharedPtr<SWidgetSwitcher> Switcher;
	TSharedPtr<SVerticalBox> ListBox;
	FText Feedback;
	FString SearchText;
	EApp Current = EApp::Home;
};
