// Game calendar, time of day and astronomical sun position for GreenIsland.
#pragma once

#include "Genesis/Common.h"

namespace genesis
{
struct CivilDate
{
	int32_t Year = 2027;
	int32_t Month = 1; // 1..12
	int32_t Day = 1;   // 1..31
};

struct CivilDateTime
{
	CivilDate Date;
	int32_t Hour = 0;
	int32_t Minute = 0;
	double Second = 0.0;
};

enum class Season : uint8_t { Winter, Spring, Summer, Autumn };
const char* SeasonName(Season S);

// Days since 1970-01-01 for a proleptic Gregorian date (H. Hinnant's algorithm).
int64_t DaysFromCivil(const CivilDate& D);
CivilDate CivilFromDays(int64_t Days);
int32_t DayOfYear(const CivilDate& D); // 1..366
int32_t DayOfWeek(int64_t DaysSinceEpoch); // 0 = Monday .. 6 = Sunday
Season SeasonOf(const CivilDate& D); // meteorological seasons, northern hemisphere

// Geographic constants of GreenIsland (fictional North Sea island).
struct GeoLocation
{
	double LatitudeDeg = 52.40;  // Munkbay
	double LongitudeDeg = 3.90;
	double UtcOffsetHours = 1.0; // GreenIsland Standard Time (no DST in phase 1)
};

struct SunPosition
{
	double ElevationDeg = 0.0; // above horizon, refraction-corrected
	double AzimuthDeg = 0.0;   // 0 = north, clockwise
	double DeclinationDeg = 0.0;
	double EquationOfTimeMin = 0.0;
};

// NOAA solar position algorithm. UnixSecondsUtc = seconds since 1970-01-01 UTC.
SunPosition ComputeSunPosition(double UnixSecondsUtc, double LatitudeDeg, double LongitudeDeg);

// Simulation clock. Time is stored as local seconds since 1970-01-01 (GreenIsland time).
class WorldClock
{
public:
	WorldClock();

	void SetLocation(const GeoLocation& Loc) { Location = Loc; }
	const GeoLocation& GetLocation() const { return Location; }

	void SetDateTime(const CivilDateTime& Local);
	CivilDateTime GetDateTime() const;

	// Game seconds per real second. 30 = one game day lasts 48 real minutes.
	void SetTimeScale(double Scale) { TimeScale = (std::max)(0.0, Scale); }
	double GetTimeScale() const { return TimeScale; }
	void SetPaused(bool bInPaused) { bPaused = bInPaused; }
	bool IsPaused() const { return bPaused; }

	// Advances by RealDeltaSeconds * TimeScale; returns the game seconds advanced.
	double Advance(double RealDeltaSeconds);
	void AdvanceGameSeconds(double GameSeconds) { LocalSeconds += GameSeconds; }

	double GetLocalSeconds() const { return LocalSeconds; }
	void SetLocalSeconds(double S) { LocalSeconds = S; }
	double GetUtcSeconds() const { return LocalSeconds - Location.UtcOffsetHours * 3600.0; }
	double GetHourOfDay() const; // 0..24 (fractional)
	int64_t GetDayIndex() const; // days since epoch, local
	Season GetSeason() const { return SeasonOf(GetDateTime().Date); }

	SunPosition GetSun() const { return ComputeSunPosition(GetUtcSeconds(), Location.LatitudeDeg, Location.LongitudeDeg); }

	// Direct sunlight scale 0..1 (0 below -4 deg civil twilight, smooth sunrise/sunset).
	double GetDaylightFactor() const;

private:
	GeoLocation Location;
	double LocalSeconds = 0.0;
	double TimeScale = 30.0;
	bool bPaused = false;
};
} // namespace genesis
