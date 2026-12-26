// Three-dimensional layout of Munkbay Centraal: the rail deck (+1, 30 tracks on 15 island
// platforms), the street level (0) with the grand hall, 10 tram tracks and 15 bus bays, and the
// metro level (-1, 10 platforms). Escalators, stairs and lifts connect the levels; departure boards
// read the timetable. A walking graph checks that every platform can be reached from every
// entrance, also step-free, within a few minutes, and that the vertical circulation clears a full
// train in time.
//
// Local station frame in metres: origin at the centre of the station footprint, +X east (along
// the tracks), +Y north, +Z up from the street level. Convert with StationLayout::ToPlan.
#pragma once

#include "Genesis/Architecture.h"
#include "Genesis/Interior.h"
#include "Genesis/Transit.h"
#include <string>
#include <vector>

namespace genesis
{
enum class StationSolidKind : uint8_t { Slab, PlatformDeck, TrackBed, Column, Roof, Wall, Canopy };

struct StationSolid
{
	StationSolidKind Kind = StationSolidKind::Slab;
	Box3 Box;
	int32_t Level = 0;
};

struct StationTrack
{
	TransitMode Mode = TransitMode::Rail;
	int32_t Number = 0;      // matches Platform::Number of the mode
	double Y = 0.0;          // centre line (tracks run along X)
	double MinX = 0.0, MaxX = 0.0;
	double RailZ = 0.0;      // top of rail / road surface
	double StopX = 0.0;      // the vehicle's front stops here; the rear is at StopX - Heading * VehicleLengthM
	double Heading = 1.0;    // +1: vehicles face +X when stopped, -1: they face -X
	double VehicleLengthM = 0.0; // longest vehicle the stop is laid out for
	double PlatformSide = 0; // +1: platform north of the track, -1: south
	std::string Label;
};

struct StationPlatformArea
{
	TransitMode Mode = TransitMode::Rail;
	int32_t Level = 0;
	Rect Area;              // walkable surface
	double Z = 0.0;         // surface height
	std::vector<int32_t> Tracks; // numbers of the tracks along its edges
	std::string Name;       // "Perron 3 (spoor 5-6)"
};

enum class VerticalKind : uint8_t { EscalatorUp, EscalatorDown, Stair, Lift };

struct VerticalLink
{
	VerticalKind Kind = VerticalKind::Stair;
	Vec3 Bottom, Top;        // walking points at the landings (lift: shaft centre at both stops)
	double WidthM = 1.0;
	Rect Opening;            // hole in the upper floor (plan)
	Rect Footprint;          // plan area occupied at the lower level (incl. landing zones)
	int32_t LowerLevel = 0, UpperLevel = 1;
	int32_t Steps = 0;       // stairs: number of risers
	double RiserM = 0.0, TreadM = 0.0;
	double CapacityPaxS = 0.0; // passengers per second in its main direction
};

struct DepartureBoard
{
	std::string Title;
	Vec3 Pos;
	double FacingDeg = 0.0;  // plan angle the screen faces
	TransitMode Mode = TransitMode::Rail;
	std::vector<int32_t> Platforms; // empty = all platforms of the mode
	size_t Rows = 10;
};

struct StationEntrance
{
	std::string Name;
	Vec3 Pos;
};

// Walking graph.
enum class WalkKind : uint8_t { Walk, Escalator, Stair, Lift };
struct StationWalkEdge
{
	int32_t A = -1, B = -1;
	WalkKind Kind = WalkKind::Walk;
	double TimeS = 0.0;
	bool bOneWay = false; // A -> B only (escalators)
};

struct StationRoute
{
	bool bFound = false;
	double TimeS = 0.0;
	std::vector<int32_t> Nodes;
	int32_t Changes = 0; // level changes
};

class StationLayout
{
public:
	static StationLayout Build(const Station& S, const Rect& Footprint);

	Vec2 ToPlan(const Vec2& Local) const { return {Center.X + Local.X, Center.Y + Local.Y}; }
	const Rect& GetFootprint() const { return Footprint; }
	const std::vector<StationSolid>& Solids() const { return SolidList; }
	const std::vector<StationTrack>& Tracks() const { return TrackList; }
	const std::vector<StationPlatformArea>& Areas() const { return AreaList; }
	const std::vector<VerticalLink>& Links() const { return LinkList; }
	const std::vector<DepartureBoard>& Boards() const { return BoardList; }
	const std::vector<StationEntrance>& Entrances() const { return EntranceList; }
	const Rect& Hall() const { return HallArea; }
	double LevelZ(int32_t Level) const; // floor of the level's walking concourse/platforms

	const StationTrack* FindTrack(TransitMode M, int32_t Number) const;
	// Walking node where passengers board a vehicle on that track.
	int32_t BoardingNode(TransitMode M, int32_t Number) const;
	int32_t EntranceNode(size_t Entrance) const { return EntranceNodes[Entrance]; }
	const std::vector<Vec3>& WalkNodes() const { return Nodes; }
	const std::vector<StationWalkEdge>& WalkEdges() const { return Edges; }
	StationRoute Route(int32_t From, int32_t To, bool bStepFree) const;

	// Time (s) to clear a full train of Passengers from the platform of this rail track.
	double ClearanceTimeS(int32_t RailTrack, int32_t Passengers) const;

	// Formatted board rows: "14:05  ICE-F  Frankfurt (Noordzeetunnel)  Spoor 1".
	static std::vector<std::string> BoardRows(const Timetable& T, const std::string& StationId, const DepartureBoard& B, double TimeS);

	std::string Validate(const Station& S) const;

private:
	int32_t AddNode(const Vec3& P);
	void AddEdge(int32_t A, int32_t B, WalkKind K, double TimeS, bool bOneWay = false);
	void Link(int32_t A, int32_t B); // level walk
	int32_t NearestNode(const Vec3& P, int32_t Level, double MaxDist) const;
	bool SegmentBlocked(int32_t Level, const Vec2& A, const Vec2& B) const;
	void ConnectAround(int32_t Node, int32_t Level, double Radius);
	std::vector<Rect> BlockedRects[3]; // per level -1, 0, +1: shafts, openings, landings' undersides, columns

	Rect Footprint;
	Vec2 Center;
	Rect HallArea;
	std::vector<StationSolid> SolidList;
	std::vector<StationTrack> TrackList;
	std::vector<StationPlatformArea> AreaList;
	std::vector<VerticalLink> LinkList;
	std::vector<DepartureBoard> BoardList;
	std::vector<StationEntrance> EntranceList;
	std::vector<Vec3> Nodes;
	std::vector<int32_t> NodeLevel;
	std::vector<StationWalkEdge> Edges;
	std::vector<std::vector<int32_t>> Adj;
	std::vector<int32_t> EntranceNodes;
	struct BoardingRef
	{
		TransitMode Mode;
		int32_t Number;
		int32_t Node;
	};
	std::vector<BoardingRef> Boarding;
	std::vector<std::vector<int32_t>> TrackLinks; // per rail track: indices into LinkList serving its platform
};
// ---------------------------------------------------------------------------------------------
// Vehicles at the platforms, from the timetable: a train/metro/tram/bus brakes into its stop,
// opens its doors between arrival and departure and accelerates away.
struct PlatformVehicle
{
	TransitMode Mode = TransitMode::Rail;
	int32_t Number = 0;      // track / bay
	int32_t TripIndex = -1;
	double FrontX = 0.0;     // local X of the front of the vehicle (StopX when standing)
	double SpeedMs = 0.0;
	bool bDoorsOpen = false;
	double DepartureS = 0.0;
	std::string LineId, Destination;
};
std::vector<PlatformVehicle> VehiclesAtStation(const Timetable& T, const StationLayout& L, const std::string& StationId, double TimeS);

// A ride from this station to a later stop of the trip and back with the first return trip of
// the same line (only Munkbay Centraal exists in 3D, so other stops are visited "off map").
struct RoundTrip
{
	bool bFound = false;
	std::string Destination;
	double ArriveDestS = 0.0;
	double BackAtStationS = 0.0; // arrival back here (may be after midnight: > 86400)
	int32_t BackPlatform = 0;
	TransitMode Mode = TransitMode::Rail;
	std::string BackLineId;
};
// Stops still ahead of this trip after the station (for the destination menu): event indices.
std::vector<int32_t> StopsAhead(const Timetable& T, int32_t TripIndex, const std::string& StationId);
RoundTrip PlanRoundTrip(const Timetable& T, const std::string& StationId, int32_t TripIndex, int32_t DestEvent);
} // namespace genesis
