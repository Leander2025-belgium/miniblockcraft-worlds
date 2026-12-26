// Interior generator for enterable buildings: floor layouts (lobby, corridors, hotel rooms,
// apartments, offices, restaurants, shops, underground garages), a stair/lift core, doors,
// walls, slabs, furniture and ceiling lights. Every plan is checked on a 5 cm walkability grid
// with the player's capsule radius, so no room, door, stair or piece of furniture can end up
// unreachable or blocked by an invisible obstacle.
//
// Coordinates: lot-local plan metres (+X east, +Y north, +Z up), the same frame as
// BuildBuildingMesh, so interiors line up with the hollow shell of the building.
#pragma once

#include "Genesis/Architecture.h"
#include <string>
#include <vector>

namespace genesis
{
enum class RoomKind : uint8_t
{
	Lobby, Corridor, CoreLobby, Stairwell, LiftShaft, HotelRoom, Bathroom, Hall, Living, Bedroom, Kitchen, OpenOffice,
	MeetingRoom, Dining, CommercialKitchen, Shop, Storage, Garage, Count
};
const char* RoomKindName(RoomKind K);

enum class FurnitureKind : uint8_t
{
	Bed, Nightstand, Wardrobe, Sofa, CoffeeTable, DiningSet, DeskSet, Shelf, KitchenCounter, Fridge, Toilet, Sink, Shower,
	ReceptionDesk, Plant, FloorLamp, TvUnit, BarCounter, RestaurantTable, DisplayShelf, Checkout, MeetingTable, Bench,
	ParkingBay, Pillar, Count
};
const char* FurnitureKindName(FurnitureKind K);

struct Box3
{
	Vec3 Min, Max;
};

struct InteriorSpec
{
	Rect Inner;                    // inside face of the shell walls
	BuildingUse Use = BuildingUse::Apartments;
	std::vector<double> LevelZ;    // floor height of each interior floor above ground, plus the top ceiling
	int32_t BasementLevels = 0;    // underground garage levels (3.2 m each)
	Vec2 Entrance;                 // centre of the entrance doorway on the shell's inner face
	uint64_t Seed = 1;
	double AgentRadiusM = 0.38;    // player capsule radius (UE: 38 cm)
};

struct RoomInfo
{
	RoomKind Kind = RoomKind::Corridor;
	Rect Bounds;
	int32_t Parent = -1; // room this one is carved out of (e.g. bathroom inside a hotel room)
	std::string Label;   // "Kamer 204", "Appartement 3B", ...
};

struct WallSegment
{
	bool bAlongX = true; // runs along X at Y = Fixed (else along Y at X = Fixed)
	double Fixed = 0.0;
	double From = 0.0, To = 0.0;
	double ThicknessM = 0.12;
};

struct DoorPlacement
{
	bool bAlongX = true; // the wall it sits in
	double Fixed = 0.0;
	double Center = 0.0;
	double WidthM = 1.0;
	double HeightM = 2.2;
	int32_t RoomA = -1, RoomB = -1;
	bool bAutomatic = false; // sliding glass doors (lobbies, shops)
};

struct FurnitureItem
{
	FurnitureKind Kind = FurnitureKind::Plant;
	Rect Footprint;
	double HeightM = 1.0;
	double FacingDeg = 0.0; // plan angle the front faces (0 = +X east, 90 = +Y north)
	int32_t Room = -1;
	bool bBlocking = true;
};

struct LightPoint
{
	Vec3 Position;
	double Lumens = 1500.0;
};

struct FloorInterior
{
	int32_t Level = 0;       // 0 ground, negative basement
	double FloorZ = 0.0;
	double CeilingZ = 3.0;
	std::vector<RoomInfo> Rooms;
	std::vector<WallSegment> Walls;
	std::vector<DoorPlacement> Doors;
	std::vector<FurnitureItem> Furniture;
	std::vector<LightPoint> Lights;
	std::vector<Box3> Slabs; // floor slab of this level (with the stairwell left open)
	Vec2 CoreLanding;        // walkable point in front of stairs and lift
	Vec2 LiftDoor;
};

struct InteriorPlan
{
	InteriorSpec Spec;
	Rect Core, Stairwell, LiftShaft;
	Rect FloorOpening;                 // stairwell + lift footprint: cut this out of the shell's ground floor
	std::vector<FloorInterior> Floors; // ordered bottom (deepest basement) to top
	std::vector<Box3> StairSteps;      // walkable treads and landings (thin slabs, headroom underneath)
	std::vector<Box3> StairGuards;     // central wall between the two flights
	double RiserM = 0.0, TreadM = 0.28;
	std::vector<double> LiftStopsZ;
	const FloorInterior* FindLevel(int32_t Level) const;
};

// Returns an empty string on success, otherwise why this building gets no interior.
std::string GenerateInterior(const InteriorSpec& Spec, InteriorPlan& Out);

// Rasterises every floor (5 cm cells), erodes it by the agent radius and checks that all rooms,
// doors, furniture fronts, the stairs and the lift are reachable from the entrance / landing,
// that furniture stays inside its room without overlaps, and that stairs are climbable.
std::string ValidateInterior(const InteriorPlan& P);

// The whole pipeline for one enterable building, exactly as the Unreal layer runs it:
// design -> hollow shell (HollowFloors floors) -> interior aligned to the shell's floor lines and
// entrance -> shell rebuilt with the stair/lift opening when there is an underground garage.
struct EnterableBuilding
{
	BuildingDesign Design;
	BuildingMesh Mesh;
	MeshOptions Options;
	InteriorPlan Plan;
	std::string Error; // "" = enterable and furnished; otherwise why not (the shell stays closed)
};
EnterableBuilding BuildEnterableBuilding(const Lot& L, int32_t LotIndex, uint64_t WorldSeed, int32_t HollowFloors);
} // namespace genesis
