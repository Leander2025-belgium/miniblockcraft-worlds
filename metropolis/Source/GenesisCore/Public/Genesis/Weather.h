// Dynamic weather for GreenIsland: climate normals, weather regimes with smooth
// transitions, surface state (wet, puddles, snow), lightning and an optional
// external data feed. Deterministic for a given seed.
#pragma once

#include "Genesis/Common.h"
#include "Genesis/WorldClock.h"
#include <vector>

namespace genesis
{
enum class WeatherKind : uint8_t
{
	Clear,
	PartlyCloudy,
	Overcast,
	Fog,
	Rain,
	HeavyRain,
	Thunderstorm,
	Snow,
	Count
};
const char* WeatherKindName(WeatherKind K);

// Continuous state consumed by rendering, audio, traffic and AI.
struct WeatherState
{
	WeatherKind Regime = WeatherKind::Clear;
	double CloudCover = 0.1;        // 0..1
	double PrecipitationMmH = 0.0;  // liquid-equivalent intensity
	double SnowFraction = 0.0;      // 0 = rain, 1 = snow
	double FogDensity = 0.0;        // 0..1
	double VisibilityM = 30000.0;
	double WindSpeedMs = 3.0;
	double WindGustMs = 5.0;
	double WindDirectionDeg = 240.0; // meteorological: where the wind comes FROM
	double TemperatureC = 15.0;
	double RelativeHumidity = 0.7;
	// Surfaces
	double SurfaceWetness = 0.0; // 0..1
	double PuddleAmount = 0.0;   // 0..1
	double SnowDepthCm = 0.0;
	double SnowCover = 0.0;      // 0..1 visual coverage derived from depth
	double IceRisk = 0.0;        // 0..1
};

struct LightningStrike
{
	double GameTimeS = 0.0;
	double DistanceM = 0.0;   // from the observer
	double BearingDeg = 0.0;
	double ThunderDelayS = 0.0;
	double Intensity = 1.0;
};

// Monthly climate normals ("a little warmer than Belgium").
struct ClimateNormals
{
	double MeanTempC[12] = {4.3, 4.7, 7.8, 10.8, 14.6, 17.2, 19.4, 19.0, 15.9, 12.1, 7.8, 4.9};
	double DiurnalHalfRangeC[12] = {2.5, 3.0, 4.0, 5.0, 5.5, 5.5, 5.5, 5.0, 4.5, 3.5, 2.5, 2.3};
	double WetChance[12] = {0.55, 0.50, 0.48, 0.42, 0.42, 0.40, 0.38, 0.40, 0.42, 0.50, 0.55, 0.56};
	double StormChance[12] = {0.01, 0.01, 0.02, 0.03, 0.07, 0.10, 0.12, 0.11, 0.06, 0.03, 0.02, 0.01};
	double FogChance[12] = {0.10, 0.09, 0.06, 0.04, 0.03, 0.02, 0.02, 0.03, 0.06, 0.10, 0.12, 0.11};
	double PrevailingWindDeg = 240.0;
	double MeanWindMs = 5.0;
};

// Optional external data (e.g. a live weather API). Unset fields are ignored.
struct ExternalObservation
{
	bool bHasRegime = false;
	WeatherKind Regime = WeatherKind::Clear;
	bool bHasTemperature = false;
	double TemperatureC = 0.0;
	bool bHasWind = false;
	double WindSpeedMs = 0.0;
	double WindDirectionDeg = 0.0;
	bool bHasPrecipitation = false;
	double PrecipitationMmH = 0.0;
};

class IWeatherProvider
{
public:
	virtual ~IWeatherProvider() = default;
	// Return true and fill Out when new data is available.
	virtual bool Poll(double GameTimeS, ExternalObservation& Out) = 0;
};

class WeatherSim
{
public:
	explicit WeatherSim(uint64_t Seed = 1);

	void SetClimate(const ClimateNormals& N) { Climate = N; }
	void SetProvider(IWeatherProvider* P) { Provider = P; }

	// Forces a regime (debug menu, missions). Transition is still smooth unless bInstant.
	void ForceRegime(WeatherKind K, bool bInstant = false);
	void ApplyObservation(const ExternalObservation& Obs);

	// Advances the simulation. Clock supplies date, time of day and sun.
	void Tick(const WorldClock& Clock, double GameDeltaS);

	const WeatherState& GetState() const { return State; }
	WeatherKind GetTargetRegime() const { return Target; }

	// Lightning strikes generated since the last call (consumer drains the list).
	std::vector<LightningStrike> ConsumeStrikes();

	uint64_t GetSeed() const { return Seed; }
	uint64_t GetRngState() const { return Random.GetState(); }
	void RestoreState(const WeatherState& S, WeatherKind InTarget, uint64_t RngState, double InNextDecisionS);
	double GetNextDecisionTime() const { return NextDecisionS; }

private:
	struct RegimeProfile
	{
		double Cloud, Precip, Fog, WindFactor, TempOffset;
	};
	static RegimeProfile Profile(WeatherKind K);
	WeatherKind ChooseNext(const CivilDate& Date, double HourOfDay, double TempC);
	double BaseTemperature(const WorldClock& Clock) const;

	ClimateNormals Climate;
	IWeatherProvider* Provider = nullptr;
	WeatherState State;
	WeatherKind Target = WeatherKind::Clear;
	uint64_t Seed;
	Rng Random;
	double NextDecisionS = -1.0;
	double DailyAnomalyC = 0.0;
	int64_t AnomalyDay = INT64_MIN;
	double ExternalTempC = 0.0;
	bool bExternalTemp = false;
	double ExternalPrecip = -1.0;
	std::vector<LightningStrike> PendingStrikes;
};

// Gameplay effects derived from weather (consumed by vehicles, traffic AI, NPCs).
struct WeatherEffects
{
	double RoadGrip = 1.0;           // tyre friction multiplier
	double TrafficSpeedFactor = 1.0; // AI target speed multiplier
	double FollowingDistanceFactor = 1.0;
	double PedestrianDensity = 1.0;  // outdoor pedestrians spawned
	double ShelterSeeking = 0.0;     // probability a pedestrian walks to shelter / uses umbrella
	double HeadlightsOn = 0.0;       // 0/1 recommendation
};
WeatherEffects ComputeWeatherEffects(const WeatherState& S, double DaylightFactor);
} // namespace genesis
