// STATUS: not compiled (see header).
#include "GenesisPhoneUI.h"

#include "GenesisCitySubsystem.h"
#include "GenesisGameSubsystem.h"
#include "GenesisPlayerController.h"
#include "GenesisTypes.h"
#include "GenesisWorldSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SUniformGridPanel.h"
#include "Widgets/Layout/SWidgetSwitcher.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "GenesisPhone"

namespace
{
const FLinearColor Ink(0.92f, 0.95f, 0.93f);
const FLinearColor Accent(0.36f, 0.78f, 0.52f);
const FLinearColor Road(0.42f, 0.45f, 0.48f);
const FLinearColor RouteColor(0.30f, 0.62f, 1.0f);
}

// ------------------------------------------------------------------ Map
void SGenesisMapWidget::Construct(const FArguments& InArgs)
{
	Owner = InArgs._Owner;
}

UGenesisCitySubsystem* SGenesisMapWidget::City() const
{
	const AGenesisPlayerController* PC = Owner.Get();
	return PC && PC->GetWorld() ? PC->GetWorld()->GetSubsystem<UGenesisCitySubsystem>() : nullptr;
}

int32 SGenesisMapWidget::OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Culling, FSlateWindowElementList& Out, int32 Layer,
	const FWidgetStyle& Style, bool bParentEnabled) const
{
	UGenesisCitySubsystem* C = City();
	genesis::CityRuntime* R = C ? C->GetRuntime() : nullptr;
	FSlateDrawElement::MakeBox(Out, Layer, Geometry.ToPaintGeometry(), FCoreStyle::Get().GetBrush("WhiteBrush"), ESlateDrawEffect::None,
		FLinearColor(0.06f, 0.08f, 0.09f, 0.95f));
	if (!R) return Layer;
	const FVector2D Size = Geometry.GetLocalSize();
	const genesis::WorldMap& Map = R->Map();
	// WorldMap::ToMap gives 0..1 with +Y up; Slate's Y grows downwards.
	auto ToLocal = [&](const genesis::Vec2& P)
	{
		const genesis::Vec2 M = Map.ToMap(P);
		return FVector2D(M.X * Size.X, (1.0 - M.Y) * Size.Y);
	};
	for (const genesis::NetEdge& E : R->Roads().Edges())
	{
		if (E.Reverse >= 0 && E.Reverse < int32(&E - R->Roads().Edges().data())) continue; // draw each street once
		TArray<FVector2D> Pts = {ToLocal(E.A), ToLocal(E.B)};
		FSlateDrawElement::MakeLines(Out, Layer + 1, Geometry.ToPaintGeometry(), Pts, ESlateDrawEffect::None, Road, true,
			E.Class == genesis::RoadClass::Boulevard ? 3.f : 1.5f);
	}
	const genesis::GpsRoute& Route = Map.Route();
	if (Route.bFound && Route.Polyline.size() > 1)
	{
		TArray<FVector2D> Pts;
		for (const genesis::Vec2& P : Route.Polyline) Pts.Add(ToLocal(P));
		FSlateDrawElement::MakeLines(Out, Layer + 2, Geometry.ToPaintGeometry(), Pts, ESlateDrawEffect::None, RouteColor, true, 3.f);
	}
	const FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle("Regular", 7);
	for (const genesis::MapLabel& L : Map.ZoneLabels())
	{
		const FVector2D P = ToLocal(L.Pos);
		FSlateDrawElement::MakeText(Out, Layer + 3, Geometry.ToPaintGeometry(FVector2f(120.f, 12.f), FSlateLayoutTransform(FVector2f(P - FVector2D(60.0, 6.0)))),
			GenesisConv::ToF(L.Text), Font, ESlateDrawEffect::None, Ink.CopyWithNewOpacity(0.7f));
	}
	if (const AGenesisPlayerController* PC = Owner.Get())
	{
		if (const APawn* Pawn = PC->GetPawn())
		{
			const FVector2D P = ToLocal(C->WorldToPlan(Pawn->GetActorLocation()));
			FSlateDrawElement::MakeBox(Out, Layer + 4, Geometry.ToPaintGeometry(FVector2f(8.f, 8.f), FSlateLayoutTransform(FVector2f(P - FVector2D(4.0, 4.0)))),
				FCoreStyle::Get().GetBrush("WhiteBrush"), ESlateDrawEffect::None, Accent);
		}
	}
	return Layer + 4;
}

FReply SGenesisMapWidget::OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
	UGenesisCitySubsystem* C = City();
	genesis::CityRuntime* R = C ? C->GetRuntime() : nullptr;
	if (!R) return FReply::Unhandled();
	const FVector2D L = Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition());
	const FVector2D Size = Geometry.GetLocalSize();
	const genesis::Vec2 Plan = R->Map().ToWorld({L.X / Size.X, 1.0 - L.Y / Size.Y});
	C->SetWaypointWorld(C->PlanToWorld(Plan));
	return FReply::Handled();
}

// ------------------------------------------------------------------ Phone
UGenesisCitySubsystem* SGenesisPhone::City() const
{
	const AGenesisPlayerController* PC = Owner.Get();
	return PC && PC->GetWorld() ? PC->GetWorld()->GetSubsystem<UGenesisCitySubsystem>() : nullptr;
}

TSharedRef<SWidget> SGenesisPhone::AppButton(const FText& Label, EApp App)
{
	return SNew(SButton).HAlign(HAlign_Center).ContentPadding(FMargin(6.f, 10.f)).OnClicked_Lambda([this, App]() { Open(App); return FReply::Handled(); })
		[ SNew(STextBlock).Text(Label).Font(FCoreStyle::GetDefaultFontStyle("Regular", 11)) ];
}

TSharedRef<SWidget> SGenesisPhone::Line(const FString& Text, bool bAccent)
{
	return SNew(STextBlock).Text(FText::FromString(Text)).AutoWrapText(true).Font(FCoreStyle::GetDefaultFontStyle("Regular", 10)).ColorAndOpacity(bAccent ? Accent : Ink);
}

TSharedRef<SWidget> SGenesisPhone::ActionLine(const FString& Text, const FText& Button, TFunction<FText()> Action)
{
	return SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[ Line(Text) ]
		+ SHorizontalBox::Slot().AutoWidth().Padding(4.f, 2.f)
		[
			SNew(SButton).OnClicked_Lambda([this, Action]() { Feedback = Action(); if (Feedback.IsEmpty()) Feedback = LOCTEXT("Done", "Gelukt"); Refresh(); return FReply::Handled(); })
			[ SNew(STextBlock).Text(Button).Font(FCoreStyle::GetDefaultFontStyle("Bold", 10)) ]
		];
}

void SGenesisPhone::Construct(const FArguments& InArgs)
{
	Owner = InArgs._Owner;
	ChildSlot
	.HAlign(HAlign_Right).VAlign(VAlign_Center).Padding(40.f)
	[
		SNew(SBox).WidthOverride(400.f).HeightOverride(720.f)
		[
			SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(FLinearColor(0.03f, 0.04f, 0.05f, 0.97f)).Padding(14.f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.f)
					[
						SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold", 12)).ColorAndOpacity(Ink).Text_Lambda([this]()
						{
							const AGenesisPlayerController* PC = Owner.Get();
							const UGenesisWorldSubsystem* W = PC && PC->GetWorld() ? PC->GetWorld()->GetSubsystem<UGenesisWorldSubsystem>() : nullptr;
							return W ? W->GetClockText() : FText::GetEmpty();
						})
					]
					+ SHorizontalBox::Slot().AutoWidth()
					[
						SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Regular", 11)).ColorAndOpacity(Ink).Text_Lambda([this]()
						{
							UGenesisCitySubsystem* C = City();
							genesis::CityRuntime* R = C ? C->GetRuntime() : nullptr;
							return R ? FText::FromString(FString::Printf(TEXT("%d%%  %d nieuw"), FMath::RoundToInt(R->GetPhone().Battery * 100.0), R->GetPhone().Unread()))
							         : FText::GetEmpty();
						})
					]
				]
				+ SVerticalBox::Slot().FillHeight(1.f).Padding(0.f, 10.f)
				[
					SAssignNew(Switcher, SWidgetSwitcher)
					+ SWidgetSwitcher::Slot()
					[
						SNew(SUniformGridPanel).SlotPadding(FMargin(4.f))
						+ SUniformGridPanel::Slot(0, 0)[ AppButton(LOCTEXT("Map", "Kaart"), EApp::Map) ]
						+ SUniformGridPanel::Slot(1, 0)[ AppButton(LOCTEXT("Search", "Zoeken"), EApp::Search) ]
						+ SUniformGridPanel::Slot(2, 0)[ AppButton(LOCTEXT("Bank", "Bank"), EApp::Bank) ]
						+ SUniformGridPanel::Slot(0, 1)[ AppButton(LOCTEXT("Msg", "Berichten"), EApp::Messages) ]
						+ SUniformGridPanel::Slot(1, 1)[ AppButton(LOCTEXT("Jobs", "Werk"), EApp::Jobs) ]
						+ SUniformGridPanel::Slot(2, 1)[ AppButton(LOCTEXT("Dealer", "Auto's"), EApp::Dealer) ]
						+ SUniformGridPanel::Slot(0, 2)[ AppButton(LOCTEXT("Property", "Wonen"), EApp::Property) ]
						+ SUniformGridPanel::Slot(1, 2)[ AppButton(LOCTEXT("Transit", "OV"), EApp::Transit) ]
					]
					+ SWidgetSwitcher::Slot()[ SNew(SGenesisMapWidget).Owner(Owner) ]
					+ SWidgetSwitcher::Slot()
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(SEditableTextBox).HintText(LOCTEXT("SearchHint", "Winkel, hotel, adres...")).OnTextCommitted_Lambda([this](const FText& T, ETextCommit::Type)
							{
								SearchText = T.ToString();
								Refresh();
							})
						]
						+ SVerticalBox::Slot().FillHeight(1.f)[ SNew(SScrollBox) + SScrollBox::Slot()[ SAssignNew(ListBox, SVerticalBox) ] ]
					]
				]
				+ SVerticalBox::Slot().AutoHeight()[ SNew(STextBlock).Text_Lambda([this]() { return Feedback; }).ColorAndOpacity(Accent).AutoWrapText(true) ]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 6.f, 0.f, 0.f)
				[
					SNew(SButton).OnClicked_Lambda([this]() { Open(EApp::Home); return FReply::Handled(); })[ SNew(STextBlock).Text(LOCTEXT("Home", "Start")) ]
				]
			]
		]
	];
}

void SGenesisPhone::Open(EApp App)
{
	Current = App;
	Feedback = FText::GetEmpty();
	// Slot 0 home, 1 map, 2 list (search box shown only for the search app; lists share the slot).
	Switcher->SetActiveWidgetIndex(App == EApp::Home ? 0 : App == EApp::Map ? 1 : 2);
	if (App == EApp::Jobs)
		if (UGenesisCitySubsystem* C = City()) C->RefreshJobs();
	Refresh();
}

void SGenesisPhone::Refresh()
{
	if (!ListBox.IsValid()) return;
	ListBox->ClearChildren();
	UGenesisCitySubsystem* C = City();
	genesis::CityRuntime* R = C ? C->GetRuntime() : nullptr;
	const AGenesisPlayerController* PC = Owner.Get();
	UGenesisGameSubsystem* Game = PC ? PC->GetGameInstance()->GetSubsystem<UGenesisGameSubsystem>() : nullptr;
	if (!R || !Game) return;
	auto Add = [this](TSharedRef<SWidget> W) { ListBox->AddSlot().AutoHeight().Padding(0.f, 3.f)[W]; };
	switch (Current)
	{
	case EApp::Search:
		for (const genesis::Poi* P : R->Directory().Search(GenesisConv::ToStd(SearchText)))
		{
			const genesis::Vec2 Target = P->Entrance;
			Add(ActionLine(GenesisConv::ToF(P->Name + ", " + P->Address()), LOCTEXT("Route", "Route"), [C, Target]() { C->SetWaypointWorld(C->PlanToWorld(Target)); return FText::GetEmpty(); }));
			if (ListBox->NumSlots() > 40) break;
		}
		break;
	case EApp::Bank:
		for (const std::string& L : genesis::Phone::BankLines(Game->GetWallet(), 24)) Add(Line(GenesisConv::ToF(L)));
		break;
	case EApp::Messages:
		for (auto It = R->GetPhone().Inbox().rbegin(); It != R->GetPhone().Inbox().rend(); ++It)
			Add(Line(GenesisConv::ToF(It->From + ": " + It->Text), !It->bRead));
		R->GetPhone().MarkAllRead();
		break;
	case EApp::Jobs:
		if (const genesis::Mission* A = R->Missions().Active())
			Add(ActionLine(TEXT("Bezig: ") + GenesisConv::ToF(A->Title), LOCTEXT("Stop", "Stoppen"), [C]() { C->AbandonMission(); return FText::GetEmpty(); }));
		for (const genesis::Mission* M : R->OpenOffers())
		{
			const int32 Id = int32(M->Id);
			Add(ActionLine(GenesisConv::ToF(M->Title + "  " + genesis::FormatVc(M->Reward)), LOCTEXT("Accept", "Aannemen"), [C, Id]() { return C->AcceptMission(Id); }));
		}
		break;
	case EApp::Dealer:
		for (const genesis::VehicleSpec& S : genesis::StandardFleet())
		{
			const FString Id = GenesisConv::ToF(S.Id);
			Add(ActionLine(GenesisConv::ToF(S.Name + "  " + genesis::FormatVc(S.PriceCents)), LOCTEXT("Buy", "Kopen"), [C, Id]() { return C->BuyVehicle(Id); }));
		}
		for (const genesis::OwnedVehicle& V : R->Vehicles().Vehicles()) Add(Line(TEXT("In bezit: ") + GenesisConv::ToF(V.Plate + " " + V.VehicleId), true));
		break;
	case EApp::Property:
	{
		int32 Shown = 0;
		for (const genesis::PropertyListing* L : R->Property().Affordable(Game->GetWallet().GetBalance()))
		{
			const FString Id = GenesisConv::ToF(L->Id);
			Add(ActionLine(GenesisConv::ToF(L->Title + ", " + L->Address + "  " + genesis::FormatVc(L->Price)), LOCTEXT("BuyHome", "Kopen"),
				[C, Id]() { return C->BuyProperty(Id); }));
			if (++Shown >= 30) break;
		}
		if (Shown == 0)
		{
			genesis::Cents Cheapest = 0;
			for (const genesis::PropertyListing& L : R->Property().Listings())
				if (Cheapest == 0 || L.Price < Cheapest) Cheapest = L.Price;
			Add(Line(TEXT("Nog geen woning binnen je budget. De goedkoopste kost ") + GenesisConv::ToF(genesis::FormatVc(Cheapest))));
		}
		break;
	}
	case EApp::Transit:
	{
		const UGenesisWorldSubsystem* W = PC->GetWorld()->GetSubsystem<UGenesisWorldSubsystem>();
		genesis::DepartureBoard All;
		All.Rows = 18;
		for (genesis::TransitMode M : {genesis::TransitMode::Rail, genesis::TransitMode::Metro, genesis::TransitMode::Tram, genesis::TransitMode::Bus})
		{
			All.Mode = M;
			All.Rows = 5;
			Add(Line(UTF8_TO_TCHAR(genesis::TransitModeName(M)), true));
			for (const std::string& Row : genesis::StationLayout::BoardRows(R->Transit(), "MBC", All, std::fmod(W->GetClock().GetLocalSeconds(), 86400.0)))
				Add(Line(GenesisConv::ToF(Row)));
		}
		break;
	}
	default:
		break;
	}
}

#undef LOCTEXT_NAMESPACE
