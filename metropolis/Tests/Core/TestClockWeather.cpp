#include "TestFramework.h"
#include "Genesis/WorldClock.h"
#include "Genesis/Weather.h"

using namespace genesis;

static double UnixUtc(int32_t Y, int32_t M, int32_t D, double HourUtc)
{
	return double(DaysFromCivil({Y, M, D})) * 86400.0 + HourUtc * 3600.0;
}

TEST_CASE(Calendar_RoundTrip)
{
	EXPECT_TRUE(DaysFromCivil({1970, 1, 1}) == 0);
	EXPECT_TRUE(DaysFromCivil({2000, 3, 1}) == 11017);
	for (int64_t D = -1000; D < 80000; D += 37)
	{
		const CivilDate C = CivilFromDays(D);
		if (DaysFromCivil(C) != D)
		{
			EXPECT_TRUE(false);
			break;
		}
	}
	EXPECT_TRUE(DayOfYear({2024, 12, 31}) == 366);
	EXPECT_TRUE(DayOfWeek(DaysFromCivil({2026, 12, 10})) == 3); // Thursday
	EXPECT_TRUE(SeasonOf({2027, 1, 15}) == Season::Winter);
	EXPECT_TRUE(SeasonOf({2027, 7, 15}) == Season::Summer);
}

TEST_CASE(Sun_BrusselsReferenceValues)
{
	// Brussels 50.85 N, 4.35 E. Max elevation at the June solstice = 90 - 50.85 + 23.44 = 62.6 deg.
	double Max = -90.0, MaxHour = 0.0;
	for (double H = 9.0; H < 15.0; H += 1.0 / 60.0)
	{
		const SunPosition S = ComputeSunPosition(UnixUtc(2024, 6, 21, H), 50.85, 4.35);
		if (S.ElevationDeg > Max)
		{
			Max = S.ElevationDeg;
			MaxHour = H;
		}
	}
	EXPECT_NEAR(Max, 62.6, 0.3);
	EXPECT_NEAR(MaxHour, 11.74, 0.1); // solar noon ~ 11:44 UTC
	const SunPosition Noon = ComputeSunPosition(UnixUtc(2024, 6, 21, MaxHour), 50.85, 4.35);
	EXPECT_NEAR(Noon.AzimuthDeg, 180.0, 1.5);
	EXPECT_NEAR(Noon.DeclinationDeg, 23.44, 0.05);

	// Equinox: sun rises close to due east, noon elevation ~ 90 - latitude.
	double MaxEq = -90.0;
	for (double H = 9.0; H < 15.0; H += 1.0 / 60.0) MaxEq = (std::max)(MaxEq, ComputeSunPosition(UnixUtc(2024, 3, 20, H), 50.85, 4.35).ElevationDeg);
	EXPECT_NEAR(MaxEq, 39.15, 0.5);
	// Midnight in midsummer: below the horizon (~ -15.7 deg).
	EXPECT_NEAR(ComputeSunPosition(UnixUtc(2024, 6, 21, 23.75), 50.85, 4.35).ElevationDeg, -15.7, 0.8);
	// Winter solstice max = 90 - 50.85 - 23.44 = 15.7 deg.
	double MaxWi = -90.0;
	for (double H = 9.0; H < 15.0; H += 1.0 / 60.0) MaxWi = (std::max)(MaxWi, ComputeSunPosition(UnixUtc(2024, 12, 21, H), 50.85, 4.35).ElevationDeg);
	EXPECT_NEAR(MaxWi, 15.8, 0.4); // includes ~0.06 deg refraction
}

TEST_CASE(WorldClock_AdvanceAndDaylight)
{
	WorldClock C;
	CivilDateTime T;
	T.Date = {2027, 6, 21};
	T.Hour = 23;
	T.Minute = 30;
	C.SetDateTime(T);
	C.SetTimeScale(60.0);
	C.Advance(60.0); // one real minute = one game hour
	const CivilDateTime After = C.GetDateTime();
	EXPECT_TRUE(After.Date.Day == 22 && After.Hour == 0 && After.Minute == 30);
	EXPECT_TRUE(C.GetDaylightFactor() < 0.01);
	T.Hour = 13;
	T.Minute = 0;
	C.SetDateTime(T);
	EXPECT_NEAR(C.GetDaylightFactor(), 1.0, 1e-6);
	C.SetPaused(true);
	EXPECT_NEAR(C.Advance(10.0), 0.0, 1e-12);
}

static WorldClock ClockAt(int32_t Month, int32_t Day, int32_t Hour)
{
	WorldClock C;
	CivilDateTime T;
	T.Date = {2027, Month, Day};
	T.Hour = Hour;
	C.SetDateTime(T);
	return C;
}

TEST_CASE(Weather_DeterministicForSeed)
{
	auto Run = [](uint64_t Seed) {
		WorldClock C = ClockAt(4, 1, 0);
		WeatherSim W(Seed);
		std::vector<int32_t> Regimes;
		for (int32_t Step = 0; Step < 24 * 60 * 7; ++Step) // one week, 60 s steps
		{
			C.AdvanceGameSeconds(60.0);
			W.Tick(C, 60.0);
			if (Step % 60 == 0) Regimes.push_back(int32_t(W.GetState().Regime));
		}
		return Regimes;
	};
	EXPECT_TRUE(Run(42) == Run(42));
	EXPECT_TRUE(Run(42) != Run(43));
}

TEST_CASE(Weather_YearStatisticsArePlausible)
{
	WorldClock C = ClockAt(1, 1, 0);
	WeatherSim W(7);
	int32_t Counts[int32_t(WeatherKind::Count)] = {};
	double MinT = 100.0, MaxT = -100.0, MaxStep = 0.0;
	double Prev = -1.0;
	int32_t SnowWarm = 0;
	double JulySum = 0.0, JanSum = 0.0;
	int32_t JulyN = 0, JanN = 0;
	for (int32_t Step = 0; Step < 365 * 24 * 12; ++Step) // 5 minute steps over a year
	{
		C.AdvanceGameSeconds(300.0);
		W.Tick(C, 300.0);
		const WeatherState& S = W.GetState();
		Counts[int32_t(S.Regime)]++;
		MinT = (std::min)(MinT, S.TemperatureC);
		MaxT = (std::max)(MaxT, S.TemperatureC);
		if (S.SnowFraction > 0.5 && S.PrecipitationMmH > 0.1 && S.TemperatureC > 3.0) ++SnowWarm;
		if (Prev >= 0.0) MaxStep = (std::max)(MaxStep, std::fabs(S.CloudCover - Prev));
		Prev = S.CloudCover;
		const int32_t M = C.GetDateTime().Date.Month;
		if (M == 7) { JulySum += S.TemperatureC; ++JulyN; }
		if (M == 1) { JanSum += S.TemperatureC; ++JanN; }
	}
	const double Total = 365.0 * 24 * 12;
	EXPECT_TRUE(SnowWarm == 0);
	EXPECT_TRUE(MaxStep < 0.3);                           // no visual popping between 5-minute steps
	EXPECT_TRUE(Counts[int32_t(WeatherKind::Clear)] + Counts[int32_t(WeatherKind::PartlyCloudy)] > Total * 0.2);
	EXPECT_TRUE(Counts[int32_t(WeatherKind::Rain)] + Counts[int32_t(WeatherKind::HeavyRain)] > Total * 0.08);
	EXPECT_TRUE(Counts[int32_t(WeatherKind::Thunderstorm)] > 0);
	EXPECT_TRUE(Counts[int32_t(WeatherKind::Fog)] > 0);
	EXPECT_NEAR(JulySum / JulyN, 18.5, 3.0);
	EXPECT_NEAR(JanSum / JanN, 3.5, 3.0);
	EXPECT_TRUE(MinT > -15.0 && MaxT < 36.0);
}

TEST_CASE(Weather_SurfacesWetDryAndSnow)
{
	WorldClock C = ClockAt(7, 10, 12);
	WeatherSim W(3);
	W.ForceRegime(WeatherKind::HeavyRain, true);
	for (int32_t I = 0; I < 90; ++I)
	{
		C.AdvanceGameSeconds(60.0);
		W.Tick(C, 60.0);
	}
	EXPECT_TRUE(W.GetState().SurfaceWetness > 0.9);
	EXPECT_TRUE(W.GetState().PuddleAmount > 0.0);
	const WeatherEffects Wet = ComputeWeatherEffects(W.GetState(), 1.0);
	EXPECT_TRUE(Wet.RoadGrip < 0.85 && Wet.RoadGrip > 0.5);
	EXPECT_TRUE(Wet.ShelterSeeking > 0.9);
	EXPECT_TRUE(Wet.HeadlightsOn > 0.5);

	W.ForceRegime(WeatherKind::Clear);
	for (int32_t I = 0; I < 12 * 60; ++I)
	{
		C.AdvanceGameSeconds(60.0);
		W.Tick(C, 60.0);
		if (W.GetNextDecisionTime() - C.GetLocalSeconds() < 120.0) W.ForceRegime(WeatherKind::Clear);
	}
	EXPECT_TRUE(W.GetState().SurfaceWetness < 0.2);

	// Winter: snow accumulates, ice risk appears, grip drops strongly.
	WorldClock Cw = ClockAt(1, 20, 6);
	WeatherSim Ws(5);
	ExternalObservation Obs;
	Obs.bHasTemperature = true;
	Obs.TemperatureC = -3.0;
	Obs.bHasRegime = true;
	Obs.Regime = WeatherKind::Snow;
	Ws.ApplyObservation(Obs);
	for (int32_t I = 0; I < 6 * 60; ++I)
	{
		Cw.AdvanceGameSeconds(60.0);
		Ws.Tick(Cw, 60.0);
	}
	EXPECT_TRUE(Ws.GetState().SnowDepthCm > 2.0);
	EXPECT_TRUE(Ws.GetState().SnowFraction > 0.95);
	EXPECT_TRUE(ComputeWeatherEffects(Ws.GetState(), 1.0).RoadGrip < 0.5);
}

namespace
{
struct FakeProvider : IWeatherProvider
{
	int32_t Calls = 0;
	bool Poll(double, ExternalObservation& Out) override
	{
		++Calls;
		if (Calls != 1) return false;
		Out.bHasRegime = true;
		Out.Regime = WeatherKind::Fog;
		Out.bHasWind = true;
		Out.WindSpeedMs = 1.0;
		Out.WindDirectionDeg = 90.0;
		return true;
	}
};
} // namespace

TEST_CASE(Weather_ExternalProviderAndLightning)
{
	WorldClock C = ClockAt(10, 3, 5);
	WeatherSim W(11);
	FakeProvider P;
	W.SetProvider(&P);
	for (int32_t I = 0; I < 90; ++I)
	{
		C.AdvanceGameSeconds(60.0);
		W.Tick(C, 60.0);
	}
	EXPECT_TRUE(P.Calls > 1);
	EXPECT_TRUE(W.GetState().Regime == WeatherKind::Fog);
	EXPECT_TRUE(W.GetState().VisibilityM < 1000.0);

	WorldClock Cs = ClockAt(7, 20, 16);
	WeatherSim Ws(12);
	Ws.ForceRegime(WeatherKind::Thunderstorm, true);
	size_t Strikes = 0;
	bool bDelayOk = true;
	for (int32_t I = 0; I < 30; ++I)
	{
		Cs.AdvanceGameSeconds(10.0);
		Ws.Tick(Cs, 10.0);
		for (const LightningStrike& S : Ws.ConsumeStrikes())
		{
			++Strikes;
			bDelayOk = bDelayOk && std::fabs(S.ThunderDelayS - S.DistanceM / 343.0) < 1e-9;
		}
	}
	EXPECT_TRUE(Strikes > 5);
	EXPECT_TRUE(bDelayOk);
}
