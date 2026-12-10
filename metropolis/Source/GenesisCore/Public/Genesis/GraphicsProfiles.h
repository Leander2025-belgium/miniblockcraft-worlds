// Graphics quality profiles (Laag, Gemiddeld, Hoog, Ultra, Filmisch) resolved against the
// capabilities of the running platform. Output is a list of Unreal console variables, so the
// Unreal layer only applies them; the decisions themselves are tested here.
#pragma once

#include "Genesis/Common.h"
#include <string>
#include <vector>

namespace genesis
{
enum class QualityTier : uint8_t { Low = 0, Medium = 1, High = 2, Ultra = 3, Cinematic = 4 };
const char* QualityTierName(QualityTier T);       // English
const char* QualityTierNameNl(QualityTier T);     // Dutch UI name

enum class TargetPlatform : uint8_t { Windows, MacOS, Linux };

struct PlatformCapabilities
{
	TargetPlatform Platform = TargetPlatform::Windows;
	bool bNanite = true;              // GPU + RHI support Nanite
	bool bHardwareRayTracing = false; // DXR / Metal RT available and enabled in project
	bool bVirtualShadowMaps = true;   // needs 64-bit atomics (SM6 class GPUs)
	bool bLumen = true;               // SM5+/SM6 with distance fields
	int32_t GpuMemoryMB = 8192;
};

struct ConsoleSetting
{
	std::string Name;
	std::string Value;
};

struct ResolvedProfile
{
	QualityTier Tier = QualityTier::High;
	std::vector<ConsoleSetting> Settings;
	std::vector<std::string> Fallbacks; // human-readable list of downgrades that were applied
	double TargetFrameTimeMs = 16.67;   // 60 FPS target for dynamic resolution
	const std::string* Find(const std::string& Name) const;
};

ResolvedProfile ResolveProfile(QualityTier Tier, const PlatformCapabilities& Caps);

// Suggests a starting tier from GPU memory (players can always override it).
QualityTier SuggestTier(const PlatformCapabilities& Caps);
} // namespace genesis
