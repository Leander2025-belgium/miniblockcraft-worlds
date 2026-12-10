#include "Genesis/Architecture.h"

#include <cstring>

namespace genesis
{
const char* ArchStyleName(ArchStyle S)
{
	switch (S)
	{
	case ArchStyle::GlassTower: return "GlassTower";
	case ArchStyle::ArtDeco: return "ArtDeco";
	case ArchStyle::Mediterranean: return "Mediterranean";
	case ArchStyle::Historic: return "Historic";
	case ArchStyle::Modernist: return "Modernist";
	case ArchStyle::Brutalist: return "Brutalist";
	case ArchStyle::Contemporary: return "Contemporary";
	default: return "?";
	}
}

const char* RoofKindName(RoofKind R)
{
	switch (R)
	{
	case RoofKind::Flat: return "Flat";
	case RoofKind::Terrace: return "Terrace";
	case RoofKind::Crown: return "Crown";
	case RoofKind::Spire: return "Spire";
	case RoofKind::Helipad: return "Helipad";
	case RoofKind::Pitched: return "Pitched";
	default: return "?";
	}
}

const char* MeshMaterialName(MeshMaterial M)
{
	switch (M)
	{
	case MeshMaterial::Wall: return "Wall";
	case MeshMaterial::Glass: return "Glass";
	case MeshMaterial::Frame: return "Frame";
	case MeshMaterial::Trim: return "Trim";
	case MeshMaterial::Roof: return "Roof";
	case MeshMaterial::Shopfront: return "Shopfront";
	default: return "?";
	}
}

double BuildingDesign::TotalHeightM() const
{
	double H = 0.0;
	for (const MassSection& S : Sections) H = (std::max)(H, S.TopZ);
	return H + SpireHeightM;
}

int32_t BuildingDesign::TotalFloors() const
{
	int32_t F = 0;
	for (const MassSection& S : Sections) F += S.Floors;
	return F;
}

namespace
{
uint64_t Mix(uint64_t H, double V)
{
	// Quantise to millimetres so tiny float noise does not create "unique" designs.
	return HashCombine(H, uint64_t(int64_t(std::llround(V * 1000.0))));
}
uint64_t Mix(uint64_t H, const LinearColor& C)
{
	H = Mix(H, double(C.R));
	H = Mix(H, double(C.G));
	return Mix(H, double(C.B));
}

LinearColor Jitter(Rng& R, LinearColor C, double Amount)
{
	auto J = [&](float V) { return float(Clamp01(double(V) + R.Range(-Amount, Amount))); };
	return {J(C.R), J(C.G), J(C.B)};
}

LinearColor Pick(Rng& R, std::initializer_list<LinearColor> Options)
{
	const int32_t I = R.RangeInt(0, int32_t(Options.size()) - 1);
	return *(Options.begin() + I);
}

std::string MakeName(Rng& R, BuildingUse Use)
{
	static const char* const A[] = {"Azur", "Palmeira", "Solara", "Marina", "Corallo", "Oceana", "Vela", "Aurora", "Lumen", "Vista",
		"Bellevue", "Mirador", "Horizon", "Atlantis", "Riviera", "Brisa", "Coral", "Estrela", "Zephyr", "Calypso", "Altamar",
		"Sirocco", "Nova", "Opaal", "Duinzicht", "Havenlicht", "Zeewind", "Saffier", "Amber", "Lagune"};
	static const char* const Tower[] = {"Torre", "Tower", "Toren", "Spire", "Plaza", "Center"};
	static const char* const Res[] = {"Residence", "Residentie", "Court", "Hof", "Gardens", "Lofts", "Huis", "Palazzo"};
	const char* Root = A[R.RangeInt(0, int32_t(sizeof(A) / sizeof(A[0])) - 1)];
	switch (Use)
	{
	case BuildingUse::OfficeTower: return std::string(Tower[R.RangeInt(0, 5)]) + " " + Root;
	case BuildingUse::Hotel: return std::string(R.Chance(0.5) ? "Hotel " : "Grand Hotel ") + Root;
	case BuildingUse::Apartments:
	case BuildingUse::MixedUse: return std::string(Root) + " " + Res[R.RangeInt(0, 7)];
	case BuildingUse::Mall: return std::string(Root) + " Mall";
	case BuildingUse::Villa: return std::string("Villa ") + Root;
	case BuildingUse::Restaurant: return std::string("Restaurant ") + Root;
	case BuildingUse::Cafe: return std::string("Caf\xC3\xA9 ") + Root;
	case BuildingUse::Cinema: return std::string("Cin\xC3\xA9ma ") + Root;
	case BuildingUse::Nightclub: return std::string("Club ") + Root;
	case BuildingUse::MarinaClub: return std::string(Root) + " Yacht Club";
	case BuildingUse::BeachClub: return std::string(Root) + " Beach Club";
	case BuildingUse::Hospital: return "Munkbay Medisch Centrum";
	case BuildingUse::Police: return "Politiebureau Munkbay";
	case BuildingUse::FireStation: return "Brandweerkazerne Munkbay";
	case BuildingUse::ParkingGarage: return std::string("Parking ") + Root;
	case BuildingUse::ParkPavilion: return std::string("Paviljoen ") + Root;
	case BuildingUse::Station: return "Munkbay Centraal";
	case BuildingUse::Townhouse: return std::string("Huis ") + Root;
	default: return Root;
	}
}

ArchStyle ChooseStyle(Rng& R, const Lot& L)
{
	auto Roll = [&](std::initializer_list<std::pair<ArchStyle, double>> W) {
		double Sum = 0.0;
		for (const auto& P : W) Sum += P.second;
		double X = R.Range(0.0, Sum);
		for (const auto& P : W)
		{
			if (X < P.second) return P.first;
			X -= P.second;
		}
		return W.begin()->first;
	};
	const bool bTall = L.HeightM > 90.0;
	if (L.LotZone == Zone::HistoricCore && !bTall)
		return Roll({{ArchStyle::Historic, 0.75}, {ArchStyle::ArtDeco, 0.15}, {ArchStyle::Mediterranean, 0.10}});
	switch (L.Use)
	{
	case BuildingUse::OfficeTower:
		return bTall ? Roll({{ArchStyle::GlassTower, 0.7}, {ArchStyle::Modernist, 0.2}, {ArchStyle::ArtDeco, 0.1}})
					 : Roll({{ArchStyle::Modernist, 0.45}, {ArchStyle::GlassTower, 0.35}, {ArchStyle::Brutalist, 0.2}});
	case BuildingUse::Hotel:
		return Roll({{ArchStyle::GlassTower, 0.35}, {ArchStyle::ArtDeco, 0.35}, {ArchStyle::Mediterranean, 0.3}});
	case BuildingUse::Apartments:
	case BuildingUse::MixedUse:
		if (L.LotZone == Zone::LuxuryResidential)
			return Roll({{ArchStyle::Contemporary, 0.5}, {ArchStyle::ArtDeco, 0.3}, {ArchStyle::GlassTower, 0.2}});
		return Roll({{ArchStyle::Mediterranean, 0.35}, {ArchStyle::Modernist, 0.3}, {ArchStyle::ArtDeco, 0.2}, {ArchStyle::Historic, 0.15}});
	case BuildingUse::Townhouse: return Roll({{ArchStyle::Historic, 0.5}, {ArchStyle::Mediterranean, 0.5}});
	case BuildingUse::Villa: return Roll({{ArchStyle::Contemporary, 0.6}, {ArchStyle::Mediterranean, 0.4}});
	case BuildingUse::Hospital:
	case BuildingUse::Police:
	case BuildingUse::FireStation:
	case BuildingUse::ParkingGarage: return Roll({{ArchStyle::Modernist, 0.6}, {ArchStyle::Brutalist, 0.4}});
	case BuildingUse::Mall:
	case BuildingUse::Cinema:
	case BuildingUse::Nightclub: return Roll({{ArchStyle::Contemporary, 0.6}, {ArchStyle::ArtDeco, 0.4}});
	default: return Roll({{ArchStyle::Contemporary, 0.5}, {ArchStyle::Mediterranean, 0.5}});
	}
}

void ApplyStyle(Rng& R, BuildingDesign& D)
{
	FacadeSpec& F = D.Facade;
	switch (D.Style)
	{
	case ArchStyle::GlassTower:
		F.bCurtainWall = true;
		F.BayWidthM = R.Range(1.8, 3.0);
		F.FloorHeightM = R.Range(3.7, 4.2);
		F.RecessM = R.Range(0.08, 0.18);
		F.FrameM = R.Range(0.05, 0.09);
		F.CornerMarginM = R.Range(0.6, 1.4);
		D.WallColor = Pick(R, {{0.55f, 0.58f, 0.62f}, {0.82f, 0.82f, 0.80f}, {0.20f, 0.22f, 0.25f}});
		D.GlassTint = Pick(R, {{0.35f, 0.55f, 0.65f}, {0.55f, 0.60f, 0.62f}, {0.25f, 0.35f, 0.45f}, {0.60f, 0.52f, 0.35f}});
		D.FrameColor = Pick(R, {{0.75f, 0.76f, 0.78f}, {0.12f, 0.12f, 0.13f}});
		D.GlassReflectivity = R.Range(0.65, 0.9);
		D.WallRoughness = R.Range(0.2, 0.4);
		break;
	case ArchStyle::ArtDeco:
		F.BayWidthM = R.Range(2.6, 3.6);
		F.WindowWidthRatio = R.Range(0.45, 0.6);
		F.WindowHeightRatio = R.Range(0.5, 0.62);
		F.RecessM = R.Range(0.2, 0.3);
		F.bFloorBands = true;
		F.bCornice = true;
		D.WallColor = Pick(R, {{0.97f, 0.86f, 0.80f}, {0.80f, 0.93f, 0.90f}, {0.95f, 0.93f, 0.82f}, {0.86f, 0.88f, 0.97f}, {0.98f, 0.96f, 0.94f}});
		D.TrimColor = Pick(R, {{0.30f, 0.72f, 0.75f}, {0.95f, 0.60f, 0.55f}, {0.98f, 0.98f, 0.98f}, {0.90f, 0.78f, 0.40f}});
		D.GlassTint = {0.45f, 0.60f, 0.62f};
		D.FrameColor = {0.95f, 0.95f, 0.95f};
		D.GlassReflectivity = R.Range(0.4, 0.6);
		D.WallRoughness = R.Range(0.55, 0.75);
		break;
	case ArchStyle::Mediterranean:
		F.BayWidthM = R.Range(2.8, 3.8);
		F.WindowWidthRatio = R.Range(0.38, 0.5);
		F.WindowHeightRatio = R.Range(0.55, 0.68);
		F.RecessM = R.Range(0.28, 0.4);
		F.bBalconies = true;
		F.BalconyEvery = R.RangeInt(1, 3);
		F.bCornice = R.Chance(0.5);
		D.WallColor = Pick(R, {{0.96f, 0.92f, 0.84f}, {0.93f, 0.80f, 0.62f}, {0.98f, 0.97f, 0.94f}, {0.88f, 0.70f, 0.55f}});
		D.TrimColor = Pick(R, {{0.98f, 0.98f, 0.96f}, {0.75f, 0.50f, 0.35f}});
		D.FrameColor = Pick(R, {{0.20f, 0.35f, 0.30f}, {0.15f, 0.25f, 0.45f}, {0.95f, 0.95f, 0.93f}});
		D.GlassTint = {0.45f, 0.52f, 0.55f};
		D.RoofColor = {0.70f, 0.38f, 0.25f};
		D.GlassReflectivity = R.Range(0.3, 0.5);
		D.WallRoughness = R.Range(0.7, 0.9);
		break;
	case ArchStyle::Historic:
		F.BayWidthM = R.Range(2.4, 3.2);
		F.FloorHeightM = R.Range(3.6, 4.3);
		F.GroundFloorHeightM = R.Range(4.6, 5.4);
		F.WindowWidthRatio = R.Range(0.42, 0.52);
		F.WindowHeightRatio = R.Range(0.6, 0.7);
		F.RecessM = R.Range(0.3, 0.45);
		F.bCornice = true;
		F.bFloorBands = R.Chance(0.6);
		D.WallColor = Pick(R, {{0.62f, 0.38f, 0.30f}, {0.85f, 0.80f, 0.70f}, {0.75f, 0.72f, 0.66f}, {0.55f, 0.32f, 0.26f}, {0.92f, 0.88f, 0.78f}});
		D.TrimColor = Pick(R, {{0.92f, 0.90f, 0.85f}, {0.80f, 0.78f, 0.72f}});
		D.FrameColor = Pick(R, {{0.95f, 0.95f, 0.93f}, {0.10f, 0.18f, 0.14f}});
		D.GlassTint = {0.42f, 0.46f, 0.48f};
		D.RoofColor = {0.25f, 0.27f, 0.30f};
		D.GlassReflectivity = R.Range(0.3, 0.45);
		D.WallRoughness = R.Range(0.75, 0.95);
		break;
	case ArchStyle::Modernist:
		F.BayWidthM = R.Range(3.0, 4.5);
		F.WindowWidthRatio = R.Range(0.7, 0.85);
		F.WindowHeightRatio = R.Range(0.45, 0.6);
		F.RecessM = R.Range(0.12, 0.25);
		F.bFloorBands = R.Chance(0.5);
		D.WallColor = Pick(R, {{0.78f, 0.78f, 0.76f}, {0.92f, 0.92f, 0.90f}, {0.60f, 0.62f, 0.63f}});
		D.TrimColor = {0.85f, 0.85f, 0.83f};
		D.FrameColor = {0.18f, 0.18f, 0.20f};
		D.GlassTint = {0.40f, 0.50f, 0.55f};
		D.GlassReflectivity = R.Range(0.5, 0.7);
		D.WallRoughness = R.Range(0.5, 0.7);
		break;
	case ArchStyle::Brutalist:
		F.BayWidthM = R.Range(3.2, 4.8);
		F.WindowWidthRatio = R.Range(0.5, 0.7);
		F.WindowHeightRatio = R.Range(0.4, 0.5);
		F.RecessM = R.Range(0.45, 0.7);
		F.bFloorBands = true;
		D.WallColor = Pick(R, {{0.58f, 0.57f, 0.54f}, {0.68f, 0.66f, 0.62f}});
		D.TrimColor = D.WallColor;
		D.FrameColor = {0.15f, 0.15f, 0.15f};
		D.GlassTint = {0.30f, 0.34f, 0.36f};
		D.GlassReflectivity = R.Range(0.35, 0.5);
		D.WallRoughness = R.Range(0.85, 0.98);
		break;
	case ArchStyle::Contemporary:
	default:
		F.BayWidthM = R.Range(3.0, 5.0);
		F.WindowWidthRatio = R.Range(0.7, 0.9);
		F.WindowHeightRatio = R.Range(0.65, 0.85);
		F.SillHeightM = R.Range(0.1, 0.4);
		F.RecessM = R.Range(0.15, 0.3);
		F.bBalconies = R.Chance(0.4);
		D.WallColor = Pick(R, {{0.97f, 0.97f, 0.96f}, {0.55f, 0.42f, 0.30f}, {0.30f, 0.30f, 0.31f}, {0.85f, 0.83f, 0.78f}});
		D.TrimColor = Pick(R, {{0.55f, 0.40f, 0.28f}, {0.20f, 0.20f, 0.21f}});
		D.FrameColor = {0.12f, 0.12f, 0.13f};
		D.GlassTint = {0.45f, 0.55f, 0.58f};
		D.GlassReflectivity = R.Range(0.5, 0.75);
		D.WallRoughness = R.Range(0.4, 0.7);
		break;
	}
	D.WallColor = Jitter(R, D.WallColor, 0.04);
	D.TrimColor = Jitter(R, D.TrimColor, 0.03);
	D.GlassTint = Jitter(R, D.GlassTint, 0.03);
	if (D.RoofColor.R == 1.f && D.RoofColor.G == 1.f && D.RoofColor.B == 1.f) D.RoofColor = {0.35f, 0.35f, 0.36f};
	F.SillHeightM = (std::min)(F.SillHeightM, F.FloorHeightM * 0.35);
}
} // namespace

uint64_t BuildingDesign::Signature() const
{
	uint64_t H = HashCombine(uint64_t(Style), uint64_t(Roof));
	H = HashCombine(H, uint64_t(Use));
	for (const MassSection& S : Sections)
	{
		H = Mix(H, S.Footprint.Width());
		H = Mix(H, S.Footprint.Height());
		H = Mix(H, S.TopZ - S.BaseZ);
		H = HashCombine(H, uint64_t(S.Floors));
	}
	H = Mix(H, Facade.BayWidthM);
	H = Mix(H, Facade.WindowWidthRatio);
	H = Mix(H, Facade.WindowHeightRatio);
	H = Mix(H, Facade.RecessM);
	H = Mix(H, Facade.FloorHeightM);
	H = Mix(H, WallColor);
	H = Mix(H, TrimColor);
	H = Mix(H, GlassTint);
	return Mix(H, SpireHeightM);
}

BuildingDesign DesignBuilding(const Lot& L, int32_t LotIndex, uint64_t WorldSeed)
{
	BuildingDesign D;
	D.Seed = HashCombine(WorldSeed, uint64_t(int64_t(LotIndex)) + 0x51ED270Bull);
	D.LotIndex = LotIndex;
	D.Use = L.Use;
	Rng R(D.Seed);
	D.Style = ChooseStyle(R, L);
	ApplyStyle(R, D);
	D.Name = MakeName(R, L.Use);
	D.Facade.bShopfront = L.bGroundFloorShops || L.Use == BuildingUse::Mall || L.Use == BuildingUse::Restaurant ||
		L.Use == BuildingUse::Cafe || L.Use == BuildingUse::Cinema;

	// Lot-local footprint with a small, varied front garden / plaza.
	const double HalfW = L.Footprint.Width() * 0.5, HalfD = L.Footprint.Height() * 0.5;
	const double Inset = (L.Use == BuildingUse::Villa) ? R.Range(3.0, 6.0) : (L.Floors > 12 ? R.Range(1.0, 4.0) : R.Range(0.0, 1.5));
	Rect Base{-HalfW + Inset, -HalfD + Inset, HalfW - Inset, HalfD - Inset};
	if (Base.Width() < 6.0 || Base.Height() < 6.0) Base = {-HalfW, -HalfD, HalfW, HalfD};

	const int32_t Floors = (std::max)(1, L.Floors);
	const double Ground = D.Facade.GroundFloorHeightM;
	// Fit the typical floor height so the total matches the lot's planned height.
	const double Typical = Floors > 1 ? (std::max)(2.9, (L.HeightM - Ground) / double(Floors - 1)) : 0.0;
	if (Floors > 1) D.Facade.FloorHeightM = Typical;
	const double TotalH = Floors > 1 ? Ground + Typical * double(Floors - 1) : (std::max)(L.HeightM, Ground);

	auto Shrink = [](const Rect& Rc, double Fx, double Fy) {
		const Vec2 C = Rc.Center();
		const double W = Rc.Width() * Fx * 0.5, H = Rc.Height() * Fy * 0.5;
		return Rect{C.X - W, C.Y - H, C.X + W, C.Y + H};
	};

	auto HeightOf = [&](int32_t FirstFloor, int32_t Count) {
		double H = 0.0;
		for (int32_t I = 0; I < Count; ++I) H += (FirstFloor + I == 0) ? Ground : Typical;
		return H;
	};

	std::vector<std::pair<Rect, int32_t>> Plan; // footprint, floors
	if (Floors >= 20)
	{
		// Podium + shaft (+ upper setback for supertall), each slightly varied in proportion.
		const int32_t Podium = R.RangeInt(3, 6);
		const double Fx = R.Range(0.55, 0.8), Fy = R.Range(0.55, 0.8);
		const Rect Shaft = Shrink(Base, Fx, Fy);
		if (Floors >= 45 && R.Chance(0.8))
		{
			const int32_t Upper = R.RangeInt(Floors / 6, Floors / 3);
			Plan.push_back({Base, Podium});
			Plan.push_back({Shaft, Floors - Podium - Upper});
			Plan.push_back({Shrink(Shaft, R.Range(0.6, 0.85), R.Range(0.6, 0.85)), Upper});
		}
		else
		{
			Plan.push_back({Base, Podium});
			Plan.push_back({Shaft, Floors - Podium});
		}
	}
	else if (Floors >= 6 && R.Chance(0.45))
	{
		const int32_t Top = R.RangeInt(1, 2);
		Plan.push_back({Base, Floors - Top});
		Plan.push_back({Shrink(Base, R.Range(0.7, 0.9), R.Range(0.7, 0.9)), Top}); // penthouse setback
	}
	else
	{
		Plan.push_back({Base, Floors});
	}

	int32_t FloorCursor = 0;
	double Z = 0.0;
	for (const auto& P : Plan)
	{
		if (P.second <= 0) continue;
		MassSection S;
		S.Footprint = P.first;
		S.Floors = P.second;
		S.BaseZ = Z;
		S.TopZ = Z + HeightOf(FloorCursor, P.second);
		D.Sections.push_back(S);
		FloorCursor += P.second;
		Z = S.TopZ;
	}
	(void)TotalH;

	// Roofs.
	if (L.Use == BuildingUse::OfficeTower && L.HeightM > 150.0)
	{
		D.Roof = R.Chance(0.5) ? RoofKind::Spire : RoofKind::Crown;
		if (D.Roof == RoofKind::Spire) D.SpireHeightM = R.Range(20.0, 60.0);
	}
	else if (L.Use == BuildingUse::Hospital || (L.Use == BuildingUse::OfficeTower && L.HeightM > 80.0 && R.Chance(0.4)))
		D.Roof = RoofKind::Helipad;
	else if (L.Use == BuildingUse::Hotel || L.LotZone == Zone::LuxuryResidential)
		D.Roof = RoofKind::Terrace;
	else if ((D.Style == ArchStyle::Historic || D.Style == ArchStyle::Mediterranean) && Floors <= 6 && R.Chance(0.5))
		D.Roof = RoofKind::Pitched;
	else
		D.Roof = R.Chance(0.5) ? RoofKind::Terrace : RoofKind::Flat;

	// Entrance faces the closest lot edge to the block centre is unknown here; use the longest side.
	D.EntranceFace = Base.Width() >= Base.Height() ? 0 : 1;
	if (R.Chance(0.5)) D.EntranceFace += 2;
	return D;
}

std::string ValidateDesign(const BuildingDesign& D, const Lot& L)
{
	if (D.Sections.empty()) return "no sections";
	const double HalfW = L.Footprint.Width() * 0.5 + 1e-6, HalfD = L.Footprint.Height() * 0.5 + 1e-6;
	const Rect LotLocal{-HalfW, -HalfD, HalfW, HalfD};
	double PrevTop = 0.0;
	for (size_t I = 0; I < D.Sections.size(); ++I)
	{
		const MassSection& S = D.Sections[I];
		if (!LotLocal.Contains(S.Footprint)) return "section outside lot";
		if (S.Floors <= 0 || S.TopZ <= S.BaseZ) return "empty section";
		if (std::fabs(S.BaseZ - PrevTop) > 1e-6) return "sections not stacked";
		if (I > 0 && !D.Sections[I - 1].Footprint.Contains(S.Footprint)) return "upper section overhangs";
		if ((S.TopZ - S.BaseZ) / double(S.Floors) < 2.5) return "floor height below 2.5 m";
		PrevTop = S.TopZ;
	}
	if (D.TotalFloors() != (std::max)(1, L.Floors)) return "floor count mismatch";
	return "";
}

// ---------------------------------------------------------------------------------------------
// Mesh generation
// ---------------------------------------------------------------------------------------------
namespace
{
struct MeshBuilder
{
	BuildingMesh& M;
	explicit MeshBuilder(BuildingMesh& InM) : M(InM) {}

	// Adds a planar quad; flips the winding so the geometric normal matches Desired.
	void Quad(MeshMaterial Mat, Vec3 P0, Vec3 P1, Vec3 P2, Vec3 P3, const Vec3& Desired)
	{
		const Vec3 G = Cross(P1 - P0, P2 - P0);
		if (Dot(G, Desired) < 0.0) std::swap(P1, P3);
		const double Len = Length(Desired);
		const Vec3 N = Len > 0.0 ? Desired * (1.0 / Len) : Vec3{0, 0, 1};
		MeshSection& S = M.Get(Mat);
		const uint32_t Base = uint32_t(S.Positions.size());
		const Vec3 Ps[4] = {P0, P1, P2, P3};
		// World-scale UVs projected on the dominant plane.
		for (const Vec3& P : Ps)
		{
			S.Positions.push_back(P);
			S.Normals.push_back(N);
			Vec2 UV;
			if (std::fabs(N.Z) > 0.7) UV = {P.X, P.Y};
			else if (std::fabs(N.X) > std::fabs(N.Y)) UV = {P.Y, -P.Z};
			else UV = {P.X, -P.Z};
			S.UVs.push_back(UV);
		}
		const uint32_t Idx[6] = {Base, Base + 1, Base + 2, Base, Base + 2, Base + 3};
		S.Indices.insert(S.Indices.end(), Idx, Idx + 6);
	}

	void Tri(MeshMaterial Mat, Vec3 P0, Vec3 P1, Vec3 P2, const Vec3& Desired)
	{
		if (Dot(Cross(P1 - P0, P2 - P0), Desired) < 0.0) std::swap(P1, P2);
		const Vec3 N = Desired * (1.0 / Length(Desired));
		MeshSection& S = M.Get(Mat);
		const uint32_t Base = uint32_t(S.Positions.size());
		for (const Vec3& P : {P0, P1, P2})
		{
			S.Positions.push_back(P);
			S.Normals.push_back(N);
			S.UVs.push_back({P.X + P.Y, -P.Z});
		}
		S.Indices.insert(S.Indices.end(), {Base, Base + 1, Base + 2});
	}

	// Closed axis-aligned box.
	void Box(MeshMaterial Mat, const Vec3& Mn, const Vec3& Mx, bool bCountAdded = true)
	{
		const Vec3 C[8] = {{Mn.X, Mn.Y, Mn.Z}, {Mx.X, Mn.Y, Mn.Z}, {Mx.X, Mx.Y, Mn.Z}, {Mn.X, Mx.Y, Mn.Z},
			{Mn.X, Mn.Y, Mx.Z}, {Mx.X, Mn.Y, Mx.Z}, {Mx.X, Mx.Y, Mx.Z}, {Mn.X, Mx.Y, Mx.Z}};
		Quad(Mat, C[0], C[1], C[2], C[3], {0, 0, -1});
		Quad(Mat, C[4], C[5], C[6], C[7], {0, 0, 1});
		Quad(Mat, C[0], C[1], C[5], C[4], {0, -1, 0});
		Quad(Mat, C[3], C[2], C[6], C[7], {0, 1, 0});
		Quad(Mat, C[0], C[3], C[7], C[4], {-1, 0, 0});
		Quad(Mat, C[1], C[2], C[6], C[5], {1, 0, 0});
		if (bCountAdded) M.AddedVolumeM3 += (Mx.X - Mn.X) * (Mx.Y - Mn.Y) * (Mx.Z - Mn.Z);
	}
};

// A facade face of a section, parameterised as P(u, z, d) = A + T*u + Up*z + N*d.
struct Face
{
	Vec3 A, T, N;
	double W = 0.0;
	Vec3 P(double U, double Zc, double D) const { return A + T * U + Vec3{0, 0, Zc} + N * D; }
};

Face MakeFace(const Rect& F, int32_t Index)
{
	switch (Index)
	{
	case 0: return {{F.MinX, F.MinY, 0}, {1, 0, 0}, {0, -1, 0}, F.Width()};  // south
	case 1: return {{F.MaxX, F.MinY, 0}, {0, 1, 0}, {1, 0, 0}, F.Height()};  // east
	case 2: return {{F.MaxX, F.MaxY, 0}, {-1, 0, 0}, {0, 1, 0}, F.Width()};  // north
	default: return {{F.MinX, F.MaxY, 0}, {0, -1, 0}, {-1, 0, 0}, F.Height()}; // west
	}
}

struct Opening
{
	double U0, U1, Z0, Z1;
	bool bShop = false;
	bool bDoor = false;
};

// Wall quad on the plane d = 0 with a rectangular hole (or none) inside the cell.
void WallCell(MeshBuilder& B, const Face& F, double U0, double U1, double Z0, double Z1, const Opening* Hole, double D,
	const Vec3& Normal)
{
	auto Q = [&](double A0, double A1, double B0, double B1) {
		if (A1 - A0 < 1e-9 || B1 - B0 < 1e-9) return;
		B.Quad(MeshMaterial::Wall, F.P(A0, B0, D), F.P(A1, B0, D), F.P(A1, B1, D), F.P(A0, B1, D), Normal);
	};
	if (!Hole)
	{
		Q(U0, U1, Z0, Z1);
		return;
	}
	Q(U0, Hole->U0, Z0, Z1);
	Q(Hole->U1, U1, Z0, Z1);
	Q(Hole->U0, Hole->U1, Z0, Hole->Z0);
	Q(Hole->U0, Hole->U1, Hole->Z1, Z1);
}

// Reveal tube of an opening from d = D0 to d = D1 (D1 < D0, both relative to the outer plane).
void Reveal(MeshBuilder& B, const Face& F, const Opening& O, double D0, double D1)
{
	const Vec3 Up{0, 0, 1};
	B.Quad(MeshMaterial::Trim, F.P(O.U0, O.Z0, D0), F.P(O.U0, O.Z0, D1), F.P(O.U0, O.Z1, D1), F.P(O.U0, O.Z1, D0), F.T);
	B.Quad(MeshMaterial::Trim, F.P(O.U1, O.Z0, D0), F.P(O.U1, O.Z0, D1), F.P(O.U1, O.Z1, D1), F.P(O.U1, O.Z1, D0), F.T * -1.0);
	B.Quad(MeshMaterial::Trim, F.P(O.U0, O.Z0, D0), F.P(O.U1, O.Z0, D0), F.P(O.U1, O.Z0, D1), F.P(O.U0, O.Z0, D1), Up);
	B.Quad(MeshMaterial::Trim, F.P(O.U0, O.Z1, D0), F.P(O.U1, O.Z1, D0), F.P(O.U1, O.Z1, D1), F.P(O.U0, O.Z1, D1), Up * -1.0);
}

// Glazing in the plane d: frame border + panes, all coplanar so the surface stays closed.
void Glazing(MeshBuilder& B, const Face& F, const Opening& O, double D, double FrameM, const Vec3& Normal)
{
	const MeshMaterial PaneMat = O.bShop || O.bDoor ? MeshMaterial::Shopfront : MeshMaterial::Glass;
	const double W = O.U1 - O.U0, H = O.Z1 - O.Z0;
	const double Fr = (std::min)(FrameM, (std::min)(W, H) * 0.2);
	auto Q = [&](MeshMaterial Mat, double A0, double A1, double B0, double B1) {
		if (A1 - A0 < 1e-9 || B1 - B0 < 1e-9) return;
		B.Quad(Mat, F.P(A0, B0, D), F.P(A1, B0, D), F.P(A1, B1, D), F.P(A0, B1, D), Normal);
	};
	if (Fr <= 0.0)
	{
		Q(PaneMat, O.U0, O.U1, O.Z0, O.Z1);
		return;
	}
	Q(MeshMaterial::Frame, O.U0, O.U1, O.Z0, O.Z0 + Fr);
	Q(MeshMaterial::Frame, O.U0, O.U1, O.Z1 - Fr, O.Z1);
	Q(MeshMaterial::Frame, O.U0, O.U0 + Fr, O.Z0 + Fr, O.Z1 - Fr);
	Q(MeshMaterial::Frame, O.U1 - Fr, O.U1, O.Z0 + Fr, O.Z1 - Fr);
	const double In0 = O.U0 + Fr, In1 = O.U1 - Fr;
	if (W > 1.7 && !O.bDoor)
	{
		// Central mullion splits wide windows into two panes.
		const double Mid = (In0 + In1) * 0.5;
		Q(MeshMaterial::Frame, Mid - Fr * 0.5, Mid + Fr * 0.5, O.Z0 + Fr, O.Z1 - Fr);
		Q(PaneMat, In0, Mid - Fr * 0.5, O.Z0 + Fr, O.Z1 - Fr);
		Q(PaneMat, Mid + Fr * 0.5, In1, O.Z0 + Fr, O.Z1 - Fr);
	}
	else
	{
		Q(PaneMat, In0, In1, O.Z0 + Fr, O.Z1 - Fr);
	}
}

// Horizontal rectangle minus an inner hole, as four quads.
void RectWithHole(MeshBuilder& B, const Rect& O, const Rect& H, double Zc, const Vec3& Normal)
{
	auto Q = [&](double X0, double Y0, double X1, double Y1) {
		if (X1 - X0 < 1e-9 || Y1 - Y0 < 1e-9) return;
		B.Quad(MeshMaterial::Roof, {X0, Y0, Zc}, {X1, Y0, Zc}, {X1, Y1, Zc}, {X0, Y1, Zc}, Normal);
	};
	Q(O.MinX, O.MinY, O.MaxX, H.MinY);
	Q(O.MinX, H.MaxY, O.MaxX, O.MaxY);
	Q(O.MinX, H.MinY, H.MinX, H.MaxY);
	Q(H.MaxX, H.MinY, O.MaxX, H.MaxY);
}

struct RowInfo
{
	double Z0, Z1;
	bool bGround;
};

std::vector<RowInfo> Rows(const MassSection& S, const FacadeSpec& F)
{
	std::vector<RowInfo> Out;
	const bool bHasGround = S.BaseZ < 1e-6;
	double Z = S.BaseZ;
	const int32_t N = S.Floors;
	double Typical = (S.TopZ - S.BaseZ) / double(N);
	double GroundH = Typical;
	if (bHasGround && N > 1)
	{
		GroundH = (std::min)(F.GroundFloorHeightM, (S.TopZ - S.BaseZ) * 0.5);
		Typical = (S.TopZ - S.BaseZ - GroundH) / double(N - 1);
	}
	for (int32_t I = 0; I < N; ++I)
	{
		const double H = (I == 0 && bHasGround) ? GroundH : Typical;
		const double Z1 = (I == N - 1) ? S.TopZ : Z + H;
		Out.push_back({Z, Z1, I == 0 && bHasGround});
		Z = Z1;
	}
	return Out;
}
} // namespace

std::vector<double> FloorLevelsZ(const BuildingDesign& D)
{
	std::vector<double> Z;
	if (D.Sections.empty()) return Z;
	for (const RowInfo& R : Rows(D.Sections[0], D.Facade)) Z.push_back(R.Z0);
	Z.push_back(D.Sections[0].TopZ);
	return Z;
}

size_t BuildingMesh::TriangleCount() const
{
	size_t N = 0;
	for (const MeshSection& S : Sections) N += S.TriangleCount();
	return N;
}

size_t BuildingMesh::VertexCount() const
{
	size_t N = 0;
	for (const MeshSection& S : Sections) N += S.Positions.size();
	return N;
}

BuildingMesh BuildBuildingMesh(const BuildingDesign& D, const MeshOptions& Options)
{
	BuildingMesh M;
	MeshBuilder B(M);
	FacadeSpec F = D.Facade;

	// Window budget: widen bays until the estimated window count fits.
	{
		double Est = 0.0;
		for (const MassSection& S : D.Sections)
			Est += 2.0 * (S.Footprint.Width() + S.Footprint.Height()) / F.BayWidthM * double(S.Floors);
		while (Est > double(Options.MaxWindows) && F.BayWidthM < 50.0)
		{
			F.BayWidthM *= 1.25;
			Est /= 1.25;
		}
	}

	const Vec3 Up{0, 0, 1};
	for (size_t SI = 0; SI < D.Sections.size(); ++SI)
	{
		const MassSection& S = D.Sections[SI];
		const Rect& Fp = S.Footprint;
		// Roof cap (the bottom cap follows once we know whether the floor has a cutout).
		B.Quad(MeshMaterial::Roof, {Fp.MinX, Fp.MinY, S.TopZ}, {Fp.MaxX, Fp.MinY, S.TopZ}, {Fp.MaxX, Fp.MaxY, S.TopZ},
			{Fp.MinX, Fp.MaxY, S.TopZ}, Up);

		const std::vector<RowInfo> RowList = Rows(S, F);
		// Hollow shell for enterable ground floors (bottom section only, punched or curtain facades).
		const double Th = Options.WallThicknessM;
		int32_t HollowRows = 0;
		if (SI == 0 && Options.Lod == 0 && Options.HollowFloors > 0 && Th > 0.05 &&
			(std::min)(Fp.Width(), Fp.Height()) > 4.0 * F.CornerMarginM && F.CornerMarginM > Th + 0.05)
			HollowRows = (std::min)(Options.HollowFloors, int32_t(RowList.size()));
		if (HollowRows > 0)
		{
			const double ZTop = RowList[size_t(HollowRows - 1)].Z1;
			M.HollowTopZ = ZTop;
			const Rect In{Fp.MinX + Th, Fp.MinY + Th, Fp.MaxX - Th, Fp.MaxY - Th};
			// Void floor (walkable, faces up), optionally with a hole for stairs/lift down, and ceiling.
			const bool bCut = Options.bFloorCutout && In.Contains(Options.FloorCutout) && Options.FloorCutout.Area() > 0.0;
			if (bCut)
			{
				RectWithHole(B, In, Options.FloorCutout, S.BaseZ, Up);
				// The matching part of the outer bottom cap is removed below, keeping the surface closed.
			}
			else
				B.Quad(MeshMaterial::Roof, {In.MinX, In.MinY, S.BaseZ}, {In.MaxX, In.MinY, S.BaseZ}, {In.MaxX, In.MaxY, S.BaseZ},
					{In.MinX, In.MaxY, S.BaseZ}, Up);
			B.Quad(MeshMaterial::Roof, {In.MinX, In.MinY, ZTop}, {In.MaxX, In.MinY, ZTop}, {In.MaxX, In.MaxY, ZTop},
				{In.MinX, In.MaxY, ZTop}, Up * -1.0);
			M.RecessVolumeM3 += In.Area() * (ZTop - S.BaseZ);
			if (bCut)
				RectWithHole(B, Fp, Options.FloorCutout, S.BaseZ, Up * -1.0);
			else
				B.Quad(MeshMaterial::Roof, {Fp.MinX, Fp.MinY, S.BaseZ}, {Fp.MaxX, Fp.MinY, S.BaseZ}, {Fp.MaxX, Fp.MaxY, S.BaseZ},
					{Fp.MinX, Fp.MaxY, S.BaseZ}, Up * -1.0);
		}
		else
		{
			B.Quad(MeshMaterial::Roof, {Fp.MinX, Fp.MinY, S.BaseZ}, {Fp.MaxX, Fp.MinY, S.BaseZ}, {Fp.MaxX, Fp.MaxY, S.BaseZ},
				{Fp.MinX, Fp.MaxY, S.BaseZ}, Up * -1.0);
		}
		for (int32_t FaceIndex = 0; FaceIndex < 4; ++FaceIndex)
		{
			Face Fc = MakeFace(Fp, FaceIndex);
			Fc.A.Z = 0.0;
			const double Margin = (std::min)(F.CornerMarginM, Fc.W * 0.25);
			const double Usable = Fc.W - 2.0 * Margin;
			const bool bWindows = Options.Lod < 2 && Usable >= 1.2;
			const int32_t Bays = bWindows ? (std::max)(1, int32_t(std::lround(Usable / F.BayWidthM))) : 1;
			const double Bay = bWindows ? Usable / double(Bays) : Fc.W;

			if (!bWindows)
			{
				WallCell(B, Fc, 0.0, Fc.W, S.BaseZ, S.TopZ, nullptr, 0.0, Fc.N);
				continue;
			}
			// Corner strips.
			WallCell(B, Fc, 0.0, Margin, S.BaseZ, S.TopZ, nullptr, 0.0, Fc.N);
			WallCell(B, Fc, Fc.W - Margin, Fc.W, S.BaseZ, S.TopZ, nullptr, 0.0, Fc.N);
			const Vec3 Inward = Fc.N * -1.0;
			if (HollowRows > 0)
			{
				const double ZTop = RowList[size_t(HollowRows - 1)].Z1;
				WallCell(B, Fc, Th, Margin, S.BaseZ, ZTop, nullptr, -Th, Inward);
				WallCell(B, Fc, Fc.W - Margin, Fc.W - Th, S.BaseZ, ZTop, nullptr, -Th, Inward);
			}

			for (size_t RI = 0; RI < RowList.size(); ++RI)
			{
				const RowInfo& Row = RowList[RI];
				const double RowH = Row.Z1 - Row.Z0;
				for (int32_t BI = 0; BI < Bays; ++BI)
				{
					const double U0 = Margin + Bay * double(BI), U1 = U0 + Bay;
					const double Mid = (U0 + U1) * 0.5;
					Opening O{};
					bool bHole = true;
					if (Row.bGround && F.bShopfront)
					{
						O = {U0 + 0.2, U1 - 0.2, Row.Z0 + 0.3, Row.Z1 - (std::min)(0.9, RowH * 0.25), true, false};
					}
					else if (F.bCurtainWall)
					{
						const double Mullion = 0.08;
						O = {U0 + Mullion, U1 - Mullion, Row.Z0 + 0.12, Row.Z1 - (std::min)(0.35, RowH * 0.12), false, false};
					}
					else
					{
						const double Ww = Bay * F.WindowWidthRatio;
						const double Sill = Row.bGround ? (std::min)(F.SillHeightM, RowH * 0.3) : F.SillHeightM;
						const double Wh = (std::min)(RowH * F.WindowHeightRatio, RowH - Sill - 0.3);
						O = {Mid - Ww * 0.5, Mid + Ww * 0.5, Row.Z0 + Sill, Row.Z0 + Sill + Wh, false, false};
					}
					// Main entrance: recessed double door in the middle bay of the entrance face.
					if (Row.bGround && FaceIndex == D.EntranceFace && BI == Bays / 2)
					{
						const double Dw = (std::min)(2.2, Bay - 0.4);
						O = {Mid - Dw * 0.5, Mid + Dw * 0.5, Row.Z0, Row.Z0 + (std::min)(2.8, RowH - 0.4), true, true};
					}
					if (O.U1 - O.U0 < 0.3 || O.Z1 - O.Z0 < 0.3) bHole = false;

					if (!bHole && int32_t(RI) < HollowRows)
						WallCell(B, Fc, U0, U1, Row.Z0, Row.Z1, nullptr, -Th, Inward);
					if (!bHole || Options.Lod >= 1)
					{
						// LOD1: windows painted flush in the wall plane (still a closed surface).
						WallCell(B, Fc, U0, U1, Row.Z0, Row.Z1, bHole ? &O : nullptr, 0.0, Fc.N);
						if (bHole)
						{
							Glazing(B, Fc, O, 0.0, 0.0, Fc.N);
							++M.WindowCount;
						}
						continue;
					}
					if (int32_t(RI) < HollowRows)
					{
						// Opening through the whole wall: outer + inner wall, tube, double-sided glazing.
						WallCell(B, Fc, U0, U1, Row.Z0, Row.Z1, &O, 0.0, Fc.N);
						WallCell(B, Fc, U0, U1, Row.Z0, Row.Z1, &O, -Th, Inward);
						Reveal(B, Fc, O, 0.0, -Th);
						if (O.bDoor)
						{
							const Vec3 Bottom = Fc.P((O.U0 + O.U1) * 0.5, O.Z0, 0.0);
							M.Doors.push_back({Bottom, Fc.N, O.U1 - O.U0, O.Z1 - O.Z0});
						}
						else
						{
							Glazing(B, Fc, O, -Th * 0.5, F.FrameM, Fc.N);
							Glazing(B, Fc, O, -Th * 0.5, F.FrameM, Inward);
						}
						M.RecessVolumeM3 += (O.U1 - O.U0) * (O.Z1 - O.Z0) * Th;
						++M.WindowCount;
						continue;
					}
					WallCell(B, Fc, U0, U1, Row.Z0, Row.Z1, &O, 0.0, Fc.N);
					const double Depth = O.bDoor ? (std::max)(F.RecessM, 0.6) : F.RecessM;
					Reveal(B, Fc, O, 0.0, -Depth);
					Glazing(B, Fc, O, -Depth, O.bDoor ? 0.08 : F.FrameM, Fc.N);
					M.RecessVolumeM3 += (O.U1 - O.U0) * (O.Z1 - O.Z0) * Depth;
					++M.WindowCount;

					// Projecting sills (punched windows only).
					if (!F.bCurtainWall && !O.bShop && O.Z0 - Row.Z0 > 0.1)
					{
						const Vec3 A = Fc.P(O.U0 - 0.05, O.Z0 - 0.06, 0.0), Bp = Fc.P(O.U1 + 0.05, O.Z0, 0.09);
						B.Box(MeshMaterial::Trim, {(std::min)(A.X, Bp.X), (std::min)(A.Y, Bp.Y), A.Z},
							{(std::max)(A.X, Bp.X), (std::max)(A.Y, Bp.Y), Bp.Z});
					}
					// Balconies: slab + glass balustrade, not on the bottom row of a section.
					if (F.bBalconies && RI > 0 && !Row.bGround && (BI % (std::max)(1, F.BalconyEvery)) == 0)
					{
						const double Bw0 = U0 + 0.15, Bw1 = U1 - 0.15, Depth2 = 1.4;
						const Vec3 S0 = Fc.P(Bw0, Row.Z0 - 0.18, 0.0), S1 = Fc.P(Bw1, Row.Z0, Depth2);
						B.Box(MeshMaterial::Trim, {(std::min)(S0.X, S1.X), (std::min)(S0.Y, S1.Y), S0.Z},
							{(std::max)(S0.X, S1.X), (std::max)(S0.Y, S1.Y), S1.Z});
						const Vec3 G0 = Fc.P(Bw0, Row.Z0, Depth2 - 0.04), G1 = Fc.P(Bw1, Row.Z0 + 1.05, Depth2);
						B.Box(MeshMaterial::Glass, {(std::min)(G0.X, G1.X), (std::min)(G0.Y, G1.Y), G0.Z},
							{(std::max)(G0.X, G1.X), (std::max)(G0.Y, G1.Y), G1.Z});
					}
				}
			}
			// Shopfront canopy over the ground floor.
			if (F.bShopfront && Options.Lod == 0 && !RowList.empty() && RowList[0].bGround)
			{
				const double Zc = RowList[0].Z1 - 0.75;
				const Vec3 C0 = Fc.P(Margin, Zc, 0.0), C1 = Fc.P(Fc.W - Margin, Zc + 0.25, 1.8);
				B.Box(MeshMaterial::Trim, {(std::min)(C0.X, C1.X), (std::min)(C0.Y, C1.Y), C0.Z},
					{(std::max)(C0.X, C1.X), (std::max)(C0.Y, C1.Y), C1.Z});
			}
		}

		// Projecting perimeter bands: floor bands and the cornice (4 boxes, corners owned by S/N).
		auto Ring = [&](double Z0, double Z1, double P) {
			B.Box(MeshMaterial::Trim, {Fp.MinX - P, Fp.MinY - P, Z0}, {Fp.MaxX + P, Fp.MinY, Z1});
			B.Box(MeshMaterial::Trim, {Fp.MinX - P, Fp.MaxY, Z0}, {Fp.MaxX + P, Fp.MaxY + P, Z1});
			B.Box(MeshMaterial::Trim, {Fp.MaxX, Fp.MinY, Z0}, {Fp.MaxX + P, Fp.MaxY, Z1});
			B.Box(MeshMaterial::Trim, {Fp.MinX - P, Fp.MinY, Z0}, {Fp.MinX, Fp.MaxY, Z1});
		};
		if (Options.Lod == 0)
		{
			// Bands sit just below each floor line and clear of balconies (style never combines both
			// on the same rows: bands are skipped where balconies are present).
			if (F.bFloorBands && !F.bBalconies)
				for (size_t RI = 1; RI < RowList.size(); ++RI) Ring(RowList[RI].Z0 - 0.22, RowList[RI].Z0 - 0.04, 0.12);
			if (F.bCornice) Ring(S.TopZ - 0.45, S.TopZ - 0.05, 0.35);
		}
	}

	// Roof features on the top section.
	const MassSection& Top = D.Sections.back();
	const Rect& T = Top.Footprint;
	const Vec2 C = T.Center();
	switch (D.Roof)
	{
	case RoofKind::Terrace:
	case RoofKind::Flat:
		if (Options.Lod < 2)
		{
			// Parapet: four boxes on the roof edge.
			const double Th = 0.25, H = D.Roof == RoofKind::Terrace ? 1.1 : 0.6;
			B.Box(MeshMaterial::Trim, {T.MinX, T.MinY, Top.TopZ}, {T.MaxX, T.MinY + Th, Top.TopZ + H});
			B.Box(MeshMaterial::Trim, {T.MinX, T.MaxY - Th, Top.TopZ}, {T.MaxX, T.MaxY, Top.TopZ + H});
			B.Box(MeshMaterial::Trim, {T.MinX, T.MinY + Th, Top.TopZ}, {T.MinX + Th, T.MaxY - Th, Top.TopZ + H});
			B.Box(MeshMaterial::Trim, {T.MaxX - Th, T.MinY + Th, Top.TopZ}, {T.MaxX, T.MaxY - Th, Top.TopZ + H});
			// Plant room.
			const double Pw = (std::min)(8.0, T.Width() * 0.3), Pd = (std::min)(6.0, T.Height() * 0.3);
			B.Box(MeshMaterial::Wall, {C.X - Pw * 0.5, C.Y - Pd * 0.5, Top.TopZ}, {C.X + Pw * 0.5, C.Y + Pd * 0.5, Top.TopZ + 3.0});
		}
		break;
	case RoofKind::Crown:
	{
		// Glazed lantern on a set-back plinth.
		const double W = T.Width() * 0.7, Dd = T.Height() * 0.7, H = (std::min)(18.0, Top.TopZ * 0.06 + 6.0);
		B.Box(MeshMaterial::Glass, {C.X - W * 0.5, C.Y - Dd * 0.5, Top.TopZ}, {C.X + W * 0.5, C.Y + Dd * 0.5, Top.TopZ + H});
		B.Box(MeshMaterial::Trim, {C.X - W * 0.3, C.Y - Dd * 0.3, Top.TopZ + H}, {C.X + W * 0.3, C.Y + Dd * 0.3, Top.TopZ + H + 3.0});
		break;
	}
	case RoofKind::Spire:
	{
		const double S = (std::min)(T.Width(), T.Height()) * 0.25, H = D.SpireHeightM;
		const Vec3 P0{C.X - S, C.Y - S, Top.TopZ}, P1{C.X + S, C.Y - S, Top.TopZ}, P2{C.X + S, C.Y + S, Top.TopZ},
			P3{C.X - S, C.Y + S, Top.TopZ}, Apex{C.X, C.Y, Top.TopZ + H};
		B.Quad(MeshMaterial::Trim, P0, P1, P2, P3, Up * -1.0);
		B.Tri(MeshMaterial::Trim, P0, P1, Apex, Cross(P1 - P0, Apex - P0));
		B.Tri(MeshMaterial::Trim, P1, P2, Apex, Cross(P2 - P1, Apex - P1));
		B.Tri(MeshMaterial::Trim, P2, P3, Apex, Cross(P3 - P2, Apex - P2));
		B.Tri(MeshMaterial::Trim, P3, P0, Apex, Cross(P0 - P3, Apex - P3));
		M.AddedVolumeM3 += (2.0 * S) * (2.0 * S) * H / 3.0;
		break;
	}
	case RoofKind::Helipad:
	{
		const double R = (std::min)(T.Width(), T.Height()) * 0.4;
		B.Box(MeshMaterial::Roof, {C.X - R, C.Y - R, Top.TopZ}, {C.X + R, C.Y + R, Top.TopZ + 0.4});
		break;
	}
	case RoofKind::Pitched:
	{
		// Gable along the longer side.
		const double H = (std::min)(T.Width(), T.Height()) * 0.35;
		const bool bAlongX = T.Width() >= T.Height();
		const double Z0 = Top.TopZ, Z1 = Top.TopZ + H;
		if (bAlongX)
		{
			const double Ym = C.Y;
			const Vec3 A0{T.MinX, T.MinY, Z0}, A1{T.MaxX, T.MinY, Z0}, B0{T.MinX, T.MaxY, Z0}, B1{T.MaxX, T.MaxY, Z0};
			const Vec3 R0{T.MinX, Ym, Z1}, R1{T.MaxX, Ym, Z1};
			B.Quad(MeshMaterial::Roof, A0, A1, B1, B0, Up * -1.0);
			B.Quad(MeshMaterial::Roof, A0, A1, R1, R0, Cross(A1 - A0, R0 - A0));
			B.Quad(MeshMaterial::Roof, B1, B0, R0, R1, Cross(B0 - B1, R1 - B1));
			B.Tri(MeshMaterial::Wall, A0, R0, B0, {-1, 0, 0});
			B.Tri(MeshMaterial::Wall, A1, B1, R1, {1, 0, 0});
		}
		else
		{
			const double Xm = C.X;
			const Vec3 A0{T.MinX, T.MinY, Z0}, A1{T.MinX, T.MaxY, Z0}, B0{T.MaxX, T.MinY, Z0}, B1{T.MaxX, T.MaxY, Z0};
			const Vec3 R0{Xm, T.MinY, Z1}, R1{Xm, T.MaxY, Z1};
			B.Quad(MeshMaterial::Roof, A0, B0, B1, A1, Up * -1.0);
			B.Quad(MeshMaterial::Roof, A0, A1, R1, R0, Cross(R0 - A0, A1 - A0));
			B.Quad(MeshMaterial::Roof, B0, B1, R1, R0, Cross(B1 - B0, R0 - B0));
			B.Tri(MeshMaterial::Wall, A0, B0, R0, {0, -1, 0});
			B.Tri(MeshMaterial::Wall, A1, B1, R1, {0, 1, 0});
		}
		M.AddedVolumeM3 += T.Width() * T.Height() * H * 0.5;
		break;
	}
	default: break;
	}
	return M;
}

double SignedVolume(const BuildingMesh& M)
{
	double V = 0.0;
	for (const MeshSection& S : M.Sections)
		for (size_t I = 0; I + 2 < S.Indices.size(); I += 3)
		{
			const Vec3& A = S.Positions[S.Indices[I]];
			const Vec3& B = S.Positions[S.Indices[I + 1]];
			const Vec3& C = S.Positions[S.Indices[I + 2]];
			V += Dot(A, Cross(B, C));
		}
	return V / 6.0;
}

std::string ValidateMesh(const BuildingMesh& M)
{
	for (size_t Mi = 0; Mi < size_t(MeshMaterial::Count); ++Mi)
	{
		const MeshSection& S = M.Sections[Mi];
		if (S.Normals.size() != S.Positions.size() || S.UVs.size() != S.Positions.size())
			return std::string(MeshMaterialName(MeshMaterial(Mi))) + ": attribute count mismatch";
		if (S.Indices.size() % 3 != 0) return "index count not a multiple of 3";
		for (size_t I = 0; I < S.Indices.size(); I += 3)
		{
			for (size_t K = 0; K < 3; ++K)
				if (S.Indices[I + K] >= S.Positions.size()) return "index out of range";
			const Vec3& A = S.Positions[S.Indices[I]];
			const Vec3& B = S.Positions[S.Indices[I + 1]];
			const Vec3& C = S.Positions[S.Indices[I + 2]];
			const Vec3 G = Cross(B - A, C - A);
			if (Length(G) < 1e-10) return "degenerate triangle";
			const Vec3& N = S.Normals[S.Indices[I]];
			if (std::fabs(Length(N) - 1.0) > 1e-6) return "normal not unit length";
			if (Dot(G, N) <= 0.0) return std::string(MeshMaterialName(MeshMaterial(Mi))) + ": winding disagrees with normal";
		}
	}
	return "";
}
} // namespace genesis
