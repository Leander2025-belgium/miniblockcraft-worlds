#include "GenesisGameSubsystem.h"

#include "GenesisCharacter.h"
#include "GenesisSaveGame.h"
#include "GenesisTypes.h"
#include "GenesisVehiclePawn.h"
#include "GenesisWorldSubsystem.h"
#include "Genesis/SaveArchive.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

double UGenesisGameSubsystem::GameTime() const
{
	const UWorld* World = GetGameInstance()->GetWorld();
	const UGenesisWorldSubsystem* W = World ? World->GetSubsystem<UGenesisWorldSubsystem>() : nullptr;
	return W ? W->GetClock().GetLocalSeconds() : 0.0;
}

FText UGenesisGameSubsystem::GetMoneyText() const
{
	const int64 C = Wallet.GetBalance();
	return FText::FromString(FString::Printf(TEXT("VC %s,%02lld"), *FText::AsNumber(C / 100).ToString(), (long long)(C % 100)));
}

bool UGenesisGameSubsystem::Spend(int64 Cents, const FString& Memo)
{
	return Wallet.Spend(Cents, genesis::TxCategory::Purchase, GenesisConv::ToStd(Memo), GameTime()) == genesis::TxResult::Ok;
}

void UGenesisGameSubsystem::Earn(int64 Cents, const FString& Memo)
{
	Wallet.Earn(Cents, genesis::TxCategory::Mission, GenesisConv::ToStd(Memo), GameTime());
}

bool UGenesisGameSubsystem::HasSave(const FString& Slot) const
{
	return UGameplayStatics::DoesSaveGameExist(Slot, 0);
}

bool UGenesisGameSubsystem::SaveGame(const FString& Slot, FString& OutError)
{
	UWorld* World = GetGameInstance()->GetWorld();
	APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	UGenesisWorldSubsystem* WorldSys = World ? World->GetSubsystem<UGenesisWorldSubsystem>() : nullptr;
	if (!PC || !WorldSys)
	{
		OutError = TEXT("Geen actieve wereld om op te slaan.");
		return false;
	}

	genesis::SaveGameData D;
	APawn* Pawn = PC->GetPawn();
	AGenesisCharacter* Character = Cast<AGenesisCharacter>(Pawn);
	if (AGenesisVehiclePawn* Vehicle = Cast<AGenesisVehiclePawn>(Pawn))
	{
		Character = Vehicle->GetDriver();
		D.CurrentVehicleId = GenesisConv::ToStd(Vehicle->VehicleId.ToString());
	}
	if (Pawn)
	{
		const FVector P = Pawn->GetActorLocation();
		D.PosX = P.X;
		D.PosY = P.Y;
		D.PosZ = P.Z;
		D.Yaw = PC->GetControlRotation().Yaw;
	}
	if (Character)
	{
		D.Health = Character->Health;
		D.Stamina = Character->Stamina;
		D.bFirstPerson = Character->IsFirstPerson();
		for (const TPair<FName, int32>& It : Character->GetInventory()) D.Inventory.push_back({GenesisConv::ToStd(It.Key.ToString()), It.Value});
		for (const TPair<FName, FName>& It : Character->GetOutfit()) D.Outfit.push_back({GenesisConv::ToStd(It.Key.ToString()), GenesisConv::ToStd(It.Value.ToString())});
	}
	const genesis::WorldClock& Clock = WorldSys->GetClock();
	const genesis::WeatherSim& Weather = WorldSys->GetWeather();
	D.GameTimeLocalS = Clock.GetLocalSeconds();
	D.TimeScale = Clock.GetTimeScale();
	D.WorldSeed = Weather.GetSeed();
	D.Weather = Weather.GetState();
	D.WeatherTarget = Weather.GetTargetRegime();
	D.WeatherRngState = Weather.GetRngState();
	D.WeatherNextDecisionS = Weather.GetNextDecisionTime();
	D.Money = Wallet.GetBalance();
	D.Assets = Wallet.GetAssets();
	D.Businesses = Wallet.GetBusinesses();
	D.SlotName = GenesisConv::ToStd(Slot);
	D.BuildVersion = "0.1.0-genesis";

	const std::vector<uint8_t> Bytes = genesis::SerializeSave(D);
	UGenesisSaveGame* Save = Cast<UGenesisSaveGame>(UGameplayStatics::CreateSaveGameObject(UGenesisSaveGame::StaticClass()));
	Save->Payload.Append(Bytes.data(), int32(Bytes.size()));
	Save->Summary = FString::Printf(TEXT("%s - %s"), *WorldSys->GetClockText().ToString(), *GetMoneyText().ToString());
	Save->SavedAtUtc = FDateTime::UtcNow();
	if (!UGameplayStatics::SaveGameToSlot(Save, Slot, 0))
	{
		OutError = TEXT("Schrijven naar de opslagslot is mislukt.");
		return false;
	}
	return true;
}

bool UGenesisGameSubsystem::LoadGame(const FString& Slot, FString& OutError)
{
	UGenesisSaveGame* Save = Cast<UGenesisSaveGame>(UGameplayStatics::LoadGameFromSlot(Slot, 0));
	if (!Save)
	{
		OutError = TEXT("Geen opgeslagen spel gevonden.");
		return false;
	}
	const std::vector<uint8_t> Bytes(Save->Payload.GetData(), Save->Payload.GetData() + Save->Payload.Num());
	genesis::SaveGameData D;
	const genesis::LoadResult R = genesis::DeserializeSave(Bytes, D);
	if (R != genesis::LoadResult::Ok)
	{
		OutError = FString::Printf(TEXT("Opgeslagen spel is onbruikbaar (%s)."), UTF8_TO_TCHAR(genesis::LoadResultName(R)));
		return false;
	}

	UWorld* World = GetGameInstance()->GetWorld();
	APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	UGenesisWorldSubsystem* WorldSys = World ? World->GetSubsystem<UGenesisWorldSubsystem>() : nullptr;
	if (!PC || !WorldSys)
	{
		OutError = TEXT("Geen actieve wereld om in te laden.");
		return false;
	}
	WorldSys->GetClockMutable().SetLocalSeconds(D.GameTimeLocalS);
	WorldSys->GetClockMutable().SetTimeScale(D.TimeScale);
	WorldSys->GetWeatherMutable().RestoreState(D.Weather, D.WeatherTarget, D.WeatherRngState, D.WeatherNextDecisionS);
	Wallet.RestoreForLoad(D.Money, D.Assets, D.Businesses);

	// Phase 1: the player is restored on foot at the saved position (vehicles are not yet persistent).
	AGenesisCharacter* Character = Cast<AGenesisCharacter>(PC->GetPawn());
	if (AGenesisVehiclePawn* Vehicle = Cast<AGenesisVehiclePawn>(PC->GetPawn()))
	{
		Character = Vehicle->GetDriver();
		Vehicle->ExitVehicle();
	}
	if (Character)
	{
		Character->TeleportTo(FVector(D.PosX, D.PosY, D.PosZ), FRotator(0.0, D.Yaw, 0.0));
		PC->SetControlRotation(FRotator(0.0, D.Yaw, 0.0));
		Character->Health = float(D.Health);
		Character->Stamina = float(D.Stamina);
		Character->SetFirstPerson(D.bFirstPerson);
		TMap<FName, int32> Inv;
		for (const genesis::InventoryItem& I : D.Inventory) Inv.Add(FName(GenesisConv::ToF(I.Id)), I.Count);
		Character->SetInventory(Inv);
		for (const genesis::OutfitSlot& O : D.Outfit) Character->EquipOutfit(FName(GenesisConv::ToF(O.Slot)), FName(GenesisConv::ToF(O.ItemId)));
	}
	return true;
}
