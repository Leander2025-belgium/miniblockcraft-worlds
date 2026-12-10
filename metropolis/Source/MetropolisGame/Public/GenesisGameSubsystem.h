// Game-wide state that survives level changes: the player's ViridCoin wallet and save/load.
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Genesis/Economy.h"
#include "GenesisGameSubsystem.generated.h"

UCLASS()
class METROPOLISGAME_API UGenesisGameSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Genesis|Save")
	bool SaveGame(const FString& Slot, FString& OutError);

	UFUNCTION(BlueprintCallable, Category = "Genesis|Save")
	bool LoadGame(const FString& Slot, FString& OutError);

	UFUNCTION(BlueprintPure, Category = "Genesis|Save")
	bool HasSave(const FString& Slot) const;

	UFUNCTION(BlueprintPure, Category = "Genesis|Economy")
	FText GetMoneyText() const;

	/** Amount in ViridCoin cents. Returns false when the wallet cannot pay. */
	UFUNCTION(BlueprintCallable, Category = "Genesis|Economy")
	bool Spend(int64 Cents, const FString& Memo);

	UFUNCTION(BlueprintCallable, Category = "Genesis|Economy")
	void Earn(int64 Cents, const FString& Memo);

	genesis::Wallet& GetWallet() { return Wallet; }

private:
	double GameTime() const;
	genesis::Wallet Wallet{500000}; // 5,000 VC starting capital
};
