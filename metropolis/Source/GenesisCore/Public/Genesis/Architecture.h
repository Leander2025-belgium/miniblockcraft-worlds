// Procedural architecture: turns a district lot into a unique building design (massing with
// setbacks, style, facade rhythm, colours, roof) and the design into real 3D geometry with
// recessed windows, window reveals, frames, sills, shopfronts, cornices and parapets.
//
// Coordinates are plan metres: +X east, +Y north, +Z up, origin at the lot centre on the
// ground. Triangles wind counter-clockwise seen from outside (right-handed). The Unreal layer
// swaps X/Y into world space (X north, Y east) which mirrors the geometry; it must therefore
// reverse the index order (see GenesisArchitectureMesh in MetropolisGame).
#pragma once

#include "Genesis/Common.h"
#include "Genesis/District.h"
#include <string>
#include <vector>

namespace genesis
{
struct Vec3
{
	double X = 0.0, Y = 0.0, Z = 0.0;
};
inline Vec3 operator+(const Vec3& A, const Vec3& B) { return {A.X + B.X, A.Y + B.Y, A.Z + B.Z}; }
inline Vec3 operator-(const Vec3& A, const Vec3& B) { return {A.X - B.X, A.Y - B.Y, A.Z - B.Z}; }
inline Vec3 operator*(const Vec3& A, double S) { return {A.X * S, A.Y * S, A.Z * S}; }
inline double Dot(const Vec3& A, const Vec3& B) { return A.X * B.X + A.Y * B.Y + A.Z * B.Z; }
inline Vec3 Cross(const Vec3& A, const Vec3& B)
{
	return {A.Y * B.Z - A.Z * B.Y, A.Z * B.X - A.X * B.Z, A.X * B.Y - A.Y * B.X};
}
inline double Length(const Vec3& A) { return std::sqrt(Dot(A, A)); }

enum class ArchStyle : uint8_t
{
	GlassTower,    // Dubai/LA: curtain wall, slim mullions, crown or spire
	ArtDeco,       // Miami Beach: pastel stucco, vertical fins, eyebrow ledges
	Mediterranean, // stucco, deep windows, balconies, terracotta
	Historic,      // European core: stone/brick, cornices, tall windows, pilasters
	Modernist,     // concrete and glass bands
	Brutalist,     // heavy concrete, deep reveals
	Contemporary,  // villas, low-rise: large glazing, flat roofs, timber
	Count
};
const char* ArchStyleName(ArchStyle S);

enum class RoofKind : uint8_t { Flat, Terrace, Crown, Spire, Helipad, Pitched, Count };
const char* RoofKindName(RoofKind R);

struct LinearColor
{
	float R = 1.f, G = 1.f, B = 1.f;
};

// One stacked volume (podium, shaft, setback, crown). Rect in lot-local plan metres.
struct MassSection
{
	Rect Footprint;
	double BaseZ = 0.0;
	double TopZ = 0.0;
	int32_t Floors = 1;
};

struct FacadeSpec
{
	double FloorHeightM = 3.4;
	double GroundFloorHeightM = 4.5;
	double BayWidthM = 3.0;       // target, fitted exactly per face
	double WindowWidthRatio = 0.55;
	double WindowHeightRatio = 0.55;
	double SillHeightM = 0.9;
	double RecessM = 0.25;        // depth of the window reveal
	double FrameM = 0.06;         // window frame thickness (visible as separate material)
	double CornerMarginM = 0.6;   // solid wall kept at each corner
	bool bCurtainWall = false;    // continuous glazing with mullion grid
	bool bBalconies = false;
	int32_t BalconyEvery = 2;     // every Nth bay
	bool bCornice = false;        // projecting ledge at the top of each section
	bool bFloorBands = false;     // projecting horizontal band every floor
	bool bShopfront = false;      // tall glazed ground floor with canopy
};

struct BuildingDesign
{
	uint64_t Seed = 0;
	int32_t LotIndex = -1;
	BuildingUse Use = BuildingUse::Apartments;
	ArchStyle Style = ArchStyle::Modernist;
	RoofKind Roof = RoofKind::Flat;
	std::vector<MassSection> Sections;
	FacadeSpec Facade;
	LinearColor WallColor, TrimColor, GlassTint, FrameColor, RoofColor;
	double GlassReflectivity = 0.5;
	double WallRoughness = 0.7;
	double SpireHeightM = 0.0;
	int32_t EntranceFace = 0;     // 0 south (street side of the plan), 1 east, 2 north, 3 west
	std::string Name;             // e.g. "Torre Azur", "Hotel Palmeira"
	double TotalHeightM() const;
	int32_t TotalFloors() const;
	// Stable 64-bit fingerprint over all visual parameters (uniqueness checks).
	uint64_t Signature() const;
};

// Designs the building for one lot. LotIndex and WorldSeed make it deterministic and unique.
BuildingDesign DesignBuilding(const Lot& L, int32_t LotIndex, uint64_t WorldSeed);
std::string ValidateDesign(const BuildingDesign& D, const Lot& L);

enum class MeshMaterial : uint8_t { Wall, Glass, Frame, Trim, Roof, Shopfront, Count };
const char* MeshMaterialName(MeshMaterial M);

struct MeshSection
{
	std::vector<Vec3> Positions;
	std::vector<Vec3> Normals;
	std::vector<Vec2> UVs;       // world-scale metres (1 UV = 1 m) so tiling textures keep texel density
	std::vector<uint32_t> Indices;
	size_t TriangleCount() const { return Indices.size() / 3; }
};

// Walk-through opening left in a hollow ground floor (the Unreal layer places a door actor).
struct DoorOpening
{
	Vec3 Center;      // bottom centre, on the outer wall plane
	Vec3 Outward;     // unit normal pointing out of the building
	double WidthM = 0.0, HeightM = 0.0;
};

struct BuildingMesh
{
	MeshSection Sections[size_t(MeshMaterial::Count)];
	std::vector<DoorOpening> Doors;
	double HollowTopZ = 0.0;      // > 0: the bottom section is hollow up to this height
	int32_t WindowCount = 0;
	double RecessVolumeM3 = 0.0;  // volume cut out by window reveals (for closure checks)
	double AddedVolumeM3 = 0.0;   // volume of projecting cornices, bands, balconies, canopies, spires
	size_t TriangleCount() const;
	size_t VertexCount() const;
	MeshSection& Get(MeshMaterial M) { return Sections[size_t(M)]; }
	const MeshSection& Get(MeshMaterial M) const { return Sections[size_t(M)]; }
};

struct MeshOptions
{
	int32_t Lod = 0;            // 0 = full detail (recessed windows); 1 = flat facade; 2 = boxes only
	int32_t MaxWindows = 60000; // safety budget, design is coarsened above this
	// Enterable buildings: the lowest HollowFloors floors of the bottom section become a shell
	// (walls WallThicknessM thick, windows cut through, glazing double sided, the entrance an
	// open doorway) so the interior generator can furnish the inside.
	int32_t HollowFloors = 0;
	double WallThicknessM = 0.3;
	// Optional hole in the hollow ground floor (stairs/lift down to an underground garage).
	bool bFloorCutout = false;
	Rect FloorCutout;
};

// Floor lines of the bottom section (Floors + 1 values: each floor level and the section top),
// identical to the facade rows of BuildBuildingMesh. Used to align interiors with windows.
std::vector<double> FloorLevelsZ(const BuildingDesign& D);

BuildingMesh BuildBuildingMesh(const BuildingDesign& D, const MeshOptions& Options = {});

// Signed volume via the divergence theorem. For a closed, outward-wound mesh it equals the
// enclosed volume; tests use it to prove that facades with recesses stay watertight.
double SignedVolume(const BuildingMesh& M);
// Returns "" if indices are in range, no triangle is degenerate and normals match winding.
std::string ValidateMesh(const BuildingMesh& M);
} // namespace genesis
