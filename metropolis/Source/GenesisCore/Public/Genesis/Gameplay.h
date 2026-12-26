// Gameplay rules of METROPOLIS that do not depend on Unreal: the city directory (shops,
// dealers, police stations, homes with real street addresses), shopping, the vehicle
// dealership and owned garage, the property market, jobs and missions, wanted level and
// police pursuit on the road network, the smartphone and the world map.
//
// All money is integer cents (see Economy.h). Plan coordinates in metres (+X east, +Y north).
#pragma once

#include "Genesis/Economy.h"
#include "Genesis/Traffic.h"
#include "Genesis/VehicleSystems.h"
#include <map>
#include <string>
#include <vector>

namespace genesis
{
// Dutch money format: "1.234,50 VC" (negative: "-12,00 VC").
std::string FormatVc(Cents Amount);

// ---------------------------------------------------------------------------------
// City directory
enum class PoiKind : uint8_t
{
	Supermarket, Clothing, Electronics, Restaurant, Cafe, Dealership, RepairShop, FuelStation, Police, Hospital, Hotel,
	Station, Cinema, Nightclub, Mall, Bank, Home, Count
};
const char* PoiKindName(PoiKind K);

struct Poi
{
	int32_t Id = -1;
	PoiKind Kind = PoiKind::Supermarket;
	std::string Name;
	Vec2 Entrance;          // on the sidewalk in front of the building
	Vec2 Kerb;              // nearest point on the road (pick-up / parking)
	int32_t LotIndex = -1;
	std::string Street;
	int32_t HouseNumber = 0;
	double OpenHour = 0.0;  // local time; Open == Close means always open
	double CloseHour = 0.0;
	std::string Address() const; // "Ocean Boulevard 12"
};

class CityDirectory
{
public:
	static CityDirectory Build(const DistrictPlan& Plan, const RoadNetwork& Net);
	const std::vector<Poi>& Pois() const { return List; }
	std::vector<const Poi*> OfKind(PoiKind K) const;
	const Poi* Nearest(PoiKind K, const Vec2& P) const;
	// Case-insensitive search in names, streets and kinds ("politie", "ocean").
	std::vector<const Poi*> Search(const std::string& Text) const;
	static bool IsOpen(const Poi& P, double HourOfDay);
	std::string Validate(const DistrictPlan& Plan, const RoadNetwork& Net) const;

private:
	std::vector<Poi> List;
};

// ---------------------------------------------------------------------------------
// Shops
enum class ItemCategory : uint8_t { Food, Drink, Clothing, Electronics, Fuel, Repair, Ticket, Service };

struct ShopItem
{
	std::string Id;
	std::string Name;
	ItemCategory Category = ItemCategory::Food;
	Cents Price = 0;
};

const std::vector<ShopItem>& Catalog(PoiKind Shop);

class Inventory
{
public:
	void Add(const std::string& Id, int32_t Count = 1) { Items[Id] += Count; }
	bool Remove(const std::string& Id, int32_t Count = 1);
	int32_t Count(const std::string& Id) const;
	const std::map<std::string, int32_t>& All() const { return Items; }

private:
	std::map<std::string, int32_t> Items;
};

enum class ShopResult : uint8_t { Ok, Closed, UnknownItem, InsufficientFunds, InvalidQuantity };
ShopResult BuyItem(Wallet& W, Inventory& Inv, const Poi& Shop, const std::string& ItemId, int32_t Quantity, double HourOfDay,
	double GameTimeS);

// ---------------------------------------------------------------------------------
// Owned vehicles and the dealership
struct OwnedVehicle
{
	std::string VehicleId;   // spec id, e.g. "vehicle.zenvo_gt"
	std::string Plate;       // "GI-123-AB"
	double Odometer = 0.0;
	double FuelFraction = 1.0;
	double DamageZones[4] = {0, 0, 0, 0};
	double EngineDamage = 0.0;
	Vec2 ParkedAt;
	bool bImpounded = false;
};

class Garage
{
public:
	const std::vector<OwnedVehicle>& Vehicles() const { return List; }
	OwnedVehicle* Find(const std::string& Plate);
	std::vector<OwnedVehicle>& Mutable() { return List; }

	// Buys a new vehicle; the plate is derived from the ledger id so it is unique and stable.
	TxResult Buy(Wallet& W, const VehicleSpec& S, const Poi& Dealer, double GameTimeS, std::string* OutPlate = nullptr);
	// Sells for the resale value (55% of the list price, minus repair costs of the damage).
	TxResult Sell(Wallet& W, const std::string& Plate, double GameTimeS);
	Cents ResaleValue(const OwnedVehicle& V) const;
	// Pays the repair shop and restores the vehicle.
	TxResult Repair(Wallet& W, const std::string& Plate, double GameTimeS);
	// Recovers an impounded vehicle (towing + storage fee).
	TxResult Recover(Wallet& W, const std::string& Plate, double GameTimeS);

private:
	std::vector<OwnedVehicle> List;
	int32_t Serial = 0;
};

// ---------------------------------------------------------------------------------
// Property
struct PropertyListing
{
	std::string Id;          // "property.<lot>_<unit>"
	int32_t LotIndex = -1;
	std::string Title;       // "Appartement 4B, Marina"
	std::string Address;
	int32_t Floor = 0;
	int32_t Bedrooms = 1;
	double AreaM2 = 60.0;
	Cents Price = 0;
	Cents MonthlyCharges = 0;
	Vec2 Entrance;
	Zone LotZone = Zone::Residential;
};

class PropertyMarket
{
public:
	static PropertyMarket Build(const DistrictPlan& Plan, const CityDirectory& Dir);
	const std::vector<PropertyListing>& Listings() const { return List; }
	const PropertyListing* Find(const std::string& Id) const;
	std::vector<const PropertyListing*> Affordable(Cents Budget) const;
	TxResult Buy(Wallet& W, const std::string& Id, double GameTimeS);
	TxResult Sell(Wallet& W, const std::string& Id, double GameTimeS); // 92% of the price (fees)
	const std::string& HomeId() const { return Home; }
	bool SetHome(const Wallet& W, const std::string& Id);

private:
	std::vector<PropertyListing> List;
	std::string Home;
};

// ---------------------------------------------------------------------------------
// Missions and jobs
enum class ObjectiveKind : uint8_t
{
	GoTo,        // reach the area (on foot or by car)
	StopAt,      // come to a stop in the area (pick-up, drop-off, bus stop)
	Dwell,       // stay stopped in the area for DwellS seconds (passengers boarding)
	LoseWanted,  // get rid of the police
};

struct Objective
{
	ObjectiveKind Kind = ObjectiveKind::GoTo;
	Vec2 Target;
	double RadiusM = 12.0;
	double DwellS = 0.0;
	std::string Text;       // shown on the HUD and the phone
};

enum class MissionKind : uint8_t { Story, Taxi, Delivery, BusShift, Errand };
enum class MissionState : uint8_t { Offered, Active, Completed, Failed };

struct Mission
{
	uint32_t Id = 0;
	MissionKind Kind = MissionKind::Errand;
	std::string Title;
	std::string Giver;      // contact in the phone
	std::vector<Objective> Objectives;
	Cents Reward = 0;       // base pay
	double TimeLimitS = 0.0; // 0 = none
	bool bNeedsVehicle = false;
	bool bFragileCargo = false; // damage while active reduces the pay
	std::string Profession;     // wage table entry for jobs
	// Runtime
	MissionState State = MissionState::Offered;
	size_t Current = 0;
	double ElapsedS = 0.0;
	double DwellTimer = 0.0;
	double DamageTaken = 0.0;
	std::string FailReason;
	Cents Paid = 0;
};

struct PlayerSnapshot
{
	Vec2 Position;
	double SpeedMs = 0.0;
	bool bInVehicle = false;
	double VehicleCondition = 1.0; // 1 new .. 0 wreck
	int32_t WantedStars = 0;
	bool bArrested = false;
};

struct MissionEvent
{
	enum class Type : uint8_t { ObjectiveDone, Completed, Failed } What = Type::ObjectiveDone;
	uint32_t MissionId = 0;
	std::string Text;
	Cents Pay = 0;
};

class MissionSystem
{
public:
	uint32_t Offer(Mission M);
	bool Accept(uint32_t Id, const PlayerSnapshot& P);
	void Abandon(uint32_t Id);
	// Advances the active mission. Pays through the wallet on completion.
	std::vector<MissionEvent> Tick(double Dt, const PlayerSnapshot& P, Wallet& W, double GameTimeS);
	const Mission* Active() const;
	const Mission* Find(uint32_t Id) const;
	const std::vector<Mission>& All() const { return List; }
	int32_t CompletedCount(MissionKind K) const;

private:
	std::vector<Mission> List;
	uint32_t NextId = 1;
	int32_t ActiveIndex = -1;
	double LastCondition = 1.0;
};

// Mission generators (deterministic for a given Rng state).
Mission MakeTaxiFare(const CityDirectory& Dir, const RoadNetwork& Net, Rng& R, const Vec2& Near);
Mission MakeDelivery(const CityDirectory& Dir, const RoadNetwork& Net, Rng& R, const Vec2& Near);
Mission MakeBusShift(const CityDirectory& Dir, const RoadNetwork& Net, Rng& R, int32_t Stops);
std::vector<Mission> StoryMissions(const CityDirectory& Dir);

// Taxi fare: 3,50 VC flag fall + 2,10 VC per km + 0,40 VC per minute of the estimated trip.
Cents TaxiFare(double DistanceM, double EtaS);

// ---------------------------------------------------------------------------------
// Wanted level and police
enum class Offence : uint8_t { Speeding, RedLight, HitVehicle, HitPedestrian, VehicleTheft, HitPolice, Evading };
const char* OffenceNameNl(Offence O);

struct Fine
{
	Offence What = Offence::Speeding;
	Cents Amount = 0;
	double GameTimeS = 0.0;
	std::string Text;
};

class WantedSystem
{
public:
	// Reports an offence. Witnessed by police (or a camera for traffic offences) it counts;
	// otherwise only serious ones raise the level (bystanders call it in).
	void Report(Offence O, const Vec2& Where, bool bPoliceWitness, double GameTimeS, double OverLimitKmh = 0.0);
	// bSeen: any police unit has the player in sight this tick.
	void Tick(double Dt, const Vec2& PlayerPos, bool bSeen);
	int32_t Stars() const { return StarCount; }
	double Heat() const { return HeatValue; }
	const Vec2& LastKnown() const { return Known; }
	double SearchRadiusM() const { return 80.0 + 70.0 * StarCount; }
	double CooldownS() const { return StarCount == 0 ? 0.0 : 25.0 + 18.0 * StarCount; }
	double UnseenS() const { return Unseen; }
	std::vector<Fine>& PendingFines() { return Fines; }
	void Clear();

private:
	void SetHeat(double H);
	double HeatValue = 0.0;
	int32_t StarCount = 0;
	Vec2 Known;
	double Unseen = 0.0;
	std::vector<Fine> Fines;
};

enum class PoliceState : uint8_t { Patrol, Respond, Pursue, Search };

struct PoliceUnit
{
	int32_t Id = 0;
	int32_t Edge = -1;
	double S = 0.0;
	double V = 0.0;
	std::vector<int32_t> Path;
	size_t PathPos = 0;
	PoliceState State = PoliceState::Patrol;
	bool bSeesPlayer = false;
	Vec2 Pos;
	double RetargetS = 0.0;
};

struct PursuitOutcome
{
	bool bBusted = false;
	bool bEscaped = false;
	Cents Fine = 0;
	Vec2 ReleasedAt; // police station
};

class PoliceDispatch
{
public:
	PoliceDispatch(const RoadNetwork& InNet, const CityDirectory& Dir, uint64_t Seed);
	// Moves the units, decides who sees the player, applies arrests. Returns events this tick.
	PursuitOutcome Tick(double Dt, WantedSystem& Wanted, const Vec2& PlayerPos, double PlayerSpeedMs, Wallet& W,
		double GameTimeS);
	const std::vector<PoliceUnit>& Units() const { return UnitList; }
	int32_t DesiredUnits(int32_t Stars) const { return Stars == 0 ? 2 : (std::min)(2 + 2 * Stars, 10); }
	// Line of sight in the street grid: close by, or along the same straight street.
	bool CanSee(const Vec2& From, int32_t FromEdge, const Vec2& Target) const;

private:
	void Spawn(const Vec2& AwayFrom, bool bPatrol);
	void Retarget(PoliceUnit& U, const Vec2& Goal);
	const RoadNetwork& Roads;
	const CityDirectory& Directory;
	Rng R;
	std::vector<PoliceUnit> UnitList;
	int32_t NextId = 1;
	double BustTimer = 0.0;
	int32_t PrevStars = 0;
};

// ---------------------------------------------------------------------------------
// Smartphone
enum class PhoneApp : uint8_t { Map, Gps, Bank, Messages, Jobs, Dealer, Property, Weather, Transit, Camera, Settings, Count };
const char* PhoneAppNameNl(PhoneApp A);

struct PhoneMessage
{
	std::string From;
	std::string Text;
	double GameTimeS = 0.0;
	bool bRead = false;
	uint32_t MissionId = 0; // 0 = plain message
};

class Phone
{
public:
	void Receive(PhoneMessage M);
	int32_t Unread() const;
	void MarkAllRead();
	const std::vector<PhoneMessage>& Inbox() const { return Messages; }
	// Bank app: balance and the latest transactions, newest first, already formatted.
	static std::vector<std::string> BankLines(const Wallet& W, size_t MaxLines);
	// Fines arriving by post: paid from the wallet, a message per fine.
	void DeliverFines(std::vector<Fine>& Fines, Wallet& W);
	double Battery = 1.0;
	void Tick(double GameDt, bool bScreenOn); // a charge lasts ~30 game hours idle, ~8 with the screen on

private:
	std::vector<PhoneMessage> Messages;
};

// ---------------------------------------------------------------------------------
// World map
struct MapLabel
{
	std::string Text;
	Vec2 Pos;
	double AngleDeg = 0.0; // text along the street
	int32_t Priority = 0;  // 0 = always, higher = only when zoomed in
};

class WorldMap
{
public:
	static WorldMap Build(const DistrictPlan& Plan, const RoadNetwork& Net, const CityDirectory& Dir);
	Rect Bounds() const { return World; }
	// Normalised map coordinates: (0,0) = north-west corner, (1,1) = south-east (image space).
	Vec2 ToMap(const Vec2& P) const;
	Vec2 ToWorld(const Vec2& M) const;
	const std::vector<MapLabel>& StreetLabels() const { return Streets; }
	const std::vector<MapLabel>& ZoneLabels() const { return Zones; }
	// Waypoint and its GPS route from the player.
	GpsRoute SetWaypoint(const Vec2& From, const Vec2& To);
	const GpsRoute& Route() const { return Current; }
	void ClearWaypoint() { Current = GpsRoute{}; }

private:
	const RoadNetwork* NetPtr = nullptr;
	Rect World;
	std::vector<MapLabel> Streets;
	std::vector<MapLabel> Zones;
	GpsRoute Current;
};
} // namespace genesis
