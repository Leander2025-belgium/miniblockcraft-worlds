// One object that holds the living city: the district plan, the road and sidewalk networks,
// the traffic simulation, public transport with Munkbay Centraal in 3D, the address book, the
// property and vehicle markets, jobs and missions, wanted level and police, the phone and the
// map. The Unreal layer owns one CityRuntime per world and only turns its state into actors;
// everything it decides is decided here, where the standalone tests can check it.
//
// Plan coordinates in metres: +X east, +Y north (GenesisConv converts to Unreal).
#pragma once

#include "Genesis/Gameplay.h"
#include "Genesis/Interior.h"
#include "Genesis/StationLayout.h"
#include "Genesis/Traffic.h"
#include "Genesis/Transit.h"
#include <memory>
#include <string>
#include <vector>

namespace genesis
{
struct CityRuntimeSettings
{
	DistrictSpec District;
	int32_t Vehicles = 400;
	int32_t Pedestrians = 600;
	uint64_t Seed = 2027;
	int32_t HollowFloors = 3;     // enterable floors per building (interiors)
	int32_t JobOffersPerKind = 3; // taxi fares and deliveries offered at a time
};

// What the Unreal layer tells the runtime about the player every frame.
struct PlayerFrame
{
	Vec2 Position;
	Vec2 Velocity;               // m/s in plan coordinates
	bool bInVehicle = false;
	double VehicleCondition = 1.0;
	bool bPhoneScreenOn = false;
	bool bCollidedWithVehicle = false;    // set for one frame by the physics layer
	bool bCollidedWithPedestrian = false;
	bool bDrivesStolenVehicle = false;
	bool bRanRedLight = false;            // detected by the Unreal layer at a stop line
};

struct RuntimeEvents
{
	std::vector<MissionEvent> Missions;
	PursuitOutcome Pursuit;
	std::vector<std::string> Notifications; // short lines for the HUD ("Boete: te snel, 120,00 VC")
};

class CityRuntime
{
public:
	explicit CityRuntime(const CityRuntimeSettings& InSettings = {});
	CityRuntime(const CityRuntime&) = delete;
	CityRuntime& operator=(const CityRuntime&) = delete;

	// Every consistency check of the parts: district, roads, address book, timetable, station.
	std::string Validate() const;

	// Advances traffic, police and missions by Dt seconds of simulated physical time (cars and
	// people move at real speeds; mission timers are in these seconds). GameTimeS is the clock
	// for timestamps; ClockScale (game seconds per real second) only drives the phone battery.
	RuntimeEvents Tick(double Dt, const PlayerFrame& Player, Wallet& W, double GameTimeS, const TrafficConditions& C = {},
		double ClockScale = 1.0);

	// Fresh taxi fares and deliveries near a point (replaces offers that were not accepted).
	void RefreshJobOffers(const Vec2& Near);
	uint32_t OfferBusShift(int32_t Stops);
	std::vector<const Mission*> OpenOffers() const;

	// Enterable building for one lot (design, shell mesh, interior), built on demand.
	EnterableBuilding BuildLot(int32_t LotIndex) const;
	// Plan position of the station's local frame origin (centre of the station footprint).
	Vec2 StationOrigin() const { return Station.GetFootprint().Center(); }

	const CityRuntimeSettings& Settings() const { return Config; }
	const DistrictPlan& Plan() const { return DistrictData; }
	const RoadNetwork& Roads() const { return Net; }
	const SidewalkGraph& Sidewalks() const { return Walk; }
	const CitySim& Traffic() const { return *Sim; }
	const Timetable& Transit() const { return Times; }
	const StationLayout& Centraal() const { return Station; }
	const CityDirectory& Directory() const { return Dir; }
	PropertyMarket& Property() { return Market; }
	const PropertyMarket& Property() const { return Market; }
	Garage& Vehicles() { return OwnGarage; }
	Inventory& Items() { return Bag; }
	MissionSystem& Missions() { return Jobs; }
	const MissionSystem& Missions() const { return Jobs; }
	WantedSystem& Wanted() { return WantedLevel; }
	const WantedSystem& Wanted() const { return WantedLevel; }
	const PoliceDispatch& Police() const { return *Cops; }
	Phone& GetPhone() { return Handset; }
	WorldMap& Map() { return MapData; }
	const WorldMap& Map() const { return MapData; }
	int32_t SpeedingTickets() const { return Tickets; }

private:
	void ReportOffences(const PlayerFrame& P, double GameTimeS, RuntimeEvents& Out);

	CityRuntimeSettings Config;
	DistrictPlan DistrictData;
	RoadNetwork Net;
	SidewalkGraph Walk;
	std::unique_ptr<CitySim> Sim;
	Timetable Times;
	StationLayout Station;
	CityDirectory Dir;
	PropertyMarket Market;
	Garage OwnGarage;
	Inventory Bag;
	MissionSystem Jobs;
	WantedSystem WantedLevel;
	std::unique_ptr<PoliceDispatch> Cops;
	Phone Handset;
	WorldMap MapData;
	Rng Random;
	std::vector<uint32_t> OfferIds;
	double SpeedingCooldown = 0.0;
	int32_t Tickets = 0;
};
} // namespace genesis
