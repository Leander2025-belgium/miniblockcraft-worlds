#include "Genesis/WorldClock.h"

namespace genesis
{
const char* SeasonName(Season S)
{
	switch (S)
	{
	case Season::Winter: return "Winter";
	case Season::Spring: return "Spring";
	case Season::Summer: return "Summer";
	case Season::Autumn: return "Autumn";
	}
	return "?";
}

int64_t DaysFromCivil(const CivilDate& D)
{
	const int64_t Y = int64_t(D.Year) - (D.Month <= 2 ? 1 : 0);
	const int64_t Era = (Y >= 0 ? Y : Y - 399) / 400;
	const int64_t Yoe = Y - Era * 400;
	const int64_t Mp = (D.Month + 9) % 12; // March = 0
	const int64_t Doy = (153 * Mp + 2) / 5 + D.Day - 1;
	const int64_t Doe = Yoe * 365 + Yoe / 4 - Yoe / 100 + Doy;
	return Era * 146097 + Doe - 719468;
}

CivilDate CivilFromDays(int64_t Z)
{
	Z += 719468;
	const int64_t Era = (Z >= 0 ? Z : Z - 146096) / 146097;
	const int64_t Doe = Z - Era * 146097;
	const int64_t Yoe = (Doe - Doe / 1460 + Doe / 36524 - Doe / 146096) / 365;
	const int64_t Doy = Doe - (365 * Yoe + Yoe / 4 - Yoe / 100);
	const int64_t Mp = (5 * Doy + 2) / 153;
	CivilDate Out;
	Out.Day = int32_t(Doy - (153 * Mp + 2) / 5 + 1);
	Out.Month = int32_t(Mp < 10 ? Mp + 3 : Mp - 9);
	Out.Year = int32_t(Yoe + Era * 400 + (Out.Month <= 2 ? 1 : 0));
	return Out;
}

int32_t DayOfYear(const CivilDate& D)
{
	CivilDate Jan1{D.Year, 1, 1};
	return int32_t(DaysFromCivil(D) - DaysFromCivil(Jan1)) + 1;
}

int32_t DayOfWeek(int64_t DaysSinceEpoch)
{
	// 1970-01-01 was a Thursday (index 3 with Monday = 0).
	int64_t W = (DaysSinceEpoch + 3) % 7;
	if (W < 0) W += 7;
	return int32_t(W);
}

Season SeasonOf(const CivilDate& D)
{
	if (D.Month == 12 || D.Month <= 2) return Season::Winter;
	if (D.Month <= 5) return Season::Spring;
	if (D.Month <= 8) return Season::Summer;
	return Season::Autumn;
}

SunPosition ComputeSunPosition(double UnixSecondsUtc, double LatitudeDeg, double LongitudeDeg)
{
	// NOAA General Solar Position (Spencer/Meeus based), accurate to ~0.1 deg for 1950..2050.
	const double JulianDay = UnixSecondsUtc / 86400.0 + 2440587.5;
	const double T = (JulianDay - 2451545.0) / 36525.0;

	const double L0 = WrapDegrees(280.46646 + T * (36000.76983 + T * 0.0003032));
	const double M = 357.52911 + T * (35999.05029 - 0.0001537 * T);
	const double E = 0.016708634 - T * (0.000042037 + 0.0000001267 * T);
	const double Mr = DegToRad(M);
	const double C = std::sin(Mr) * (1.914602 - T * (0.004817 + 0.000014 * T)) + std::sin(2 * Mr) * (0.019993 - 0.000101 * T) +
		std::sin(3 * Mr) * 0.000289;
	const double TrueLong = L0 + C;
	const double Omega = 125.04 - 1934.136 * T;
	const double Lambda = TrueLong - 0.00569 - 0.00478 * std::sin(DegToRad(Omega));
	const double Eps0 = 23.0 + (26.0 + (21.448 - T * (46.815 + T * (0.00059 - T * 0.001813))) / 60.0) / 60.0;
	const double Eps = Eps0 + 0.00256 * std::cos(DegToRad(Omega));
	const double Decl = RadToDeg(std::asin(std::sin(DegToRad(Eps)) * std::sin(DegToRad(Lambda))));

	const double Y = std::pow(std::tan(DegToRad(Eps / 2.0)), 2);
	const double L0r = DegToRad(L0);
	const double EqTime = 4.0 * RadToDeg(Y * std::sin(2 * L0r) - 2 * E * std::sin(Mr) + 4 * E * Y * std::sin(Mr) * std::cos(2 * L0r) -
		0.5 * Y * Y * std::sin(4 * L0r) - 1.25 * E * E * std::sin(2 * Mr));

	const double MinutesUtc = std::fmod(UnixSecondsUtc, 86400.0) / 60.0;
	double TrueSolarTime = std::fmod(MinutesUtc + EqTime + 4.0 * LongitudeDeg, 1440.0);
	if (TrueSolarTime < 0) TrueSolarTime += 1440.0;
	double HourAngle = TrueSolarTime / 4.0 - 180.0;

	const double LatR = DegToRad(LatitudeDeg);
	const double DeclR = DegToRad(Decl);
	const double CosZenith = Clamp(std::sin(LatR) * std::sin(DeclR) + std::cos(LatR) * std::cos(DeclR) * std::cos(DegToRad(HourAngle)), -1.0, 1.0);
	const double Zenith = RadToDeg(std::acos(CosZenith));
	double Elevation = 90.0 - Zenith;

	// Atmospheric refraction (NOAA approximation).
	double Refraction = 0.0;
	if (Elevation <= 85.0)
	{
		const double Te = std::tan(DegToRad(Elevation));
		if (Elevation > 5.0)
			Refraction = 58.1 / Te - 0.07 / (Te * Te * Te) + 0.000086 / std::pow(Te, 5);
		else if (Elevation > -0.575)
			Refraction = 1735.0 + Elevation * (-518.2 + Elevation * (103.4 + Elevation * (-12.79 + Elevation * 0.711)));
		else
			Refraction = -20.772 / Te;
		Refraction /= 3600.0;
	}
	Elevation += Refraction;

	// Azimuth from north, clockwise.
	const double ZenR = DegToRad(Zenith);
	double Azimuth = 0.0;
	const double Denom = std::cos(LatR) * std::sin(ZenR);
	if (std::fabs(Denom) > 1e-9)
	{
		const double CosAz = Clamp((std::sin(LatR) * std::cos(ZenR) - std::sin(DeclR)) / Denom, -1.0, 1.0);
		const double Az = RadToDeg(std::acos(CosAz));
		Azimuth = HourAngle > 0.0 ? WrapDegrees(Az + 180.0) : WrapDegrees(540.0 - Az);
	}
	else
	{
		Azimuth = LatitudeDeg > 0.0 ? 180.0 : 0.0;
	}

	SunPosition Out;
	Out.ElevationDeg = Elevation;
	Out.AzimuthDeg = Azimuth;
	Out.DeclinationDeg = Decl;
	Out.EquationOfTimeMin = EqTime;
	return Out;
}

WorldClock::WorldClock()
{
	CivilDateTime Start;
	Start.Date = CivilDate{2027, 6, 1};
	Start.Hour = 9;
	SetDateTime(Start);
}

void WorldClock::SetDateTime(const CivilDateTime& Local)
{
	LocalSeconds = double(DaysFromCivil(Local.Date)) * 86400.0 + Local.Hour * 3600.0 + Local.Minute * 60.0 + Local.Second;
}

CivilDateTime WorldClock::GetDateTime() const
{
	const int64_t Day = GetDayIndex();
	double Rem = LocalSeconds - double(Day) * 86400.0;
	CivilDateTime Out;
	Out.Date = CivilFromDays(Day);
	Out.Hour = int32_t(Rem / 3600.0);
	Rem -= Out.Hour * 3600.0;
	Out.Minute = int32_t(Rem / 60.0);
	Out.Second = Rem - Out.Minute * 60.0;
	return Out;
}

double WorldClock::Advance(double RealDeltaSeconds)
{
	if (bPaused || RealDeltaSeconds <= 0.0) return 0.0;
	const double Game = RealDeltaSeconds * TimeScale;
	LocalSeconds += Game;
	return Game;
}

int64_t WorldClock::GetDayIndex() const
{
	return int64_t(std::floor(LocalSeconds / 86400.0));
}

double WorldClock::GetHourOfDay() const
{
	return (LocalSeconds - double(GetDayIndex()) * 86400.0) / 3600.0;
}

double WorldClock::GetDaylightFactor() const
{
	return SmoothStep(-4.0, 6.0, GetSun().ElevationDeg);
}
} // namespace genesis
