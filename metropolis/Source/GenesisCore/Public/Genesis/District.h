// Layout generator for a Munkbay city district: hierarchical road network (boulevards,
// avenues, streets, coastal boulevard), blocks, lots, zoning, building programmes and
// accessible interiors. Output is pure data; the Unreal layer turns it into World
// Partition actors (modular buildings, road splines, instanced street furniture).
#pragma once

#include "Genesis/Common.h"
#include <string>
#include <vector>

namespace genesis
{
struct Vec2
{
	double X = 0.0, Y = 0.0;
};

struct Rect
{
	double MinX = 0.0, MinY = 0.0, MaxX = 0.0, MaxY = 0.0;
	double Width() const { return MaxX - MinX; }
	double Height() const { return MaxY - MinY; }
	double Area() const { return Width() * Height(); }
	Vec2 Center() const { return {(MinX + MaxX) * 0.5, (MinY + MaxY) * 0.5}; }
	bool Contains(const Rect& O, double Eps = 1e-6) const
	{
		return O.MinX >= MinX - Eps && O.MinY >= MinY - Eps && O.MaxX <= MaxX + Eps && O.MaxY <= MaxY + Eps;
	}
	bool Overlaps(const Rect& O) const { return MinX < O.MaxX && O.MinX < MaxX && MinY < O.MaxY && O.MinY < MaxY; }
};

enum class RoadClass : uint8_t { CoastBoulevard, Boulevard, Avenue, Street };
double RoadWidthM(RoadClass C);

enum class Zone : uint8_t { TransitHub, Business, HistoricCore, Retail, Residential, LuxuryResidential, Civic, Park, Marina, Beach, Count };
const char* ZoneName(Zone Z);

enum class BuildingUse : uint8_t
{
	Station, OfficeTower, MixedUse, Apartments, Townhouse, Villa, Mall, Hotel, Hospital, Police, FireStation, Cinema, Nightclub,
	Restaurant, Cafe, ParkingGarage, MarinaClub, ParkPavilion, BeachClub, Count
};
const char* BuildingUseName(BuildingUse U);

struct RoadSegment
{
	int32_t NodeA = -1, NodeB = -1;
	RoadClass Class = RoadClass::Street;
	bool bTram = false;
	bool bPalms = false;
};

struct Lot
{
	Rect Footprint;
	Zone LotZone = Zone::Residential;
	BuildingUse Use = BuildingUse::Apartments;
	int32_t Floors = 1;
	double HeightM = 4.0;
	int32_t BasementLevels = 0; // underground parking
	bool bInterior = false;     // fully modelled, enterable interior (modular interior system)
	bool bGroundFloorShops = false;
	int32_t BlockIndex = -1;
};

struct Block
{
	Rect Bounds; // buildable area (inside sidewalks)
	Zone BlockZone = Zone::Residential;
};

struct DistrictSpec
{
	std::string Name = "Munkbay Centraal";
	uint64_t Seed = 2027;
	double SizeXM = 2400.0;      // east-west
	double SizeYM = 2000.0;      // north-south, coast along the south edge
	double BeachDepthM = 90.0;   // beach south of the coastal boulevard
	double PrimarySpacingM = 300.0;
	double SidewalkM = 5.0;
};

struct DistrictPlan
{
	DistrictSpec Spec;
	std::vector<Vec2> Nodes;
	std::vector<RoadSegment> Roads;
	std::vector<Block> Blocks;
	std::vector<Lot> Lots;
	Rect StationFootprint;
	Rect BeachArea;
	Rect MarinaBasin;

	int32_t CountUse(BuildingUse U) const;
	double TotalRoadLengthM() const;
};

DistrictPlan GenerateDistrict(const DistrictSpec& Spec);

// Structural checks used by tests and by the editor import (returns "" when valid).
std::string ValidateDistrict(const DistrictPlan& P);
} // namespace genesis
