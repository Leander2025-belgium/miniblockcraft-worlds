// STATUS: not compiled (see header).
#include "GenesisCitySubsystem.h"

#include "GenesisDistrictBuilder.h"
#include "GenesisGameSubsystem.h"
#include "GenesisSettings.h"
#include "GenesisTypes.h"
#include "GenesisVehiclePawn.h"
#include "GenesisWorldSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"

namespace
{
FText TxText(genesis::TxResult R)
{
	switch (R)
	{
	case genesis::TxResult::Ok: return FText::GetEmpty();
	case genesis::TxResult::InsufficientFunds: return FText::FromString(TEXT("Onvoldoende saldo"));
	case genesis::TxResult::InvalidAmount: return FText::FromString(TEXT("Ongeldig bedrag"));
	case genesis::TxResult::AlreadyOwned: return FText::FromString(TEXT("Al in je bezit"));
	case genesis::TxResult::NotOwned: return FText::FromString(TEXT("Niet in je bezit"));
	}
	return FText::GetEmpty();
}
} // namespace

void UGenesisCitySubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Collection.InitializeDependency<UGenesisWorldSubsystem>();
	Super::Initialize(Collection);
	const UGenesisSettings* S = UGenesisSettings::Get();
	// Only the city level runs the city (menus and test maps stay light).
	const FString MapName = UGameplayStatics::GetCurrentLevelName(GetWorld(), true);
	if (!S->CityMapName.IsEmpty() && !MapName.Contains(S->CityMapName))
	{
		ValidationReport = FString::Printf(TEXT("Geen stad in level %s"), *MapName);
		return;
	}
	genesis::CityRuntimeSettings C;
	C.Seed = uint64(S->WorldSeed);
	C.Vehicles = S->TrafficVehicles;
	C.Pedestrians = S->TrafficPedestrians;
	C.HollowFloors = S->InteriorFloors;
	const double Start = FPlatformTime::Seconds();
	Runtime = MakeUnique<genesis::CityRuntime>(C);
	const std::string Error = Runtime->Validate();
	ValidationReport = Error.empty() ? FString::Printf(TEXT("Stad gegenereerd in %.1f s"), FPlatformTime::Seconds() - Start)
	                                 : GenesisConv::ToF(Error);
	if (!Error.empty())
	{
		UE_LOG(LogTemp, Error, TEXT("Genesis city invalid: %s"), *ValidationReport);
		Runtime.Reset();
	}
}

void UGenesisCitySubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	// The district builder's location is the plan origin of everything it placed.
	for (TActorIterator<AGenesisDistrictBuilder> It(&InWorld); It; ++It)
	{
		CityOrigin = It->GetActorLocation();
		break;
	}
}

void UGenesisCitySubsystem::Deinitialize()
{
	Runtime.Reset();
	Super::Deinitialize();
}

bool UGenesisCitySubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UGenesisCitySubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UGenesisCitySubsystem, STATGROUP_Tickables);
}

FVector UGenesisCitySubsystem::PlanToWorld(const genesis::Vec2& P, double UpM) const
{
	return GenesisConv::DistrictToWorld(P.X, P.Y, UpM, CityOrigin);
}

genesis::Vec2 UGenesisCitySubsystem::WorldToPlan(const FVector& W) const
{
	const FVector L = W - CityOrigin;
	return {L.Y / 100.0, L.X / 100.0};
}

genesis::PlayerFrame UGenesisCitySubsystem::SamplePlayer(float DeltaTime)
{
	genesis::PlayerFrame F;
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!Pawn) return F;
	const FVector Loc = Pawn->GetActorLocation();
	F.Position = WorldToPlan(Loc);
	const FVector Vel = Pawn->GetVelocity();
	F.Velocity = {Vel.Y / 100.0, Vel.X / 100.0};
	if (const AGenesisVehiclePawn* Car = Cast<AGenesisVehiclePawn>(Pawn))
	{
		F.bInVehicle = true;
		F.VehicleCondition = Car->GetCondition();
	}
	F.bPhoneScreenOn = bPhoneOn;
	F.bCollidedWithVehicle = bHitVehicleThisFrame;
	F.bCollidedWithPedestrian = bHitPedestrianThisFrame;
	F.bRanRedLight = bRedLightThisFrame;
	bHitVehicleThisFrame = bHitPedestrianThisFrame = bRedLightThisFrame = false;
	LastPlayerLocation = Loc;
	bHaveLastLocation = true;
	return F;
}

void UGenesisCitySubsystem::Tick(float DeltaTime)
{
	RealTime += DeltaTime;
	if (!Runtime.IsValid() || DeltaTime <= 0.f) return;
	UGenesisWorldSubsystem* WorldSys = GetWorld()->GetSubsystem<UGenesisWorldSubsystem>();
	UGenesisGameSubsystem* Game = GetWorld()->GetGameInstance() ? GetWorld()->GetGameInstance()->GetSubsystem<UGenesisGameSubsystem>() : nullptr;
	if (!WorldSys || !Game) return;

	genesis::TrafficConditions C;
	C.SpeedFactor = WorldSys->GetEffects().TrafficSpeedFactor;
	C.HeadwayFactor = WorldSys->GetEffects().FollowingDistanceFactor;
	C.PedestrianDensity = WorldSys->GetEffects().PedestrianDensity;

	const genesis::PlayerFrame F = SamplePlayer(DeltaTime);
	// Long frames (hitches, loading) are split so the traffic model stays stable.
	const double Dt = FMath::Min(double(DeltaTime), 0.25);
	const genesis::RuntimeEvents Ev = Runtime->Tick(Dt, F, Game->GetWallet(), WorldSys->GetClock().GetLocalSeconds(), C,
		WorldSys->GetClock().GetTimeScale());
	for (const std::string& N : Ev.Notifications) Notify(GenesisConv::ToF(N));
	if (Ev.Pursuit.bBusted) TeleportPlayer(Ev.Pursuit.ReleasedAt);
}

void UGenesisCitySubsystem::TeleportPlayer(const genesis::Vec2& P)
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!Pawn) return;
	if (AGenesisVehiclePawn* Car = Cast<AGenesisVehiclePawn>(Pawn))
	{
		Car->ExitVehicle();
		Pawn = PC->GetPawn();
	}
	if (Pawn) Pawn->TeleportTo(PlanToWorld(P, 1.0), Pawn->GetActorRotation());
}

void UGenesisCitySubsystem::Notify(const FString& Text)
{
	FGenesisNotification N;
	N.Text = FText::FromString(Text);
	N.RealTimeSeconds = float(RealTime);
	Feed.Add(N);
	if (Feed.Num() > 32) Feed.RemoveAt(0, Feed.Num() - 32);
}

TArray<FGenesisNotification> UGenesisCitySubsystem::GetRecentNotifications(float MaxAgeSeconds) const
{
	TArray<FGenesisNotification> Out;
	for (const FGenesisNotification& N : Feed)
		if (RealTime - N.RealTimeSeconds <= MaxAgeSeconds) Out.Add(N);
	return Out;
}

int32 UGenesisCitySubsystem::GetWantedStars() const
{
	return Runtime.IsValid() ? Runtime->Wanted().Stars() : 0;
}

FText UGenesisCitySubsystem::GetObjectiveText() const
{
	if (!Runtime.IsValid()) return FText::GetEmpty();
	const genesis::Mission* M = Runtime->Missions().Active();
	if (!M || M->Current >= M->Objectives.size()) return FText::GetEmpty();
	FString T = GenesisConv::ToF(M->Objectives[M->Current].Text);
	if (M->TimeLimitS > 0.0)
		T += FString::Printf(TEXT("  (%d:%02d)"), int32(FMath::Max(0.0, M->TimeLimitS - M->ElapsedS)) / 60,
			int32(FMath::Max(0.0, M->TimeLimitS - M->ElapsedS)) % 60);
	return FText::FromString(T);
}

FText UGenesisCitySubsystem::GetGpsInstruction() const
{
	if (!Runtime.IsValid() || !bHaveLastLocation) return FText::GetEmpty();
	const genesis::GpsRoute& R = Runtime->Map().Route();
	if (!R.bFound || R.Steps.empty()) return FText::GetEmpty();
	// The next manoeuvre ahead of the player: the first step further along than the closest route point.
	const genesis::Vec2 P = WorldToPlan(LastPlayerLocation);
	double Along = 0.0, Best = TNumericLimits<double>::Max(), Acc = 0.0;
	for (size_t I = 0; I < R.Polyline.size(); ++I)
	{
		if (I > 0) Acc += FMath::Sqrt(FMath::Square(R.Polyline[I].X - R.Polyline[I - 1].X) + FMath::Square(R.Polyline[I].Y - R.Polyline[I - 1].Y));
		const double D = FMath::Square(R.Polyline[I].X - P.X) + FMath::Square(R.Polyline[I].Y - P.Y);
		if (D < Best)
		{
			Best = D;
			Along = Acc;
		}
	}
	for (const genesis::GpsStep& S : R.Steps)
		if (S.AtDistanceM >= Along - 5.0)
		{
			const int32 Metres = FMath::RoundToInt((S.AtDistanceM - Along) / 10.0) * 10;
			return FText::FromString(FString::Printf(TEXT("%d m: %s"), FMath::Max(0, Metres), *GenesisConv::ToF(S.Text)));
		}
	return FText::GetEmpty();
}

FText UGenesisCitySubsystem::GetLocationText() const
{
	if (!Runtime.IsValid() || !bHaveLastLocation) return FText::GetEmpty();
	const genesis::RoadNetwork& Net = Runtime->Roads();
	const int32_t E = Net.NearestEdge(WorldToPlan(LastPlayerLocation));
	if (E < 0) return FText::GetEmpty();
	const int32_t Street = Net.Edges()[size_t(E)].Street;
	return Street >= 0 ? FText::FromString(GenesisConv::ToF(Net.StreetNames()[size_t(Street)])) : FText::GetEmpty();
}

void UGenesisCitySubsystem::RefreshJobs()
{
	if (Runtime.IsValid() && bHaveLastLocation) Runtime->RefreshJobOffers(WorldToPlan(LastPlayerLocation));
}

FText UGenesisCitySubsystem::AcceptMission(int32 MissionId)
{
	if (!Runtime.IsValid()) return FText::FromString(TEXT("Stad niet geladen"));
	genesis::PlayerSnapshot S;
	S.Position = bHaveLastLocation ? WorldToPlan(LastPlayerLocation) : genesis::Vec2{};
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	S.bInVehicle = PC && Cast<AGenesisVehiclePawn>(PC->GetPawn()) != nullptr;
	S.WantedStars = Runtime->Wanted().Stars();
	if (!Runtime->Missions().Accept(uint32(MissionId), S))
	{
		const genesis::Mission* M = Runtime->Missions().Find(uint32(MissionId));
		if (M && M->bNeedsVehicle && !S.bInVehicle) return FText::FromString(TEXT("Hiervoor heb je een voertuig nodig"));
		return FText::FromString(TEXT("Opdracht kan nu niet worden aangenomen"));
	}
	return FText::GetEmpty();
}

void UGenesisCitySubsystem::AbandonMission()
{
	if (!Runtime.IsValid()) return;
	if (const genesis::Mission* M = Runtime->Missions().Active()) Runtime->Missions().Abandon(M->Id);
	Runtime->Map().ClearWaypoint();
}

FText UGenesisCitySubsystem::BuyVehicle(const FString& SpecId)
{
	UGenesisGameSubsystem* Game = GetWorld()->GetGameInstance()->GetSubsystem<UGenesisGameSubsystem>();
	if (!Runtime.IsValid() || !Game) return FText::FromString(TEXT("Stad niet geladen"));
	const genesis::VehicleSpec* Spec = genesis::FindVehicle(GenesisConv::ToStd(SpecId));
	const genesis::Poi* Dealer = Runtime->Directory().Nearest(genesis::PoiKind::Dealership, WorldToPlan(LastPlayerLocation));
	if (!Spec || !Dealer) return FText::FromString(TEXT("Onbekend model of geen dealer"));
	const UGenesisWorldSubsystem* WorldSys = GetWorld()->GetSubsystem<UGenesisWorldSubsystem>();
	std::string Plate;
	const genesis::TxResult R = Runtime->Vehicles().Buy(Game->GetWallet(), *Spec, *Dealer, WorldSys->GetClock().GetLocalSeconds(), &Plate);
	if (R != genesis::TxResult::Ok) return TxText(R);
	Notify(FString::Printf(TEXT("Gekocht: %s, kenteken %s"), *GenesisConv::ToF(Spec->Name), *GenesisConv::ToF(Plate)));
	return FText::GetEmpty();
}

FText UGenesisCitySubsystem::BuyProperty(const FString& ListingId)
{
	UGenesisGameSubsystem* Game = GetWorld()->GetGameInstance()->GetSubsystem<UGenesisGameSubsystem>();
	if (!Runtime.IsValid() || !Game) return FText::FromString(TEXT("Stad niet geladen"));
	const UGenesisWorldSubsystem* WorldSys = GetWorld()->GetSubsystem<UGenesisWorldSubsystem>();
	const std::string Id = GenesisConv::ToStd(ListingId);
	const genesis::TxResult R = Runtime->Property().Buy(Game->GetWallet(), Id, WorldSys->GetClock().GetLocalSeconds());
	if (R != genesis::TxResult::Ok) return TxText(R);
	Runtime->Property().SetHome(Game->GetWallet(), Id);
	return FText::GetEmpty();
}

void UGenesisCitySubsystem::SetWaypointWorld(const FVector& WorldTarget)
{
	if (Runtime.IsValid() && bHaveLastLocation) Runtime->Map().SetWaypoint(WorldToPlan(LastPlayerLocation), WorldToPlan(WorldTarget));
}
