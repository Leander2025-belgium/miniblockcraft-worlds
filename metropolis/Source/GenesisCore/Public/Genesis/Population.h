// Citizens with daily routines (work, shopping, eating, leisure, sleep, transit) and
// distance-based simulation tiers. Plans are deterministic per citizen and day, so the
// world can be re-created at any time without storing every NPC.
#pragma once

#include "Genesis/Common.h"
#include "Genesis/Weather.h"
#include <vector>

namespace genesis
{
enum class Archetype : uint8_t { OfficeWorker, ShopWorker, Student, Retiree, NightWorker, Tourist, Count };
enum class ActivityKind : uint8_t { Sleep, Home, Commute, Work, Study, Shop, Eat, Leisure, Count };
enum class TravelMode : uint8_t { Walk, Bike, Car, PublicTransport };
enum class PlaceKind : uint8_t { Home, Office, Shop, School, Restaurant, Park, Mall, Hotel, Club };

const char* ActivityName(ActivityKind K);

struct Citizen
{
	uint64_t Id = 0;
	Archetype Type = Archetype::OfficeWorker;
	int32_t HomePlace = 0;
	int32_t WorkPlace = 0;
	bool bOwnsCar = false;
};

struct Activity
{
	ActivityKind Kind = ActivityKind::Home;
	PlaceKind Place = PlaceKind::Home;
	double StartHour = 0.0; // may exceed 24 for activities that continue after midnight
	double EndHour = 0.0;
	TravelMode Mode = TravelMode::Walk; // for Commute
	bool bIndoor = true;
};

struct DailyPlan
{
	std::vector<Activity> Activities; // contiguous, covering [0, 24)
	const Activity* At(double Hour) const;
};

// Generates a citizen with archetype weights for a city district.
Citizen MakeCitizen(uint64_t WorldSeed, uint64_t Index);

// DayOfWeek: 0 = Monday .. 6 = Sunday. Weather shifts leisure indoors and travel to car/transit.
DailyPlan PlanDay(const Citizen& C, int64_t DayIndex, int32_t DayOfWeekIndex, const WeatherState& Weather);

// Level of detail of the simulation for one NPC.
enum class SimTier : uint8_t
{
	Full,     // skeletal animation, physics, perception, full navigation
	Reduced,  // animation LOD, simplified avoidance, 10 Hz updates
	Crowd,    // instanced / vertex-animated, no collision, 2 Hz
	Abstract  // not rendered; only the daily plan advances
};

struct SimTierSettings
{
	double FullRadiusM = 60.0;
	double ReducedRadiusM = 250.0;
	double CrowdRadiusM = 1200.0;
	double HysteresisM = 15.0;
	int32_t MaxFull = 60;      // hard budget so dense crowds never explode the frame time
	int32_t MaxReduced = 300;
};

SimTier ChooseTier(double DistanceM, SimTier Previous, const SimTierSettings& S);

// Applies the per-tier budgets: closest agents win. Distances and Previous are per agent.
std::vector<SimTier> AssignTiers(const std::vector<double>& Distances, const std::vector<SimTier>& Previous, const SimTierSettings& S);
} // namespace genesis
