// Applies the graphics profiles (Laag, Gemiddeld, Hoog, Ultra, Filmisch) resolved by GenesisCore
// against the capabilities of the running GPU/RHI, and stores the choice in GameUserSettings.ini.
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Genesis/GraphicsProfiles.h"
#include "GenesisGraphicsSubsystem.generated.h"

UENUM(BlueprintType)
enum class EGenesisQuality : uint8
{
	Laag, Gemiddeld, Hoog, Ultra, Filmisch
};

UCLASS()
class METROPOLISGAME_API UGenesisGraphicsSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	UFUNCTION(BlueprintCallable, Category = "Genesis|Graphics")
	void ApplyQuality(EGenesisQuality Quality, bool bSave = true);

	UFUNCTION(BlueprintPure, Category = "Genesis|Graphics")
	EGenesisQuality GetQuality() const { return Current; }

	/** Downgrades applied on this machine (e.g. "Virtual shadow maps unsupported: cascaded shadow maps"). */
	UFUNCTION(BlueprintPure, Category = "Genesis|Graphics")
	TArray<FString> GetFallbacks() const { return Fallbacks; }

	const genesis::PlatformCapabilities& GetCapabilities() const { return Caps; }

private:
	void DetectCapabilities();

	genesis::PlatformCapabilities Caps;
	EGenesisQuality Current = EGenesisQuality::Hoog;
	TArray<FString> Fallbacks;
};
