#include "Genesis/Weather.h"

#include <climits>

namespace genesis
{
const char* WeatherKindName(WeatherKind K)
{
	switch (K)
	{
	case WeatherKind::Clear: return "Clear";
	case WeatherKind::PartlyCloudy: return "PartlyCloudy";
	case WeatherKind::Overcast: return "Overcast";
	case WeatherKind::Fog: return "Fog";
	case WeatherKind::Rain: return "Rain";
	case WeatherKind::HeavyRain: return "HeavyRain";
	case WeatherKind::Thunderstorm: return "Thunderstorm";
	case WeatherKind::Snow: return "Snow";
	case WeatherKind::Count: break;
	}
	return "?";
}

WeatherSim::RegimeProfile WeatherSim::Profile(WeatherKind K)
{
	switch (K)
	{
	case WeatherKind::Clear: return {0.05, 0.0, 0.0, 0.8, 1.5};
	case WeatherKind::PartlyCloudy: return {0.40, 0.0, 0.0, 1.0, 0.5};
	case WeatherKind::Overcast: return {0.95, 0.0, 0.05, 1.1, -1.0};
	case WeatherKind::Fog: return {0.70, 0.0, 0.85, 0.3, -1.5};
	case WeatherKind::Rain: return {0.95, 2.5, 0.10, 1.3, -2.0};
	case WeatherKind::HeavyRain: return {1.00, 9.0, 0.20, 1.7, -3.0};
	case WeatherKind::Thunderstorm: return {1.00, 18.0, 0.15, 2.4, -4.0};
	case WeatherKind::Snow: return {1.00, 1.5, 0.25, 1.2, -1.5};
	case WeatherKind::Count: break;
	}
	return {0.1, 0.0, 0.0, 1.0, 0.0};
}

WeatherSim::WeatherSim(uint64_t InSeed) : Seed(InSeed), Random(InSeed)
{
	State.WindDirectionDeg = Climate.PrevailingWindDeg;
}

void WeatherSim::ForceRegime(WeatherKind K, bool bInstant)
{
	Target = K;
	if (bInstant)
	{
		const RegimeProfile P = Profile(K);
		State.Regime = K;
		State.CloudCover = P.Cloud;
		State.PrecipitationMmH = P.Precip;
		State.FogDensity = P.Fog;
	}
	// Keep a forced regime for at least two game hours before the climate takes over again.
	NextDecisionS = -2.0; // marker: resolved on next tick
}

void WeatherSim::ApplyObservation(const ExternalObservation& Obs)
{
	if (Obs.bHasRegime) ForceRegime(Obs.Regime);
	if (Obs.bHasTemperature)
	{
		bExternalTemp = true;
		ExternalTempC = Obs.TemperatureC;
	}
	if (Obs.bHasWind)
	{
		State.WindSpeedMs = (std::max)(0.0, Obs.WindSpeedMs);
		State.WindDirectionDeg = WrapDegrees(Obs.WindDirectionDeg);
	}
	if (Obs.bHasPrecipitation) ExternalPrecip = (std::max)(0.0, Obs.PrecipitationMmH);
}

double WeatherSim::BaseTemperature(const WorldClock& Clock) const
{
	const CivilDateTime Dt = Clock.GetDateTime();
	// Interpolate monthly means at mid-month for a smooth seasonal curve.
	const double DayFrac = (Dt.Date.Day - 15.0) / 30.0;
	const int32_t M = Dt.Date.Month - 1;
	const int32_t Other = DayFrac >= 0.0 ? (M + 1) % 12 : (M + 11) % 12;
	const double Mean = Lerp(Climate.MeanTempC[M], Climate.MeanTempC[Other], std::fabs(DayFrac));
	const double Half = Lerp(Climate.DiurnalHalfRangeC[M], Climate.DiurnalHalfRangeC[Other], std::fabs(DayFrac));
	// Minimum around 05:00, maximum around 15:00.
	const double Hour = Clock.GetHourOfDay();
	double Shape = 0.0;
	if (Hour >= 5.0 && Hour < 15.0)
	{
		Shape = -std::cos((Hour - 5.0) / 10.0 * kPi); // rising -1 -> 1
	}
	else
	{
		const double Since = std::fmod(Hour - 15.0 + 24.0, 24.0); // 0..14 h
		Shape = std::cos(Since / 14.0 * kPi);                      // falling 1 -> -1
	}
	return Mean + Half * Shape;
}

WeatherKind WeatherSim::ChooseNext(const CivilDate& Date, double HourOfDay, double TempC)
{
	const int32_t M = Date.Month - 1;
	const double Wet = Climate.WetChance[M];
	const double Storm = Climate.StormChance[M];
	double FogP = Climate.FogChance[M];
	if (HourOfDay > 10.0 && HourOfDay < 20.0) FogP *= 0.25; // fog is a night/morning phenomenon

	// Persistence: weather tends to stay similar for a while.
	const WeatherKind Cur = State.Regime;
	if (Random.Chance(0.45)) return Cur == WeatherKind::Thunderstorm ? WeatherKind::Rain : Cur;

	const double R = Random.NextDouble();
	double Acc = Storm * (TempC > 12.0 ? 1.0 : 0.2);
	if (R < Acc) return WeatherKind::Thunderstorm;
	Acc += FogP;
	if (R < Acc) return WeatherKind::Fog;
	Acc += Wet * 0.55;
	if (R < Acc)
	{
		const bool bCold = TempC < 1.5;
		if (bCold) return WeatherKind::Snow;
		return Random.Chance(0.25) ? WeatherKind::HeavyRain : WeatherKind::Rain;
	}
	Acc += Wet * 0.45;
	if (R < Acc) return WeatherKind::Overcast;
	return Random.Chance(0.5) ? WeatherKind::PartlyCloudy : WeatherKind::Clear;
}

void WeatherSim::Tick(const WorldClock& Clock, double GameDeltaS)
{
	if (GameDeltaS <= 0.0) return;
	const double Now = Clock.GetLocalSeconds();
	const CivilDateTime Dt = Clock.GetDateTime();

	if (Provider)
	{
		ExternalObservation Obs;
		if (Provider->Poll(Now, Obs)) ApplyObservation(Obs);
	}

	// Daily temperature anomaly (warm / cold days).
	const int64_t Day = Clock.GetDayIndex();
	if (Day != AnomalyDay)
	{
		Rng DayRng(HashCombine(Seed, uint64_t(Day)));
		DailyAnomalyC = DayRng.Range(-3.0, 3.0);
		AnomalyDay = Day;
	}

	// Temperature
	const RegimeProfile Cur = Profile(State.Regime);
	double TargetTemp = BaseTemperature(Clock) + DailyAnomalyC + Cur.TempOffset * State.CloudCover;
	if (bExternalTemp) TargetTemp = ExternalTempC;
	State.TemperatureC = Approach(State.TemperatureC, TargetTemp, GameDeltaS, 1800.0);

	// Regime decisions every 1-3 game hours.
	if (NextDecisionS == -2.0)
	{
		NextDecisionS = Now + 7200.0;
	}
	else if (NextDecisionS < 0.0 || Now >= NextDecisionS)
	{
		if (NextDecisionS >= 0.0) Target = ChooseNext(Dt.Date, Clock.GetHourOfDay(), State.TemperatureC);
		else Target = State.Regime;
		NextDecisionS = Now + Random.Range(3600.0, 3.0 * 3600.0);
	}
	// Snow cannot exist in warm air: degrade to rain.
	if (Target == WeatherKind::Snow && State.TemperatureC > 3.0) Target = WeatherKind::Rain;

	// The visible regime follows the target once clouds have built up / cleared.
	const RegimeProfile P = Profile(Target);
	const double CloudTau = 900.0; // ~15 game minutes
	State.CloudCover = Approach(State.CloudCover, P.Cloud, GameDeltaS, CloudTau);
	const bool bCloudsReady = std::fabs(State.CloudCover - P.Cloud) < 0.15 || P.Precip <= 0.0;
	double TargetPrecip = bCloudsReady ? P.Precip : 0.0;
	if (ExternalPrecip >= 0.0) TargetPrecip = ExternalPrecip;
	State.PrecipitationMmH = Approach(State.PrecipitationMmH, TargetPrecip, GameDeltaS, 300.0);
	if (State.PrecipitationMmH < 0.02 && TargetPrecip == 0.0) State.PrecipitationMmH = 0.0;
	State.FogDensity = Approach(State.FogDensity, P.Fog, GameDeltaS, 1200.0);
	if (bCloudsReady) State.Regime = Target;

	// Rain vs snow from temperature (wet-bulb approximation band 0.5..2.5 C).
	State.SnowFraction = 1.0 - SmoothStep(0.5, 2.5, State.TemperatureC);

	// Wind: prevailing + regime factor + slow gust noise.
	const double WindTarget = Climate.MeanWindMs * P.WindFactor;
	State.WindSpeedMs = Approach(State.WindSpeedMs, WindTarget, GameDeltaS, 1800.0);
	const double GustNoise = 0.5 + 0.5 * std::sin(Now * 0.013 + double(Seed % 97));
	State.WindGustMs = State.WindSpeedMs * (1.3 + 0.4 * GustNoise);
	State.WindDirectionDeg = WrapDegrees(Climate.PrevailingWindDeg + 25.0 * std::sin(Now / 21600.0));

	// Humidity and visibility.
	const double TargetRH = Clamp(0.55 + 0.35 * State.CloudCover + 0.1 * (State.PrecipitationMmH > 0.1 ? 1.0 : 0.0) + 0.1 * State.FogDensity, 0.3, 1.0);
	State.RelativeHumidity = Approach(State.RelativeHumidity, TargetRH, GameDeltaS, 1800.0);
	// Koschmieder: visibility = 3.912 / extinction. Haze, precipitation and fog add extinction;
	// dense fog (density 1) gives ~100 m.
	double ClearVis = 30000.0 * (1.0 - 0.18 * State.CloudCover);
	ClearVis = ClearVis / (1.0 + 0.35 * State.PrecipitationMmH * (1.0 + 2.0 * State.SnowFraction));
	const double Fog = Clamp01(State.FogDensity);
	const double Extinction = 3.912 / ClearVis + Fog * Fog * (3.912 / 100.0);
	State.VisibilityM = Clamp(3.912 / Extinction, 50.0, 30000.0);

	// Surfaces. Rain wets, sun/wind/warmth dries.
	const double Rain = State.PrecipitationMmH * (1.0 - State.SnowFraction);
	const double Snowfall = State.PrecipitationMmH * State.SnowFraction;
	const double Hours = GameDeltaS / 3600.0;
	const double Drying = (0.15 + 0.03 * (std::max)(0.0, State.TemperatureC) + 0.04 * State.WindSpeedMs) * (1.0 - 0.6 * State.CloudCover) *
		(1.0 - State.RelativeHumidity * 0.5);
	State.SurfaceWetness = Clamp01(State.SurfaceWetness + Hours * (Rain * 1.5 - Drying));
	const double PuddleGrowth = State.SurfaceWetness > 0.85 ? Rain * 0.12 : 0.0;
	State.PuddleAmount = Clamp01(State.PuddleAmount + Hours * (PuddleGrowth - Drying * 0.35));
	// Snow: ~1 cm per mm water-equivalent; melts above 0 C, faster in rain.
	const double Melt = (std::max)(0.0, State.TemperatureC) * 0.4 + Rain * 0.5;
	const double Accum = State.TemperatureC < 1.0 ? Snowfall * 1.0 : Snowfall * 0.3;
	State.SnowDepthCm = (std::max)(0.0, State.SnowDepthCm + Hours * (Accum - Melt));
	if (State.SnowDepthCm > 0.0 && Melt > 0.0) State.SurfaceWetness = Clamp01(State.SurfaceWetness + Hours * Melt * 0.2);
	State.SnowCover = Clamp01(State.SnowDepthCm / 3.0);
	State.IceRisk = State.TemperatureC < 0.5 ? Clamp01(State.SurfaceWetness * 1.2 + State.SnowCover * 0.5) : 0.0;

	// Lightning: Poisson process, ~4 strikes per game minute inside a thunderstorm.
	if (State.Regime == WeatherKind::Thunderstorm && State.PrecipitationMmH > 5.0)
	{
		const double Rate = 4.0 / 60.0;
		const double Expected = Rate * GameDeltaS;
		double Budget = Expected;
		while (Budget > 0.0)
		{
			if (Random.NextDouble() < (std::min)(Budget, 1.0))
			{
				LightningStrike S;
				S.GameTimeS = Now;
				S.DistanceM = Random.Range(300.0, 12000.0);
				S.BearingDeg = Random.Range(0.0, 360.0);
				S.ThunderDelayS = S.DistanceM / 343.0;
				S.Intensity = Random.Range(0.4, 1.0);
				if (PendingStrikes.size() < 64) PendingStrikes.push_back(S);
			}
			Budget -= 1.0;
		}
	}
}

std::vector<LightningStrike> WeatherSim::ConsumeStrikes()
{
	std::vector<LightningStrike> Out;
	Out.swap(PendingStrikes);
	return Out;
}

void WeatherSim::RestoreState(const WeatherState& S, WeatherKind InTarget, uint64_t RngState, double InNextDecisionS)
{
	State = S;
	Target = InTarget;
	Random.SetState(RngState);
	NextDecisionS = InNextDecisionS;
	AnomalyDay = INT64_MIN;
}

WeatherEffects ComputeWeatherEffects(const WeatherState& S, double DaylightFactor)
{
	WeatherEffects E;
	double Grip = 1.0 - 0.22 * S.SurfaceWetness - 0.12 * S.PuddleAmount;
	Grip = (std::min)(Grip, 1.0 - 0.6 * S.SnowCover);
	Grip = (std::min)(Grip, 1.0 - 0.75 * S.IceRisk);
	E.RoadGrip = Clamp(Grip, 0.15, 1.0);

	const double VisFactor = SmoothStep(80.0, 600.0, S.VisibilityM);
	E.TrafficSpeedFactor = Clamp((0.35 + 0.65 * VisFactor) * (0.45 + 0.55 * E.RoadGrip), 0.3, 1.0);
	E.FollowingDistanceFactor = 1.0 / Clamp(E.RoadGrip * (0.5 + 0.5 * VisFactor), 0.25, 1.0);

	const double Precip = Clamp01(S.PrecipitationMmH / 8.0);
	const double Cold = SmoothStep(8.0, -5.0, S.TemperatureC);
	E.PedestrianDensity = Clamp(1.0 - 0.6 * Precip - 0.25 * Cold - 0.2 * Clamp01((S.WindGustMs - 12.0) / 10.0), 0.15, 1.0);
	E.ShelterSeeking = Clamp01(SmoothStep(0.1, 3.0, S.PrecipitationMmH));
	E.HeadlightsOn = (DaylightFactor < 0.5 || S.VisibilityM < 1000.0 || S.PrecipitationMmH > 1.0) ? 1.0 : 0.0;
	return E;
}
} // namespace genesis
