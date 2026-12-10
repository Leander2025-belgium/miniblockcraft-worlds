#include "Genesis/GraphicsProfiles.h"

namespace genesis
{
const char* QualityTierName(QualityTier T)
{
	switch (T)
	{
	case QualityTier::Low: return "Low";
	case QualityTier::Medium: return "Medium";
	case QualityTier::High: return "High";
	case QualityTier::Ultra: return "Ultra";
	case QualityTier::Cinematic: return "Cinematic";
	}
	return "?";
}

const char* QualityTierNameNl(QualityTier T)
{
	switch (T)
	{
	case QualityTier::Low: return "Laag";
	case QualityTier::Medium: return "Gemiddeld";
	case QualityTier::High: return "Hoog";
	case QualityTier::Ultra: return "Ultra";
	case QualityTier::Cinematic: return "Filmisch";
	}
	return "?";
}

const std::string* ResolvedProfile::Find(const std::string& Name) const
{
	for (const ConsoleSetting& S : Settings)
		if (S.Name == Name) return &S.Value;
	return nullptr;
}

ResolvedProfile ResolveProfile(QualityTier Tier, const PlatformCapabilities& Caps)
{
	ResolvedProfile P;
	P.Tier = Tier;
	const int32_t L = int32_t(Tier);
	auto Set = [&P](const char* Name, const std::string& Value) {
		for (ConsoleSetting& S : P.Settings)
			if (S.Name == Name)
			{
				S.Value = Value;
				return;
			}
		P.Settings.push_back({Name, Value});
	};
	auto SetI = [&Set](const char* Name, int32_t V) { Set(Name, std::to_string(V)); };

	// Unreal scalability groups (0..4 map 1:1 to Low..Cinematic).
	const char* Groups[] = {"sg.ViewDistanceQuality", "sg.AntiAliasingQuality", "sg.ShadowQuality", "sg.GlobalIlluminationQuality",
		"sg.ReflectionQuality", "sg.PostProcessQuality", "sg.TextureQuality", "sg.EffectsQuality", "sg.FoliageQuality", "sg.ShadingQuality"};
	for (const char* G : Groups) SetI(G, L);

	// Global illumination and reflections: Lumen from High upwards, screen-space below.
	const bool bWantLumen = Tier >= QualityTier::High;
	if (bWantLumen && Caps.bLumen)
	{
		SetI("r.DynamicGlobalIlluminationMethod", 1); // Lumen
		SetI("r.ReflectionMethod", 1);                // Lumen reflections
	}
	else
	{
		if (bWantLumen) P.Fallbacks.push_back("Lumen not supported: screen-space GI and reflections");
		SetI("r.DynamicGlobalIlluminationMethod", Tier == QualityTier::Low ? 0 : 2); // none / SSGI
		SetI("r.ReflectionMethod", 2);                                              // SSR
	}
	const bool bWantHwrt = Tier >= QualityTier::Ultra;
	const bool bHwrt = bWantHwrt && Caps.bHardwareRayTracing && Caps.bLumen;
	if (bWantHwrt && !bHwrt) P.Fallbacks.push_back("Hardware ray tracing unavailable: Lumen software tracing");
	SetI("r.Lumen.HardwareRayTracing", bHwrt ? 1 : 0);

	// Shadows: virtual shadow maps where supported, cascaded shadow maps otherwise.
	if (Caps.bVirtualShadowMaps && Tier >= QualityTier::Medium)
	{
		SetI("r.Shadow.Virtual.Enable", 1);
	}
	else
	{
		if (Tier >= QualityTier::Medium) P.Fallbacks.push_back("Virtual shadow maps unsupported: cascaded shadow maps");
		SetI("r.Shadow.Virtual.Enable", 0);
		SetI("r.Shadow.CSM.MaxCascades", L <= 1 ? 2 : 4);
	}

	// Nanite: on wherever supported; meshes keep authored fallback LODs for other GPUs.
	SetI("r.Nanite", Caps.bNanite ? 1 : 0);
	if (!Caps.bNanite) P.Fallbacks.push_back("Nanite unsupported: fallback meshes with LODs");

	// Atmosphere, clouds, fog.
	SetI("r.VolumetricFog", Tier >= QualityTier::Medium ? 1 : 0);
	SetI("r.VolumetricCloud", 1);
	SetI("r.VolumetricFog.GridPixelSize", Tier >= QualityTier::Ultra ? 8 : 16);

	// Anti-aliasing and upscaling: TSR from Medium, TAA on Low.
	SetI("r.AntiAliasingMethod", Tier == QualityTier::Low ? 2 : 4);

	// Dynamic resolution keeps the 60 FPS target (cinematic: fixed 100%, offline-quality captures).
	if (Tier == QualityTier::Cinematic)
	{
		SetI("r.DynamicRes.OperationMode", 0);
		P.TargetFrameTimeMs = 33.33;
	}
	else
	{
		SetI("r.DynamicRes.OperationMode", 2);
		const int32_t MinPct[] = {50, 58, 66, 75};
		SetI("r.DynamicRes.MinScreenPercentage", MinPct[L]);
		SetI("r.DynamicRes.MaxScreenPercentage", 100);
	}

	// Post-processing: motion blur and depth of field scale with the tier.
	SetI("r.MotionBlurQuality", L == 0 ? 0 : (std::min)(L, 4));
	SetI("r.DepthOfFieldQuality", L <= 1 ? 1 : 2);

	// Texture pool by GPU memory (MB). Leave room for Nanite, Lumen and the frame buffers.
	int32_t Pool = Caps.GpuMemoryMB / 2;
	const int32_t TierCap[] = {1000, 1800, 3000, 5000, 8000};
	Pool = (std::min)(Pool, TierCap[L]);
	Pool = (std::max)(Pool, 600);
	SetI("r.Streaming.PoolSize", Pool);
	if (Caps.GpuMemoryMB < 6000 && Tier >= QualityTier::Ultra) P.Fallbacks.push_back("Less than 6 GB GPU memory: texture pool limited");

	// macOS: Metal specifics.
	if (Caps.Platform == TargetPlatform::MacOS)
	{
		SetI("r.Lumen.HardwareRayTracing", 0);
		if (bHwrt) P.Fallbacks.push_back("macOS: Lumen hardware ray tracing disabled (software tracing)");
	}
	return P;
}

QualityTier SuggestTier(const PlatformCapabilities& Caps)
{
	if (!Caps.bLumen || Caps.GpuMemoryMB < 4000) return QualityTier::Low;
	if (Caps.GpuMemoryMB < 6000) return QualityTier::Medium;
	if (Caps.GpuMemoryMB < 10000) return QualityTier::High;
	return QualityTier::Ultra; // Cinematic is never suggested automatically
}
} // namespace genesis
