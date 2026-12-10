// Living streets: a lane-level road network built from the district plan, street names, GPS
// routing with turn-by-turn instructions, and a persistent city simulation of cars, buses and
// pedestrians (Intelligent Driver Model car following, signalised and priority junctions,
// pedestrian crossings). Agents never despawn; the Unreal layer only decides which of them get
// a full actor (near the camera), an instanced mesh (mid range) or nothing (far away).
//
// Plan coordinates in metres: +X east, +Y north. Right-hand traffic.
#pragma once

#include "Genesis/District.h"
#include "Genesis/TrafficSignal.h"
#include <memory>
#include <string>
#include <vector>

namespace genesis
{
struct NetNode
{
	Vec2 P;
	std::vector<int32_t> In, Out; // directed edge indices
	int32_t Signal = -1;          // index into the simulation's controllers, -1 = priority junction
	double Setback = 0.0;         // distance from node centre to the stop lines
};

struct NetEdge
{
	int32_t From = -1, To = -1;
	int32_t Segment = -1;
	int32_t Reverse = -1;        // edge in the opposite direction
	RoadClass Class = RoadClass::Street;
	int32_t Lanes = 1;
	double SpeedLimitMs = 13.9;
	double MedianM = 0.0;
	Vec2 Dir;                    // unit vector From -> To
	Vec2 A, B;                   // centre-line points at the stop lines
	double LengthM = 0.0;        // drivable length between the stop lines
	int32_t Street = -1;
	bool bTram = false;
};

enum class Turn : uint8_t { Straight, Left, Right, UTurn };
const char* TurnNameNl(Turn T);

struct GpsStep
{
	Turn Action = Turn::Straight;
	std::string Street;   // street you turn into
	double AtDistanceM = 0.0; // along the route from the start
	Vec2 Where;
	std::string Text;     // "Over 250 m linksaf de Palmlaan in"
};

struct GpsRoute
{
	bool bFound = false;
	std::vector<int32_t> Edges;
	std::vector<Vec2> Polyline;
	std::vector<GpsStep> Steps; // last step: arrival
	double DistanceM = 0.0;
	double EtaS = 0.0;
};

class RoadNetwork
{
public:
	static RoadNetwork FromDistrict(const DistrictPlan& Plan);

	const std::vector<NetNode>& Nodes() const { return NodeList; }
	const std::vector<NetEdge>& Edges() const { return EdgeList; }
	const std::vector<std::string>& StreetNames() const { return Streets; }

	// Position of a lane at distance S along an edge (lane 0 = next to the centre line).
	Vec2 LanePoint(int32_t Edge, int32_t Lane, double S) const;
	double LaneOffset(int32_t Edge, int32_t Lane) const;
	Turn Classify(int32_t InEdge, int32_t OutEdge) const;
	Leg LegToward(int32_t Node, int32_t OtherNode) const;
	int32_t NearestEdge(const Vec2& P, double* OutS = nullptr) const;

	// Fastest route (A*, time costs incl. turn penalties) between two edges, inclusive.
	std::vector<int32_t> Route(int32_t FromEdge, int32_t ToEdge) const;
	GpsRoute PlanRoute(const Vec2& From, const Vec2& To) const;

	std::string Validate() const; // strongly connected, positive lengths, consistent reverses

private:
	std::vector<NetNode> NodeList;
	std::vector<NetEdge> EdgeList;
	std::vector<std::string> Streets;
};

// ---------------------------------------------------------------------------------------------
// Pedestrian network: sidewalk rings around blocks + crossings at junctions.
// ---------------------------------------------------------------------------------------------
struct WalkEdge
{
	int32_t A = -1, B = -1;
	double LengthM = 0.0;
	bool bCrossing = false;
	int32_t RoadNode = -1; // junction the crossing belongs to (-1 = mid-block zebra)
	Leg CrossedLeg = Leg::North;
};

struct SidewalkGraph
{
	std::vector<Vec2> Nodes;
	std::vector<WalkEdge> Edges;
	std::vector<std::vector<int32_t>> Adjacent; // edge indices per node
	std::vector<int32_t> Component;
	static SidewalkGraph FromDistrict(const DistrictPlan& Plan, const RoadNetwork& Net);
};

// ---------------------------------------------------------------------------------------------
// Simulation
// ---------------------------------------------------------------------------------------------
enum class VehicleKind : uint8_t { Car, Taxi, Van, Bus, Scooter };

struct SimVehicle
{
	uint32_t Id = 0;
	VehicleKind Kind = VehicleKind::Car;
	double LengthM = 4.5;
	double DesireFactor = 1.0;
	// On an edge...
	int32_t Edge = -1;
	int32_t Lane = 0;
	double S = 0.0;        // front bumper, metres from the edge start
	// ...or crossing a junction.
	bool bInJunction = false;
	bool bReserved = false; // holds a slot in the junction ahead (committed to go)
	// The reservation stays until the rear bumper has left the junction box.
	int32_t ResNode = -1, ResGroup = -1, ResExitEdge = -1, ResExitLane = 0;
	int32_t InEdge = -1, InLane = 0;
	Leg ResInLeg = Leg::North, ResOutLeg = Leg::North;
	int32_t Node = -1;
	int32_t NextEdge = -1, NextLane = 0;
	double JS = 0.0, JLength = 0.0;
	int32_t Group = -1;    // signal group of the current/next movement
	Vec2 J0, J1, J2;       // quadratic Bezier through the junction
	double V = 0.0, Accel = 0.0;
	double WaitS = 0.0;
	std::vector<int32_t> Path;
	size_t PathPos = 0;
	int8_t Indicator = 0;  // -1 left, +1 right
	bool bBraking = false;
	uint32_t Trips = 0;
};

struct SimPedestrian
{
	uint32_t Id = 0;
	int32_t Edge = -1;
	bool bForward = true;
	double S = 0.0;
	double SpeedMs = 1.35;
	double Lateral = 0.0;  // offset across the sidewalk
	std::vector<int32_t> Route; // walk edges still to go (front = current)
	bool bWaiting = false;
	double WaitS = 0.0;
	uint32_t Trips = 0;
};

struct Pose2
{
	Vec2 P;
	double HeadingDeg = 0.0; // plan angle (0 = east, 90 = north)
};

struct TrafficConditions
{
	double SpeedFactor = 1.0;     // from ComputeWeatherEffects
	double HeadwayFactor = 1.0;
	double PedestrianDensity = 1.0;
};

struct CitySimSettings
{
	int32_t Vehicles = 400;
	int32_t Pedestrians = 600;
	uint64_t Seed = 2027;
};

struct CitySimStats
{
	double MinGapM = 1e9;          // smallest bumper-to-bumper gap ever seen in one lane
	int32_t RedLightEntries = 0;   // vehicles entering a junction on red
	int32_t ConflictingEntries = 0;
	int32_t UnsafeCrossings = 0;   // pedestrians starting to cross against the rules
	double MinPedVehicleM = 1e9;   // closest pedestrian-on-crossing to vehicle-centre distance
	uint64_t VehicleTrips = 0, PedestrianTrips = 0;
	double MaxWaitS = 0.0;
	int32_t MaxQueue = 0;
	double MeanSpeedMs = 0.0;
	int32_t Reroutes = 0;
};

class CitySim
{
public:
	CitySim(const RoadNetwork& InNet, const SidewalkGraph& InWalk, const CitySimSettings& InSettings);

	void Tick(double DeltaS, const TrafficConditions& C = {});

	// The player's own vehicle / body: AI vehicles brake for it, pedestrians step aside.
	void SetPlayerObstacle(bool bActive, const Vec2& P = {}, const Vec2& Velocity = {});

	const std::vector<SimVehicle>& GetVehicles() const { return Cars; }
	const std::vector<SimPedestrian>& GetPedestrians() const { return Peds; }
	Pose2 VehiclePose(size_t Index) const;
	Pose2 PedestrianPose(size_t Index) const;
	SignalAspect AspectFor(int32_t Node, int32_t Group) const;
	const CitySimStats& GetStats() const { return Stats; }
	// Why a vehicle at a stop line cannot enter (debug overlay / tests); "" if it could.
	std::string WhyBlocked(size_t Index) const;
	double GetTime() const { return Time; }
	const RoadNetwork& Net() const { return NetRef; }

private:
	struct JunctionState
	{
		std::vector<int32_t> Users;       // vehicles holding a reservation or crossing
		int32_t CrossingPeds[4] = {0, 0, 0, 0};
		bool VehicleWaits[4] = {false, false, false, false}; // a stopped vehicle needs this crosswalk clear
	};
	void PlanNewTrip(SimVehicle& Vh);
	void PrepareJunction(SimVehicle& Vh) const; // connector for Path[PathPos] -> Path[PathPos + 1]
	int32_t ChooseLane(int32_t Edge, int32_t NextEdge) const;
	bool TryReserve(int32_t Index);
	void ReleaseReservation(int32_t Index);
	double ExitSpace(int32_t Edge, int32_t Lane, int32_t Self) const;
	void TickVehicles(double Dt, const TrafficConditions& C);
	void TickPedestrians(double Dt, const TrafficConditions& C);
	void PlanWalk(SimPedestrian& P);
	bool PedMayCross(const WalkEdge& E) const;
	int32_t GroupFor(int32_t InEdge, int32_t OutEdge) const;

	const RoadNetwork& NetRef;
	const SidewalkGraph& Walk;
	CitySimSettings Settings;
	Rng Random;
	std::vector<SimVehicle> Cars;
	std::vector<SimPedestrian> Peds;
	std::vector<std::unique_ptr<SignalController>> Signals; // per signalised node
	std::vector<JunctionState> Junctions;                   // per node
	Intersection FourWay;
	CitySimStats Stats;
	double Time = 0.0;
	bool bPlayer = false;
	Vec2 PlayerP, PlayerV;
	uint64_t SpeedSamples = 0;
	double SpeedSum = 0.0;
};
} // namespace genesis
