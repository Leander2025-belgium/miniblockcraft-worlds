#include "GenesisGraphicsSubsystem.h"

#include "GenesisTypes.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Parse.h"
#include "RHI.h"
#include "RenderUtils.h"

DEFINE_LOG_CATEGORY_STATIC(LogGenesisGraphics, Log, All);

static const TCHAR* GenesisSection = TEXT("Genesis.Graphics");

void UGenesisGraphicsSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	DetectCapabilities();
	// -GenesisProfile=Hoog (from START-GAME-*): applies for this session only, the saved choice stays.
	FString FromCommandLine;
	if (FParse::Value(FCommandLine::Get(), TEXT("GenesisProfile="), FromCommandLine))
	{
		static const TCHAR* Names[] = {TEXT("Laag"), TEXT("Gemiddeld"), TEXT("Hoog"), TEXT("Ultra"), TEXT("Filmisch")};
		for (int32 I = 0; I < 5; ++I)
		{
			if (FromCommandLine.Equals(Names[I], ESearchCase::IgnoreCase))
			{
				ApplyQuality(EGenesisQuality(I), false);
				return;
			}
		}
		UE_LOG(LogGenesisGraphics, Warning, TEXT("Onbekend profiel '%s' (Laag, Gemiddeld, Hoog, Ultra, Filmisch)"), *FromCommandLine);
	}
	int32 Stored = -1;
	if (GConfig && GConfig->GetInt(GenesisSection, TEXT("QualityTier"), Stored, GGameUserSettingsIni) && Stored >= 0 && Stored <= 4)
	{
		ApplyQuality(EGenesisQuality(Stored), false);
	}
	else
	{
		ApplyQuality(EGenesisQuality(uint8(genesis::SuggestTier(Caps))), true);
	}
}

void UGenesisGraphicsSubsystem::DetectCapabilities()
{
#if PLATFORM_MAC
	Caps.Platform = genesis::TargetPlatform::MacOS;
#elif PLATFORM_WINDOWS
	Caps.Platform = genesis::TargetPlatform::Windows;
#else
	Caps.Platform = genesis::TargetPlatform::Linux;
#endif
	// Nanite and virtual shadow maps both need SM6-class GPUs (64-bit atomics).
	Caps.bNanite = DoesPlatformSupportNanite(GMaxRHIShaderPlatform);
	Caps.bVirtualShadowMaps = Caps.bNanite && GRHISupportsAtomicUInt64;
	Caps.bLumen = GMaxRHIFeatureLevel >= ERHIFeatureLevel::SM5;
	Caps.bHardwareRayTracing = GRHISupportsRayTracing;

	FTextureMemoryStats Stats;
	RHIGetTextureMemoryStats(Stats);
	Caps.GpuMemoryMB = Stats.DedicatedVideoMemory > 0 ? int32(Stats.DedicatedVideoMemory / (1024 * 1024)) : 4096;

	UE_LOG(LogGenesisGraphics, Log, TEXT("GPU '%s': Nanite=%d VSM=%d Lumen=%d HWRT=%d VRAM=%d MB"), *GRHIAdapterName, Caps.bNanite, Caps.bVirtualShadowMaps,
		Caps.bLumen, Caps.bHardwareRayTracing, Caps.GpuMemoryMB);
}

void UGenesisGraphicsSubsystem::ApplyQuality(EGenesisQuality Quality, bool bSave)
{
	const genesis::ResolvedProfile Profile = genesis::ResolveProfile(genesis::QualityTier(uint8(Quality)), Caps);
	IConsoleManager& Console = IConsoleManager::Get();
	for (const genesis::ConsoleSetting& Setting : Profile.Settings)
	{
		const FString Name = GenesisConv::ToF(Setting.Name);
		if (IConsoleVariable* Var = Console.FindConsoleVariable(*Name))
		{
			Var->Set(*GenesisConv::ToF(Setting.Value), ECVF_SetByGameSetting);
		}
		else
		{
			UE_LOG(LogGenesisGraphics, Warning, TEXT("Console variable %s does not exist in this engine version"), *Name);
		}
	}
	Fallbacks.Reset();
	for (const std::string& F : Profile.Fallbacks)
	{
		Fallbacks.Add(GenesisConv::ToF(F));
		UE_LOG(LogGenesisGraphics, Log, TEXT("Fallback: %s"), *Fallbacks.Last());
	}
	Current = Quality;
	if (bSave && GConfig)
	{
		GConfig->SetInt(GenesisSection, TEXT("QualityTier"), int32(Quality), GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
	}
}
