#include "Genesis/District.h"

#include <map>
#include <numeric>
#include <set>
#include <utility>

namespace genesis
{
double RoadWidthM(RoadClass C)
{
	switch (C)
	{
	case RoadClass::CoastBoulevard: return 44.0; // 2x2 lanes, tram, cycle paths, palm promenade
	case RoadClass::Boulevard: return 40.0;      // 2x3 lanes, central tram, trees
	case RoadClass::Avenue: return 28.0;
	case RoadClass::Street: return 14.0;
	}
	return 14.0;
}

const char* ZoneName(Zone Z)
{
	static const char* Names[] = {"TransitHub", "Business", "HistoricCore", "Retail", "Residential", "LuxuryResidential", "Civic", "Park", "Marina", "Beach"};
	return Z < Zone::Count ? Names[int32_t(Z)] : "?";
}

const char* BuildingUseName(BuildingUse U)
{
	static const char* Names[] = {"Station", "OfficeTower", "MixedUse", "Apartments", "Townhouse", "Villa", "Mall", "Hotel", "Hospital", "Police",
		"FireStation", "Cinema", "Nightclub", "Restaurant", "Cafe", "ParkingGarage", "MarinaClub", "ParkPavilion", "BeachClub"};
	return U < BuildingUse::Count ? Names[int32_t(U)] : "?";
}

int32_t DistrictPlan::CountUse(BuildingUse U) const
{
	int32_t N = 0;
	for (const Lot& L : Lots) N += L.Use == U ? 1 : 0;
	return N;
}

double DistrictPlan::TotalRoadLengthM() const
{
	double Sum = 0.0;
	for (const RoadSegment& R : Roads)
	{
		const Vec2& A = Nodes[size_t(R.NodeA)];
		const Vec2& B = Nodes[size_t(R.NodeB)];
		Sum += std::hypot(B.X - A.X, B.Y - A.Y);
	}
	return Sum;
}

namespace
{
struct Line
{
	double Pos = 0.0;      // x for vertical, y for horizontal
	double From = 0.0, To = 0.0;
	RoadClass Class = RoadClass::Street;
	bool bTram = false;
	bool bPalms = false;
	std::set<double> Stops;
};

// Generates primary line positions with a large gap reserved around the hub.
std::vector<double> PrimaryPositions(double Start, double End, double HubCenter, double HubHalf, double Spacing, Rng& R)
{
	std::vector<double> Left, Right;
	for (double P = HubCenter - HubHalf; P > Start + Spacing * 0.6; P -= Spacing * R.Range(0.85, 1.15)) Left.push_back(P);
	for (double P = HubCenter + HubHalf; P < End - Spacing * 0.6; P += Spacing * R.Range(0.85, 1.15)) Right.push_back(P);
	std::vector<double> Out;
	Out.push_back(Start);
	for (auto It = Left.rbegin(); It != Left.rend(); ++It) Out.push_back(*It);
	for (double P : Right) Out.push_back(P);
	Out.push_back(End);
	return Out;
}

double FloorHeight(BuildingUse U)
{
	switch (U)
	{
	case BuildingUse::OfficeTower:
	case BuildingUse::Hotel:
	case BuildingUse::Hospital: return 4.0;
	case BuildingUse::Mall:
	case BuildingUse::Station: return 7.0;
	case BuildingUse::ParkingGarage: return 3.0;
	default: return 3.2;
	}
}

void SetProgram(Lot& L, BuildingUse U, int32_t Floors, Rng& R)
{
	L.Use = U;
	L.Floors = (std::max)(1, Floors);
	L.HeightM = 2.0 + L.Floors * FloorHeight(U) + (L.Floors > 1 ? 1.5 : 0.0); // ground floor taller
	(void)R;
}
} // namespace

DistrictPlan GenerateDistrict(const DistrictSpec& Spec)
{
	DistrictPlan P;
	P.Spec = Spec;
	Rng R(Spec.Seed);

	const double HubX = Spec.SizeXM * 0.5;
	const double HubY = Spec.BeachDepthM + (Spec.SizeYM - Spec.BeachDepthM) * 0.42;
	const std::vector<double> Xs = PrimaryPositions(0.0, Spec.SizeXM, HubX, 245.0, Spec.PrimarySpacingM, R);
	const std::vector<double> Ys = PrimaryPositions(Spec.BeachDepthM, Spec.SizeYM, HubY, 185.0, Spec.PrimarySpacingM, R);
	const int32_t Nx = int32_t(Xs.size()) - 1;
	const int32_t Ny = int32_t(Ys.size()) - 1;

	std::vector<Line> Vert, Horz;
	for (size_t I = 0; I < Xs.size(); ++I)
	{
		Line L;
		L.Pos = Xs[I];
		L.From = Ys.front();
		L.To = Ys.back();
		const bool bEdge = I == 0 || I + 1 == Xs.size();
		L.Class = bEdge ? RoadClass::Avenue : (I % 2 == 1 ? RoadClass::Boulevard : RoadClass::Avenue);
		L.bTram = L.Class == RoadClass::Boulevard;
		L.bPalms = L.Class == RoadClass::Boulevard;
		Vert.push_back(L);
	}
	for (size_t I = 0; I < Ys.size(); ++I)
	{
		Line L;
		L.Pos = Ys[I];
		L.From = Xs.front();
		L.To = Xs.back();
		const bool bEdge = I + 1 == Ys.size();
		L.Class = I == 0 ? RoadClass::CoastBoulevard : (bEdge ? RoadClass::Avenue : (I % 2 == 1 ? RoadClass::Boulevard : RoadClass::Avenue));
		L.bTram = L.Class != RoadClass::Avenue;
		L.bPalms = L.Class != RoadClass::Avenue;
		Horz.push_back(L);
	}

	// Zoning per primary cell.
	int32_t HubI = 0, HubJ = 0;
	for (int32_t I = 0; I < Nx; ++I)
		if (HubX > Xs[size_t(I)] && HubX < Xs[size_t(I) + 1]) HubI = I;
	for (int32_t J = 0; J < Ny; ++J)
		if (HubY > Ys[size_t(J)] && HubY < Ys[size_t(J) + 1]) HubJ = J;
	int32_t CivicI = -1, CivicJ = -1;
	double BestCivic = 1e18;
	std::vector<Zone> CellZone(size_t(Nx * Ny), Zone::Residential);
	for (int32_t J = 0; J < Ny; ++J)
		for (int32_t I = 0; I < Nx; ++I)
		{
			const double U = ((Xs[size_t(I)] + Xs[size_t(I) + 1]) * 0.5) / Spec.SizeXM;
			const double V = ((Ys[size_t(J)] + Ys[size_t(J) + 1]) * 0.5 - Spec.BeachDepthM) / (Spec.SizeYM - Spec.BeachDepthM);
			Zone Z = Zone::Residential;
			const int32_t Di = std::abs(I - HubI), Dj = std::abs(J - HubJ);
			if (I == HubI && J == HubJ) Z = Zone::TransitHub;
			else if (J == 0 && U > 0.78) Z = Zone::Marina;
			else if (J == 0 && U < 0.38) Z = Zone::LuxuryResidential;
			else if (J == 0) Z = Zone::Retail;
			else if (Di <= 1 && Dj <= 1) Z = Zone::Business;
			else if (U < 0.42 && V > 0.45) Z = Zone::HistoricCore;
			else if (V > 0.82 && U > 0.42 && U < 0.68) Z = Zone::Park;
			else if (U > 0.6 && V < 0.7) Z = Zone::Retail;
			CellZone[size_t(J * Nx + I)] = Z;
			const double DC = std::hypot(U - 0.78, V - 0.85);
			if (Z == Zone::Residential && DC < BestCivic)
			{
				BestCivic = DC;
				CivicI = I;
				CivicJ = J;
			}
		}
	if (CivicI >= 0) CellZone[size_t(CivicJ * Nx + CivicI)] = Zone::Civic;

	auto SecondarySpacing = [](Zone Z) {
		switch (Z)
		{
		case Zone::HistoricCore: return 80.0;
		case Zone::Business: return 160.0;
		case Zone::Retail: return 150.0;
		case Zone::Residential: return 115.0;
		case Zone::LuxuryResidential: return 130.0;
		default: return 1e9; // no subdivision
		}
	};

	// Sub-cells and secondary streets.
	struct SubCell
	{
		double X0, X1, Y0, Y1;
		RoadClass L, Rt, B, T;
		Zone Z;
	};
	std::vector<SubCell> Cells;
	for (int32_t J = 0; J < Ny; ++J)
		for (int32_t I = 0; I < Nx; ++I)
		{
			const Zone Z = CellZone[size_t(J * Nx + I)];
			const double X0 = Xs[size_t(I)], X1 = Xs[size_t(I) + 1], Y0 = Ys[size_t(J)], Y1 = Ys[size_t(J) + 1];
			const double Sp = SecondarySpacing(Z);
			const int32_t Sx = (std::max)(1, int32_t(std::lround((X1 - X0) / Sp)));
			const int32_t Sy = (std::max)(1, int32_t(std::lround((Y1 - Y0) / Sp)));
			std::vector<double> Cx, Cy;
			for (int32_t K = 0; K <= Sx; ++K) Cx.push_back(X0 + (X1 - X0) * K / Sx);
			for (int32_t K = 0; K <= Sy; ++K) Cy.push_back(Y0 + (Y1 - Y0) * K / Sy);
			for (int32_t K = 1; K < Sx; ++K)
			{
				Line L;
				L.Pos = Cx[size_t(K)];
				L.From = Y0;
				L.To = Y1;
				Vert.push_back(L);
			}
			for (int32_t K = 1; K < Sy; ++K)
			{
				Line L;
				L.Pos = Cy[size_t(K)];
				L.From = X0;
				L.To = X1;
				Horz.push_back(L);
			}
			for (int32_t A = 0; A < Sx; ++A)
				for (int32_t B = 0; B < Sy; ++B)
				{
					SubCell C;
					C.X0 = Cx[size_t(A)];
					C.X1 = Cx[size_t(A) + 1];
					C.Y0 = Cy[size_t(B)];
					C.Y1 = Cy[size_t(B) + 1];
					C.L = A == 0 ? Vert[size_t(I)].Class : RoadClass::Street;
					C.Rt = A == Sx - 1 ? Vert[size_t(I) + 1].Class : RoadClass::Street;
					C.B = B == 0 ? Horz[size_t(J)].Class : RoadClass::Street;
					C.T = B == Sy - 1 ? Horz[size_t(J) + 1].Class : RoadClass::Street;
					C.Z = Z;
					Cells.push_back(C);
				}
		}

	// Road graph: intersections become nodes, lines are split between consecutive stops.
	const double Eps = 1e-3;
	for (Line& V : Vert)
		for (Line& H : Horz)
			if (H.Pos >= V.From - Eps && H.Pos <= V.To + Eps && V.Pos >= H.From - Eps && V.Pos <= H.To + Eps)
			{
				V.Stops.insert(H.Pos);
				H.Stops.insert(V.Pos);
			}
	std::map<std::pair<int64_t, int64_t>, int32_t> NodeIds;
	auto NodeAt = [&](double X, double Y) {
		const std::pair<int64_t, int64_t> Key(std::llround(X * 10.0), std::llround(Y * 10.0));
		auto It = NodeIds.find(Key);
		if (It != NodeIds.end()) return It->second;
		const int32_t Id = int32_t(P.Nodes.size());
		P.Nodes.push_back({X, Y});
		NodeIds[Key] = Id;
		return Id;
	};
	auto Emit = [&](const Line& L, bool bVertical) {
		const std::vector<double> S(L.Stops.begin(), L.Stops.end());
		for (size_t K = 0; K + 1 < S.size(); ++K)
		{
			RoadSegment Seg;
			Seg.NodeA = bVertical ? NodeAt(L.Pos, S[K]) : NodeAt(S[K], L.Pos);
			Seg.NodeB = bVertical ? NodeAt(L.Pos, S[K + 1]) : NodeAt(S[K + 1], L.Pos);
			Seg.Class = L.Class;
			Seg.bTram = L.bTram;
			Seg.bPalms = L.bPalms;
			P.Roads.push_back(Seg);
		}
	};
	for (const Line& V : Vert) Emit(V, true);
	for (const Line& H : Horz) Emit(H, false);

	// Blocks and lots.
	for (const SubCell& C : Cells)
	{
		Block Bk;
		Bk.BlockZone = C.Z;
		Bk.Bounds.MinX = C.X0 + RoadWidthM(C.L) * 0.5 + Spec.SidewalkM;
		Bk.Bounds.MaxX = C.X1 - RoadWidthM(C.Rt) * 0.5 - Spec.SidewalkM;
		Bk.Bounds.MinY = C.Y0 + RoadWidthM(C.B) * 0.5 + Spec.SidewalkM;
		Bk.Bounds.MaxY = C.Y1 - RoadWidthM(C.T) * 0.5 - Spec.SidewalkM;
		if (Bk.Bounds.Width() < 10.0 || Bk.Bounds.Height() < 10.0) continue;
		const int32_t BlockIndex = int32_t(P.Blocks.size());
		P.Blocks.push_back(Bk);
		const Rect& B = Bk.Bounds;

		auto AddLot = [&](const Rect& F, BuildingUse U, int32_t Floors) {
			Lot L;
			L.Footprint = F;
			L.LotZone = C.Z;
			L.BlockIndex = BlockIndex;
			SetProgram(L, U, Floors, R);
			P.Lots.push_back(L);
			return &P.Lots.back();
		};
		// Splits the block into frontage strips along its longer side (two rows when deep).
		auto Strips = [&](double MinW, double MaxW, double MaxDepth, auto&& Make) {
			const bool bAlongX = B.Width() >= B.Height();
			const double Len = bAlongX ? B.Width() : B.Height();
			const double Depth = bAlongX ? B.Height() : B.Width();
			const int32_t Rows = Depth > 2.0 * MaxDepth ? 2 : 1;
			// Cut lines are computed once as absolute coordinates, so neighbouring lots share
			// bit-identical edges (no slivers or overlaps from floating-point rounding).
			const double LenOrigin = bAlongX ? B.MinX : B.MinY;
			const double DepthOrigin = bAlongX ? B.MinY : B.MinX;
			std::vector<double> RowCuts;
			for (int32_t Row = 0; Row <= Rows; ++Row) RowCuts.push_back(Row == Rows ? DepthOrigin + Depth : DepthOrigin + Depth * Row / Rows);
			for (int32_t Row = 0; Row < Rows; ++Row)
			{
				std::vector<double> Cuts{LenOrigin};
				double Pos = 0.0;
				while (Pos < Len - 1e-6)
				{
					double W = R.Range(MinW, MaxW);
					if (Len - (Pos + W) < MinW) W = Len - Pos;
					Pos += W;
					Cuts.push_back(Len - Pos < 1e-6 ? LenOrigin + Len : LenOrigin + Pos);
				}
				Cuts.back() = bAlongX ? B.MaxX : B.MaxY;
				RowCuts.back() = bAlongX ? B.MaxY : B.MaxX;
				for (size_t K = 0; K + 1 < Cuts.size(); ++K)
				{
					Rect F;
					if (bAlongX) F = {Cuts[K], RowCuts[size_t(Row)], Cuts[K + 1], RowCuts[size_t(Row) + 1]};
					else F = {RowCuts[size_t(Row)], Cuts[K], RowCuts[size_t(Row) + 1], Cuts[K + 1]};
					Make(F);
				}
			}
		};

		switch (C.Z)
		{
		case Zone::TransitHub:
		{
			Lot* L = AddLot(B, BuildingUse::Station, 4);
			L->HeightM = 36.0; // street level, mezzanine, +1 rail deck under a long-span roof
			L->BasementLevels = 2; // -1 metro, -2 parking and services
			L->bInterior = true;
			P.StationFootprint = B;
			break;
		}
		case Zone::Business:
			Strips(55.0, 90.0, 1e9, [&](const Rect& F) {
				const bool bTower = R.Chance(0.75);
				Lot* L = AddLot(F, bTower ? BuildingUse::OfficeTower : BuildingUse::MixedUse, bTower ? R.RangeInt(22, 88) : R.RangeInt(12, 30));
				L->BasementLevels = 3;
				L->bGroundFloorShops = true;
				L->bInterior = R.Chance(0.25); // lobby and selected floors
			});
			break;
		case Zone::HistoricCore:
			Strips(8.0, 15.0, 22.0, [&](const Rect& F) {
				Lot* L = AddLot(F, R.Chance(0.5) ? BuildingUse::Townhouse : BuildingUse::MixedUse, R.RangeInt(3, 6));
				L->bGroundFloorShops = L->Use == BuildingUse::MixedUse;
			});
			break;
		case Zone::Retail:
			Strips(22.0, 38.0, 45.0, [&](const Rect& F) {
				Lot* L = AddLot(F, BuildingUse::MixedUse, R.RangeInt(4, 11));
				L->bGroundFloorShops = true;
				L->BasementLevels = 1;
			});
			break;
		case Zone::Residential:
			Strips(20.0, 34.0, 35.0, [&](const Rect& F) {
				Lot* L = AddLot(F, BuildingUse::Apartments, R.RangeInt(5, 14));
				L->BasementLevels = 1;
			});
			break;
		case Zone::LuxuryResidential:
			Strips(26.0, 45.0, 50.0, [&](const Rect& F) {
				const bool bVilla = R.Chance(0.3);
				Lot* L = AddLot(F, bVilla ? BuildingUse::Villa : BuildingUse::Apartments, bVilla ? R.RangeInt(2, 3) : R.RangeInt(8, 24));
				L->BasementLevels = 1;
			});
			break;
		case Zone::Civic:
		{
			const double W3 = B.Width() / 3.0;
			Lot* H = AddLot({B.MinX, B.MinY, B.MinX + 2 * W3, B.MaxY}, BuildingUse::Hospital, 9);
			H->bInterior = true;
			H->BasementLevels = 2;
			Lot* Po = AddLot({B.MinX + 2 * W3, B.MinY, B.MaxX, B.MinY + B.Height() * 0.5}, BuildingUse::Police, 5);
			Po->bInterior = true;
			Lot* Fi = AddLot({B.MinX + 2 * W3, B.MinY + B.Height() * 0.5, B.MaxX, B.MaxY}, BuildingUse::FireStation, 3);
			Fi->bInterior = true;
			break;
		}
		case Zone::Park:
		{
			const Vec2 Ct = B.Center();
			Lot* L = AddLot({Ct.X - 15.0, Ct.Y - 12.0, Ct.X + 15.0, Ct.Y + 12.0}, BuildingUse::ParkPavilion, 1);
			L->bInterior = true;
			break;
		}
		case Zone::Marina:
		{
			const double Split = B.MinY + B.Height() * 0.62;
			const Rect Basin{B.MinX, B.MinY, B.MaxX, Split};
			if (P.MarinaBasin.Area() <= 0.0) P.MarinaBasin = Basin;
			else // several marina blocks: the basin is their bounding box (bridges carry the roads across)
				P.MarinaBasin = {(std::min)(P.MarinaBasin.MinX, Basin.MinX), (std::min)(P.MarinaBasin.MinY, Basin.MinY),
					(std::max)(P.MarinaBasin.MaxX, Basin.MaxX), (std::max)(P.MarinaBasin.MaxY, Basin.MaxY)};
			Lot* L = AddLot({B.MinX, Split, B.MinX + (std::min)(120.0, B.Width()), B.MaxY}, BuildingUse::MarinaClub, 3);
			L->bInterior = true;
			break;
		}
		default: break;
		}
	}

	// Beach in front of the coastal boulevard, west of the marina.
	const double BeachTop = Ys.front() - RoadWidthM(RoadClass::CoastBoulevard) * 0.5 - Spec.SidewalkM;
	const double BeachEnd = P.MarinaBasin.Width() > 0.0 ? P.MarinaBasin.MinX : Spec.SizeXM;
	P.BeachArea = {0.0, 0.0, BeachEnd, BeachTop};

	// Landmark programme: convert lots deterministically so the district always contains them.
	auto Convert = [&](Zone Z1, Zone Z2, BuildingUse From, BuildingUse To, int32_t Count, int32_t Floors, bool bInterior, bool bPreferCoast) {
		std::vector<size_t> Cand;
		for (size_t I = 0; I < P.Lots.size(); ++I)
			if ((P.Lots[I].LotZone == Z1 || P.Lots[I].LotZone == Z2) && P.Lots[I].Use == From) Cand.push_back(I);
		if (bPreferCoast)
			std::sort(Cand.begin(), Cand.end(), [&](size_t A, size_t B) { return P.Lots[A].Footprint.MinY < P.Lots[B].Footprint.MinY; });
		else
			for (size_t I = Cand.size(); I > 1; --I) std::swap(Cand[I - 1], Cand[size_t(R.RangeInt(0, int32_t(I) - 1))]);
		int32_t Done = 0;
		for (size_t K = 0; K < Cand.size() && Done < Count; ++K)
		{
			Lot& L = P.Lots[Cand[K]];
			SetProgram(L, To, Floors > 0 ? Floors : L.Floors, R);
			L.bInterior = bInterior;
			++Done;
		}
	};
	// Mall: the largest retail block becomes one building.
	{
		int32_t Best = -1;
		for (size_t I = 0; I < P.Blocks.size(); ++I)
			if (P.Blocks[I].BlockZone == Zone::Retail && (Best < 0 || P.Blocks[I].Bounds.Area() > P.Blocks[size_t(Best)].Bounds.Area())) Best = int32_t(I);
		if (Best >= 0)
		{
			P.Lots.erase(std::remove_if(P.Lots.begin(), P.Lots.end(), [&](const Lot& L) { return L.BlockIndex == Best; }), P.Lots.end());
			Lot M;
			M.Footprint = P.Blocks[size_t(Best)].Bounds;
			M.LotZone = Zone::Retail;
			M.BlockIndex = Best;
			SetProgram(M, BuildingUse::Mall, 5, R);
			M.BasementLevels = 2;
			M.bInterior = true;
			P.Lots.push_back(M);
		}
	}
	Convert(Zone::LuxuryResidential, Zone::Retail, BuildingUse::Apartments, BuildingUse::Hotel, 2, 24, true, true);
	Convert(Zone::Retail, Zone::Retail, BuildingUse::MixedUse, BuildingUse::Hotel, 2, 16, true, true);
	Convert(Zone::Business, Zone::Business, BuildingUse::OfficeTower, BuildingUse::Hotel, 1, 45, true, false);
	Convert(Zone::Retail, Zone::Retail, BuildingUse::MixedUse, BuildingUse::Cinema, 1, 3, true, false);
	Convert(Zone::Retail, Zone::Retail, BuildingUse::MixedUse, BuildingUse::ParkingGarage, 1, 7, true, false);
	Convert(Zone::HistoricCore, Zone::Business, BuildingUse::MixedUse, BuildingUse::Nightclub, 2, 0, true, false);
	Convert(Zone::HistoricCore, Zone::Retail, BuildingUse::MixedUse, BuildingUse::Restaurant, 8, 0, true, false);
	Convert(Zone::HistoricCore, Zone::Retail, BuildingUse::MixedUse, BuildingUse::Cafe, 8, 0, true, false);
	Convert(Zone::HistoricCore, Zone::HistoricCore, BuildingUse::Townhouse, BuildingUse::Cafe, 4, 0, true, false);
	Convert(Zone::Residential, Zone::Residential, BuildingUse::Apartments, BuildingUse::Police, 1, 4, true, false);
	Convert(Zone::Residential, Zone::Residential, BuildingUse::Apartments, BuildingUse::FireStation, 1, 3, true, false);
	return P;
}

std::string ValidateDistrict(const DistrictPlan& P)
{
	const Rect World{0.0, 0.0, P.Spec.SizeXM, P.Spec.SizeYM};
	for (const Vec2& N : P.Nodes)
		if (N.X < -1e-6 || N.Y < -1e-6 || N.X > World.MaxX + 1e-6 || N.Y > World.MaxY + 1e-6) return "road node outside district";

	// Connectivity of the road graph (union-find).
	std::vector<int32_t> Parent(P.Nodes.size());
	std::iota(Parent.begin(), Parent.end(), 0);
	auto Find = [&](int32_t X) {
		while (Parent[size_t(X)] != X) X = Parent[size_t(X)] = Parent[size_t(Parent[size_t(X)])];
		return X;
	};
	for (const RoadSegment& S : P.Roads)
	{
		if (S.NodeA < 0 || S.NodeB < 0 || S.NodeA == S.NodeB) return "degenerate road segment";
		Parent[size_t(Find(S.NodeA))] = Find(S.NodeB);
	}
	std::set<int32_t> Roots;
	for (size_t I = 0; I < P.Nodes.size(); ++I) Roots.insert(Find(int32_t(I)));
	if (Roots.size() != 1) return "road network is not connected (" + std::to_string(Roots.size()) + " parts)";

	for (size_t I = 0; I < P.Blocks.size(); ++I)
	{
		if (!World.Contains(P.Blocks[I].Bounds)) return "block outside district";
		for (size_t J = I + 1; J < P.Blocks.size(); ++J)
			if (P.Blocks[I].Bounds.Overlaps(P.Blocks[J].Bounds)) return "blocks overlap";
	}
	for (size_t I = 0; I < P.Lots.size(); ++I)
	{
		const Lot& L = P.Lots[I];
		if (L.BlockIndex < 0 || size_t(L.BlockIndex) >= P.Blocks.size()) return "lot without block";
		if (L.Footprint.Area() < 40.0) return "lot too small";
		if (!P.Blocks[size_t(L.BlockIndex)].Bounds.Contains(L.Footprint)) return "lot outside its block (would overlap a road)";
		if (L.HeightM <= 0.0 || L.Floors < 1) return "lot without building height";
		for (size_t J = I + 1; J < P.Lots.size(); ++J)
			if (P.Lots[J].BlockIndex == L.BlockIndex && L.Footprint.Overlaps(P.Lots[J].Footprint)) return "lots overlap";
	}
	if (P.StationFootprint.Width() < 400.0 || P.StationFootprint.Height() < 285.0)
		return "station footprint too small for 30 tracks (" + std::to_string(int32_t(P.StationFootprint.Width())) + " x " +
			std::to_string(int32_t(P.StationFootprint.Height())) + " m)";
	struct Need
	{
		BuildingUse U;
		int32_t Min;
	};
	const Need Needs[] = {{BuildingUse::Station, 1}, {BuildingUse::Mall, 1}, {BuildingUse::Hotel, 3}, {BuildingUse::Hospital, 1}, {BuildingUse::Police, 1},
		{BuildingUse::FireStation, 1}, {BuildingUse::Cinema, 1}, {BuildingUse::Nightclub, 2}, {BuildingUse::Restaurant, 5}, {BuildingUse::Cafe, 5},
		{BuildingUse::ParkingGarage, 1}, {BuildingUse::OfficeTower, 10}, {BuildingUse::Apartments, 20}, {BuildingUse::MarinaClub, 1}};
	for (const Need& N : Needs)
		if (P.CountUse(N.U) < N.Min) return std::string("missing building type: ") + BuildingUseName(N.U);
	if (P.BeachArea.Area() <= 0.0) return "no beach";
	if (P.MarinaBasin.Area() <= 0.0) return "no marina basin";
	return std::string();
}
} // namespace genesis
