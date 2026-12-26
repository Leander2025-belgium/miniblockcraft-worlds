#include "Genesis/StationLayout.h"

#include <cstdio>
#include <map>
#include <queue>

namespace genesis
{
namespace
{
// Heights (m above the street level).
constexpr double kRailTopZ = 9.0;
constexpr double kRailPlatformZ = 9.76;  // EU standard platform height 760 mm
constexpr double kMetroTopZ = -8.0;
constexpr double kMetroPlatformZ = -7.0; // level boarding for metro stock
constexpr double kTramPlatformZ = 0.30;
constexpr double kBusKerbZ = 0.18;

// Rail deck: 15 islands of 11 m with a 4.75 m track zone on each side.
constexpr double kRailIsland = 11.0, kRailZone = 4.75;
constexpr double kRailPlatformHalf = 210.0; // 420 m platforms (400 m trains)
// Metro: 5 islands of 10 m, 4.2 m track zones, 130 m platforms.
constexpr double kMetroIsland = 10.0, kMetroZone = 4.2, kMetroHalf = 65.0;
// Tram: 5 islands of 6 m, 3.5 m track zones, platforms 70..125 m east of the centre.
constexpr double kTramIsland = 6.0, kTramZone = 3.5, kTramX0 = 70.0, kTramX1 = 125.0;
// Bus: 3 rows (A, B, C), island 5 m + lane 7 m, bays every 18 m west of the walkway.
constexpr double kBusIsland = 5.0, kBusLane = 7.0, kBusX1 = -70.0, kBusX0 = -165.0;
// Grand hall and the two walkways to tram and bus.
constexpr double kHallHalfX = 55.0, kWalkway = 15.0;

constexpr double kWalkSpeed = 1.3;      // m/s, with luggage
constexpr double kEscalatorSpeed = 0.5; // m/s along the incline
constexpr double kStairSpeed = 0.55;    // m/s along the incline
constexpr double kEscalatorPaxS = 1.95; // ~7000 per hour
constexpr double kStairPaxSPerM = 0.9;
constexpr double kNodeRadius = 7.2;

double Dist3(const Vec3& A, const Vec3& B)
{
	return Length(A - B);
}
double Dist2(const Vec2& A, const Vec2& B)
{
	return std::hypot(A.X - B.X, A.Y - B.Y);
}
bool Inside(const Rect& R, const Vec2& P, double Margin = 0.0)
{
	return P.X >= R.MinX - Margin && P.X <= R.MaxX + Margin && P.Y >= R.MinY - Margin && P.Y <= R.MaxY + Margin;
}
bool StrictInside(const Rect& R, const Vec2& P)
{
	return P.X > R.MinX && P.X < R.MaxX && P.Y > R.MinY && P.Y < R.MaxY;
}
Rect Inflate(const Rect& R, double D)
{
	return {R.MinX - D, R.MinY - D, R.MaxX + D, R.MaxY + D};
}

// R minus the holes, as a set of disjoint rectangles.
std::vector<Rect> Subtract(const Rect& R, const std::vector<Rect>& Holes)
{
	std::vector<Rect> Out = {R};
	for (const Rect& H : Holes)
	{
		std::vector<Rect> Next;
		for (const Rect& A : Out)
		{
			if (!A.Overlaps(H))
			{
				Next.push_back(A);
				continue;
			}
			if (H.MinY > A.MinY) Next.push_back({A.MinX, A.MinY, A.MaxX, H.MinY});
			if (H.MaxY < A.MaxY) Next.push_back({A.MinX, H.MaxY, A.MaxX, A.MaxY});
			const double Y0 = (std::max)(A.MinY, H.MinY), Y1 = (std::min)(A.MaxY, H.MaxY);
			if (H.MinX > A.MinX) Next.push_back({A.MinX, Y0, H.MinX, Y1});
			if (H.MaxX < A.MaxX) Next.push_back({H.MaxX, Y0, A.MaxX, Y1});
		}
		Out = std::move(Next);
	}
	return Out;
}

std::string Clock(double S)
{
	const int32_t M = int32_t(std::floor(S / 60.0));
	char Buf[8];
	std::snprintf(Buf, sizeof(Buf), "%02d:%02d", (M / 60) % 24, M % 60);
	return Buf;
}
} // namespace

double StationLayout::LevelZ(int32_t Level) const
{
	return Level > 0 ? kRailPlatformZ : (Level < 0 ? kMetroPlatformZ : 0.0);
}

const StationTrack* StationLayout::FindTrack(TransitMode M, int32_t Number) const
{
	for (const StationTrack& T : TrackList)
		if (T.Mode == M && T.Number == Number) return &T;
	return nullptr;
}

int32_t StationLayout::BoardingNode(TransitMode M, int32_t Number) const
{
	for (const BoardingRef& B : Boarding)
		if (B.Mode == M && B.Number == Number) return B.Node;
	return -1;
}

int32_t StationLayout::AddNode(const Vec3& P)
{
	Nodes.push_back(P);
	NodeLevel.push_back(P.Z > 5.0 ? 1 : (P.Z < -3.0 ? -1 : 0));
	Adj.emplace_back();
	return int32_t(Nodes.size()) - 1;
}

void StationLayout::AddEdge(int32_t A, int32_t B, WalkKind K, double TimeS, bool bOneWay)
{
	Edges.push_back({A, B, K, TimeS, bOneWay});
	const int32_t E = int32_t(Edges.size()) - 1;
	Adj[size_t(A)].push_back(E);
	if (!bOneWay) Adj[size_t(B)].push_back(E);
}

void StationLayout::Link(int32_t A, int32_t B)
{
	AddEdge(A, B, WalkKind::Walk, Dist3(Nodes[size_t(A)], Nodes[size_t(B)]) / kWalkSpeed);
}

bool StationLayout::SegmentBlocked(int32_t Level, const Vec2& A, const Vec2& B) const
{
	const double L = Dist2(A, B);
	const int32_t N = (std::max)(1, int32_t(std::ceil(L / 0.4)));
	for (int32_t I = 0; I <= N; ++I)
	{
		const double T = double(I) / N;
		const Vec2 P{A.X + (B.X - A.X) * T, A.Y + (B.Y - A.Y) * T};
		bool bWalkable = false;
		for (const StationPlatformArea& Ar : AreaList)
			if (Ar.Level == Level && Inside(Ar.Area, P, 1e-6))
			{
				bWalkable = true;
				break;
			}
		if (!bWalkable) return true;
		for (const Rect& R : BlockedRects[Level + 1])
			if (StrictInside(R, P)) return true;
	}
	return false;
}

int32_t StationLayout::NearestNode(const Vec3& P, int32_t Level, double MaxDist) const
{
	int32_t Best = -1;
	double Bd = MaxDist;
	for (size_t I = 0; I < Nodes.size(); ++I)
		if (NodeLevel[I] == Level && Dist3(Nodes[I], P) < Bd)
		{
			Bd = Dist3(Nodes[I], P);
			Best = int32_t(I);
		}
	return Best;
}

void StationLayout::ConnectAround(int32_t Node, int32_t Level, double Radius)
{
	const Vec3& P = Nodes[size_t(Node)];
	for (size_t I = 0; I < Nodes.size(); ++I)
	{
		if (int32_t(I) == Node || NodeLevel[I] != Level) continue;
		const Vec3& Q = Nodes[I];
		if (std::fabs(Q.X - P.X) > Radius || std::fabs(Q.Y - P.Y) > Radius || Dist2({P.X, P.Y}, {Q.X, Q.Y}) > Radius) continue;
		if (!SegmentBlocked(Level, {P.X, P.Y}, {Q.X, Q.Y})) Link(Node, int32_t(I));
	}
}

StationLayout StationLayout::Build(const Station& S, const Rect& InFootprint)
{
	StationLayout L;
	L.Footprint = InFootprint;
	L.Center = InFootprint.Center();
	const double HalfY = InFootprint.Height() * 0.5, HalfX = InFootprint.Width() * 0.5;
	int32_t NumRail = 0, NumMetro = 0, NumTram = 0, NumBus = 0;
	for (const Platform& P : S.Platforms)
	{
		if (P.Mode == TransitMode::Rail) NumRail = (std::max)(NumRail, P.Number);
		if (P.Mode == TransitMode::Metro) NumMetro = (std::max)(NumMetro, P.Number);
		if (P.Mode == TransitMode::Tram) NumTram = (std::max)(NumTram, P.Number);
		if (P.Mode == TransitMode::Bus) NumBus = (std::max)(NumBus, P.Number);
	}
	auto LabelOf = [&](TransitMode M, int32_t N) -> std::string
	{
		for (const Platform& P : S.Platforms)
			if (P.Mode == M && P.Number == N) return P.Label;
		return {};
	};

	// ---- Street level: grand hall and walkways.
	L.HallArea = {-kHallHalfX, -HalfY, kHallHalfX, HalfY};
	L.AreaList.push_back({TransitMode::Rail, 0, L.HallArea, 0.0, {}, "Grote hal"});
	const int32_t TramIslands = (NumTram + 1) / 2;
	const double TramHalf = TramIslands * (kTramIsland + 2.0 * kTramZone) * 0.5;
	const int32_t BusRows = (NumBus + 4) / 5;
	const double BusHalf = BusRows * (kBusIsland + kBusLane) * 0.5;
	L.AreaList.push_back({TransitMode::Tram, 0, {kHallHalfX, -TramHalf - 6.0, kHallHalfX + kWalkway, TramHalf + 6.0}, 0.0, {}, "Loopbrug tram"});
	L.AreaList.push_back({TransitMode::Bus, 0, {-kHallHalfX - kWalkway, -BusHalf - 6.0, -kHallHalfX, BusHalf + 6.0}, 0.0, {}, "Loopbrug bus"});

	// ---- Rail deck (+1).
	const int32_t RailIslands = (NumRail + 1) / 2;
	const double RailUnit = kRailIsland + 2.0 * kRailZone;
	const double RailY0 = -RailIslands * RailUnit * 0.5;
	std::vector<double> RailCentres;
	for (int32_t K = 0; K < RailIslands; ++K)
	{
		const double Y0 = RailY0 + K * RailUnit;
		const double Yc = Y0 + kRailZone + kRailIsland * 0.5;
		RailCentres.push_back(Yc);
		const int32_t Ta = 2 * K + 1, Tb = 2 * K + 2;
		char Name[64];
		std::snprintf(Name, sizeof(Name), "Perron %d (spoor %d-%d)", K + 1, Ta, Tb);
		L.AreaList.push_back({TransitMode::Rail, 1, {-kRailPlatformHalf, Yc - kRailIsland * 0.5, kRailPlatformHalf, Yc + kRailIsland * 0.5}, kRailPlatformZ,
			{Ta, Tb}, Name});
		for (int32_t Side = 0; Side < 2; ++Side)
		{
			StationTrack T;
			T.Mode = TransitMode::Rail;
			T.Number = Side == 0 ? Ta : Tb;
			T.Y = Side == 0 ? Y0 + kRailZone * 0.5 : Y0 + kRailZone + kRailIsland + kRailZone * 0.5;
			T.MinX = -HalfX;
			T.MaxX = HalfX;
			T.RailZ = kRailTopZ;
			T.StopX = kRailPlatformHalf - 5.0;
			T.Heading = 1.0;
			T.VehicleLengthM = 400.0;
			T.PlatformSide = Side == 0 ? 1.0 : -1.0;
			T.Label = LabelOf(TransitMode::Rail, T.Number);
			L.TrackList.push_back(T);
		}
	}

	// ---- Metro (-1).
	const int32_t MetroIslands = (NumMetro + 1) / 2;
	const double MetroUnit = kMetroIsland + 2.0 * kMetroZone;
	const double MetroY0 = -MetroIslands * MetroUnit * 0.5;
	std::vector<double> MetroCentres;
	for (int32_t K = 0; K < MetroIslands; ++K)
	{
		const double Y0 = MetroY0 + K * MetroUnit;
		const double Yc = Y0 + kMetroZone + kMetroIsland * 0.5;
		MetroCentres.push_back(Yc);
		char Name[64];
		std::snprintf(Name, sizeof(Name), "Metroperron %d (metro %d-%d)", K + 1, 2 * K + 1, 2 * K + 2);
		L.AreaList.push_back({TransitMode::Metro, -1, {-kMetroHalf, Yc - kMetroIsland * 0.5, kMetroHalf, Yc + kMetroIsland * 0.5}, kMetroPlatformZ,
			{2 * K + 1, 2 * K + 2}, Name});
		for (int32_t Side = 0; Side < 2; ++Side)
		{
			StationTrack T;
			T.Mode = TransitMode::Metro;
			T.Number = 2 * K + 1 + Side;
			T.Y = Side == 0 ? Y0 + kMetroZone * 0.5 : Y0 + kMetroZone + kMetroIsland + kMetroZone * 0.5;
			T.MinX = -HalfX;
			T.MaxX = HalfX;
			T.RailZ = kMetroTopZ;
			T.StopX = Side == 0 ? kMetroHalf - 3.0 : -kMetroHalf + 3.0; // right-hand running: opposite directions
			T.Heading = Side == 0 ? 1.0 : -1.0;
			T.VehicleLengthM = 120.0;
			T.PlatformSide = Side == 0 ? 1.0 : -1.0;
			T.Label = LabelOf(TransitMode::Metro, T.Number);
			L.TrackList.push_back(T);
		}
	}

	// ---- Tram (0): stub tracks from the east ending at buffer stops by the walkway.
	for (int32_t K = 0; K < TramIslands; ++K)
	{
		const double Y0 = -TramHalf + K * (kTramIsland + 2.0 * kTramZone);
		const double Yc = Y0 + kTramZone + kTramIsland * 0.5;
		char Name[64];
		std::snprintf(Name, sizeof(Name), "Tramperron %d (tram %d-%d)", K + 1, 2 * K + 1, 2 * K + 2);
		L.AreaList.push_back({TransitMode::Tram, 0, {kTramX0, Yc - kTramIsland * 0.5, kTramX1, Yc + kTramIsland * 0.5}, kTramPlatformZ, {2 * K + 1, 2 * K + 2}, Name});
		for (int32_t Side = 0; Side < 2; ++Side)
		{
			StationTrack T;
			T.Mode = TransitMode::Tram;
			T.Number = 2 * K + 1 + Side;
			T.Y = Side == 0 ? Y0 + kTramZone * 0.5 : Y0 + kTramZone + kTramIsland + kTramZone * 0.5;
			T.MinX = kTramX0 + 0.5;
			T.MaxX = HalfX;
			T.RailZ = 0.0;
			T.StopX = kTramX0 + 2.0;
			T.Heading = -1.0;
			T.VehicleLengthM = 45.0;
			T.PlatformSide = Side == 0 ? 1.0 : -1.0;
			T.Label = LabelOf(TransitMode::Tram, T.Number);
			L.TrackList.push_back(T);
		}
	}

	// ---- Bus (0): rows A, B, C; buses run east along the lane south of each island.
	for (int32_t Rw = 0; Rw < BusRows; ++Rw)
	{
		const double Y0 = -BusHalf + Rw * (kBusIsland + kBusLane);
		const Rect Island{kBusX0, Y0 + kBusLane, kBusX1, Y0 + kBusLane + kBusIsland};
		char Name[64];
		std::snprintf(Name, sizeof(Name), "Busperron %c", char('A' + Rw));
		std::vector<int32_t> Bays;
		for (int32_t I = 0; I < 5 && Rw * 5 + I < NumBus; ++I) Bays.push_back(Rw * 5 + I + 1);
		L.AreaList.push_back({TransitMode::Bus, 0, Island, kBusKerbZ, Bays, Name});
		for (int32_t N : Bays)
		{
			StationTrack T;
			T.Mode = TransitMode::Bus;
			T.Number = N;
			T.Y = Y0 + kBusLane * 0.5;
			T.MinX = -HalfX + 20.0; // the access loop west of the bays is street, not part of the station
			T.MaxX = kBusX1 - 1.0;
			T.RailZ = 0.0;
			T.StopX = kBusX1 - 2.0 - 18.0 * double((N - 1) % 5);
			T.Heading = 1.0;
			T.VehicleLengthM = 12.0;
			T.PlatformSide = 1.0;
			T.Label = LabelOf(TransitMode::Bus, N);
			L.TrackList.push_back(T);
		}
	}

	// ---- Vertical circulation.
	auto MakeEscalator = [&](VerticalKind K, double XBottom, double Dir, double Y, double ZLow, double ZHigh, int32_t Lower) -> VerticalLink
	{
		// Dir: +1 the escalator rises towards +X. 2.5 m landing plates at both ends, 30 degrees.
		VerticalLink V;
		V.Kind = K;
		V.WidthM = 1.7;
		V.LowerLevel = Lower;
		V.UpperLevel = Lower + 1;
		const double Run = (ZHigh - ZLow) / std::tan(DegToRad(30.0));
		const double X0 = XBottom + Dir * 2.5, X1 = X0 + Dir * Run;
		V.Bottom = {XBottom, Y, ZLow};
		V.Top = {X1 + Dir * 2.5, Y, ZHigh};
		const double MinX = (std::min)(X0, X1), MaxX = (std::max)(X0, X1);
		V.Opening = {MinX, Y - 0.85, MaxX, Y + 0.85};
		V.Footprint = V.Opening;
		V.CapacityPaxS = kEscalatorPaxS;
		return V;
	};
	auto MakeStair = [&](double XBottom, double Dir, double Y, double ZLow, double ZHigh, int32_t Lower) -> VerticalLink
	{
		VerticalLink V;
		V.Kind = VerticalKind::Stair;
		V.WidthM = 2.4;
		V.LowerLevel = Lower;
		V.UpperLevel = Lower + 1;
		const double Rise = ZHigh - ZLow;
		V.Steps = int32_t(std::ceil(Rise / 0.17));
		V.RiserM = Rise / V.Steps;
		V.TreadM = 0.29;
		const int32_t Flights = (V.Steps + 15) / 16;
		const double Run = (V.Steps - Flights) * V.TreadM + (Flights - 1) * 1.5;
		const double X0 = XBottom + Dir * 1.5, X1 = X0 + Dir * Run;
		V.Bottom = {XBottom, Y, ZLow};
		V.Top = {X1 + Dir * 1.5, Y, ZHigh};
		V.Opening = {(std::min)(X0, X1), Y - 1.2, (std::max)(X0, X1), Y + 1.2};
		V.Footprint = V.Opening;
		V.CapacityPaxS = kStairPaxSPerM * V.WidthM;
		return V;
	};
	auto MakeLift = [&](double X, double Y, double ZLow, double ZHigh, int32_t Lower) -> VerticalLink
	{
		VerticalLink V;
		V.Kind = VerticalKind::Lift;
		V.WidthM = 2.6;
		V.LowerLevel = Lower;
		V.UpperLevel = Lower + 1;
		V.Bottom = {X + 2.3, Y, ZLow}; // door on the east side at both stops
		V.Top = {X + 2.3, Y, ZHigh};
		V.Opening = {X - 1.3, Y - 1.3, X + 1.3, Y + 1.3};
		V.Footprint = V.Opening;
		V.CapacityPaxS = 21.0 / 45.0; // 21 persons per 45 s round trip
		return V;
	};
	L.TrackLinks.assign(size_t(NumRail + 1), {});
	for (int32_t K = 0; K < RailIslands; ++K)
	{
		const double Yc = RailCentres[size_t(K)];
		const size_t First = L.LinkList.size();
		L.LinkList.push_back(MakeEscalator(VerticalKind::EscalatorUp, 3.0, 1.0, Yc - 0.85, 0.0, kRailPlatformZ, 0));
		L.LinkList.push_back(MakeEscalator(VerticalKind::EscalatorDown, 3.0, 1.0, Yc + 0.85, 0.0, kRailPlatformZ, 0));
		L.LinkList.push_back(MakeStair(-3.0, -1.0, Yc, 0.0, kRailPlatformZ, 0));
		L.LinkList.push_back(MakeLift(29.0, Yc, 0.0, kRailPlatformZ, 0));
		for (size_t I = First; I < L.LinkList.size(); ++I)
		{
			L.TrackLinks[size_t(2 * K + 1)].push_back(int32_t(I));
			if (2 * K + 2 <= NumRail) L.TrackLinks[size_t(2 * K + 2)].push_back(int32_t(I));
		}
	}
	for (int32_t K = 0; K < MetroIslands; ++K)
	{
		const double Yc = MetroCentres[size_t(K)];
		// Escalators go down westwards from the hall, the stair eastwards; the lift sits in between.
		// Top landing at X = -36 in the hall, rising eastwards from the metro platform.
		const double EscBottomX = -36.0 - 5.0 - (0.0 - kMetroPlatformZ) / std::tan(DegToRad(30.0));
		L.LinkList.push_back(MakeEscalator(VerticalKind::EscalatorUp, EscBottomX, 1.0, Yc - 0.85, kMetroPlatformZ, 0.0, -1));
		L.LinkList.push_back(MakeEscalator(VerticalKind::EscalatorDown, EscBottomX, 1.0, Yc + 0.85, kMetroPlatformZ, 0.0, -1));
		// The stair rises westwards with its top landing at X = +36 in the hall.
		const VerticalLink Probe = MakeStair(0.0, 1.0, Yc, kMetroPlatformZ, 0.0, -1);
		const VerticalLink St = MakeStair(36.0 + (Probe.Top.X - Probe.Bottom.X), -1.0, Yc, kMetroPlatformZ, 0.0, -1);
		L.LinkList.push_back(St);
		L.LinkList.push_back(MakeLift(-30.0, Yc, kMetroPlatformZ, 0.0, -1));
	}

	// Blocked plan areas per level: lift shafts on both levels, the hole on the upper level and the
	// low space under the incline on the lower level.
	for (const VerticalLink& V : L.LinkList)
	{
		L.BlockedRects[V.UpperLevel + 1].push_back(V.Opening);
		L.BlockedRects[V.LowerLevel + 1].push_back(V.Footprint);
	}

	// ---- Columns under the rail deck: on the island lines every 30 m where they hinder nothing.
	auto OnTrackOrLane = [&](const Rect& C)
	{
		for (const StationTrack& T : L.TrackList)
		{
			if (T.Mode == TransitMode::Rail || T.Mode == TransitMode::Metro) continue;
			const double Half = T.Mode == TransitMode::Bus ? kBusLane * 0.5 : kTramZone * 0.5;
			if (C.MaxY > T.Y - Half && C.MinY < T.Y + Half && C.MaxX > T.MinX && C.MinX < T.MaxX) return true;
		}
		return false;
	};
	for (double Yc : RailCentres)
		for (double X = -195.0; X <= 195.0 + 1e-9; X += 30.0)
		{
			const Rect C{X - 0.6, Yc - 0.6, X + 0.6, Yc + 0.6};
			bool bOk = !OnTrackOrLane(Inflate(C, 0.5));
			for (const StationPlatformArea& A : L.AreaList)
				if (A.Level == 0 && A.Mode != TransitMode::Rail && Inflate(C, 0.3).Overlaps(A.Area)) bOk = false; // tram/bus platforms and walkways stay free
			for (const Rect& B : L.BlockedRects[1])
				if (Inflate(C, 1.5).Overlaps(B)) bOk = false;
			for (const VerticalLink& V : L.LinkList)
				if (V.LowerLevel == 0 && (Dist2({X, Yc}, {V.Bottom.X, V.Bottom.Y}) < 4.0)) bOk = false;
			if (!bOk) continue;
			L.SolidList.push_back({StationSolidKind::Column, {{C.MinX, C.MinY, 0.0}, {C.MaxX, C.MaxY, kRailTopZ - 1.1}}, 0});
			L.BlockedRects[1].push_back(C);
		}

	// ---- Walking graph.
	auto GridArea = [&](const StationPlatformArea& A, double StepX, const std::vector<double>& LanesY)
	{
		const double X0 = A.Area.MinX + 1.0, X1 = A.Area.MaxX - 1.0;
		const int32_t N = (std::max)(1, int32_t(std::floor((X1 - X0) / StepX)));
		for (int32_t I = 0; I <= N; ++I)
			for (double Y : LanesY)
			{
				const Vec2 P{X0 + (X1 - X0) * I / N, Y};
				bool bFree = true;
				for (const Rect& B : L.BlockedRects[A.Level + 1])
					if (Inside(B, P, 0.3)) bFree = false;
				if (bFree) L.AddNode({P.X, P.Y, A.Z});
			}
	};
	for (const StationPlatformArea& A : L.AreaList)
	{
		std::vector<double> Lanes;
		const double Yc = A.Area.Center().Y;
		if (A.Mode == TransitMode::Rail && A.Level == 1) Lanes = {Yc - 3.6, Yc, Yc + 3.6};
		else if (A.Mode == TransitMode::Metro) Lanes = {Yc - 3.3, Yc, Yc + 3.3};
		else if (A.Mode == TransitMode::Tram && A.Area.Width() > kWalkway + 1e-9) Lanes = {Yc - 1.5, Yc + 1.5};
		else if (A.Area.Height() > 20.0 || A.Area.Width() <= kWalkway + 1e-9)
			for (double Y = A.Area.MinY + 2.5; Y <= A.Area.MaxY - 2.5 + 1e-9; Y += 5.0) Lanes.push_back(Y);
		else Lanes = {Yc};
		GridArea(A, 5.0, Lanes);
	}
	// Landings, entrances and boarding points.
	struct Pending
	{
		int32_t Node, Level;
	};
	std::vector<Pending> Extra;
	std::vector<std::pair<int32_t, int32_t>> LinkNodes;
	for (const VerticalLink& V : L.LinkList)
	{
		const int32_t B = L.AddNode(V.Bottom), T = L.AddNode(V.Top);
		Extra.push_back({B, V.LowerLevel});
		Extra.push_back({T, V.UpperLevel});
		LinkNodes.push_back({B, T});
	}
	const double EntranceX[2] = {-25.0, 25.0};
	for (int32_t Side = 0; Side < 2; ++Side)
		for (double X : EntranceX)
		{
			StationEntrance E;
			E.Name = std::string(Side == 0 ? "Zuid" : "Noord") + (X < 0 ? "-west" : "-oost");
			E.Pos = {X, Side == 0 ? -HalfY + 0.5 : HalfY - 0.5, 0.0};
			L.EntranceList.push_back(E);
			const int32_t N = L.AddNode(E.Pos);
			L.EntranceNodes.push_back(N);
			Extra.push_back({N, 0});
		}
	for (const StationTrack& T : L.TrackList)
	{
		// The middle of the stopped vehicle, on the walking lane next to the platform edge.
		const double Mid = T.StopX - T.Heading * T.VehicleLengthM * 0.5;
		const StationPlatformArea* Best = nullptr;
		for (const StationPlatformArea& A : L.AreaList)
			if (A.Mode == T.Mode && std::find(A.Tracks.begin(), A.Tracks.end(), T.Number) != A.Tracks.end()) Best = &A;
		if (!Best) continue;
		const double Edge = T.PlatformSide > 0 ? Best->Area.MinY : Best->Area.MaxY;
		const double Lateral = T.Mode == TransitMode::Bus || T.Mode == TransitMode::Tram ? Best->Area.Height() * 0.5 : 1.9;
		const Vec3 P{Clamp(Mid, Best->Area.MinX + 1.0, Best->Area.MaxX - 1.0), Edge + T.PlatformSide * Lateral, Best->Z};
		const int32_t N = L.AddNode(P);
		L.Boarding.push_back({T.Mode, T.Number, N});
		Extra.push_back({N, Best->Level});
	}
	// Level walking edges: grid nodes to their neighbours (spatial hash), extras to everything near.
	const size_t GridCount = L.Nodes.size() - Extra.size();
	{
		std::map<std::pair<int64_t, int64_t>, std::vector<int32_t>> Cells;
		auto CellOf = [](const Vec3& P) { return std::make_pair(int64_t(std::floor(P.X / 10.0)), int64_t(std::floor(P.Y / 10.0))); };
		for (size_t I = 0; I < GridCount; ++I) Cells[CellOf(L.Nodes[I])].push_back(int32_t(I));
		for (size_t I = 0; I < GridCount; ++I)
		{
			const auto C = CellOf(L.Nodes[I]);
			for (int64_t Dx = -1; Dx <= 1; ++Dx)
				for (int64_t Dy = -1; Dy <= 1; ++Dy)
				{
					auto It = Cells.find({C.first + Dx, C.second + Dy});
					if (It == Cells.end()) continue;
					for (int32_t J : It->second)
					{
						if (J <= int32_t(I) || L.NodeLevel[size_t(J)] != L.NodeLevel[I]) continue;
						const Vec3 &A = L.Nodes[I], &B = L.Nodes[size_t(J)];
						if (Dist2({A.X, A.Y}, {B.X, B.Y}) > kNodeRadius) continue;
						if (!L.SegmentBlocked(L.NodeLevel[I], {A.X, A.Y}, {B.X, B.Y})) L.Link(int32_t(I), J);
					}
				}
		}
	}
	for (const Pending& P : Extra) L.ConnectAround(P.Node, P.Level, kNodeRadius);
	// Vertical edges.
	for (size_t I = 0; I < L.LinkList.size(); ++I)
	{
		const VerticalLink& V = L.LinkList[I];
		const int32_t B = LinkNodes[I].first, T = LinkNodes[I].second;
		const double Incline = Dist3(V.Bottom, V.Top);
		switch (V.Kind)
		{
		case VerticalKind::EscalatorUp: L.AddEdge(B, T, WalkKind::Escalator, Incline / kEscalatorSpeed, true); break;
		case VerticalKind::EscalatorDown: L.AddEdge(T, B, WalkKind::Escalator, Incline / kEscalatorSpeed, true); break;
		case VerticalKind::Stair: L.AddEdge(B, T, WalkKind::Stair, Incline / kStairSpeed); break;
		case VerticalKind::Lift: L.AddEdge(B, T, WalkKind::Lift, 20.0 + 8.0 + std::fabs(V.Top.Z - V.Bottom.Z) / 1.6); break;
		}
	}

	// ---- Departure boards.
	L.BoardList.push_back({"Vertrek treinen", {0.0, HalfY - 12.0, 6.0}, 270.0, TransitMode::Rail, {}, 20});
	L.BoardList.push_back({"Vertrek treinen", {0.0, -HalfY + 12.0, 6.0}, 90.0, TransitMode::Rail, {}, 20});
	L.BoardList.push_back({"Metro", {-36.0, MetroCentres.empty() ? 0.0 : MetroCentres.back() + 12.0, 4.0}, 0.0, TransitMode::Metro, {}, 10});
	L.BoardList.push_back({"Tram", {kHallHalfX + kWalkway * 0.5, TramHalf + 4.0, 3.5}, 270.0, TransitMode::Tram, {}, 10});
	L.BoardList.push_back({"Bus", {-kHallHalfX - kWalkway * 0.5, BusHalf + 4.0, 3.5}, 270.0, TransitMode::Bus, {}, 15});
	for (int32_t K = 0; K < RailIslands; ++K)
	{
		char T[48];
		std::snprintf(T, sizeof(T), "Spoor %d / %d", 2 * K + 1, 2 * K + 2);
		L.BoardList.push_back({T, {27.0, RailCentres[size_t(K)], kRailPlatformZ + 3.2}, 180.0, TransitMode::Rail, {2 * K + 1, 2 * K + 2}, 3});
	}
	for (int32_t K = 0; K < MetroIslands; ++K)
	{
		char T[48];
		std::snprintf(T, sizeof(T), "Metro %d / %d", 2 * K + 1, 2 * K + 2);
		L.BoardList.push_back({T, {-25.0, MetroCentres[size_t(K)], kMetroPlatformZ + 3.0}, 0.0, TransitMode::Metro, {2 * K + 1, 2 * K + 2}, 3});
	}

	// ---- Solids for the Unreal builder.
	std::vector<Rect> DeckHoles, HallHoles;
	for (const VerticalLink& V : L.LinkList)
		(V.UpperLevel == 1 ? DeckHoles : HallHoles).push_back(V.Opening);
	const double DeckHalfY = RailIslands * RailUnit * 0.5;
	for (const Rect& R : Subtract({-kRailPlatformHalf, -DeckHalfY, kRailPlatformHalf, DeckHalfY}, DeckHoles))
		L.SolidList.push_back({StationSolidKind::Slab, {{R.MinX, R.MinY, kRailTopZ - 1.1}, {R.MaxX, R.MaxY, kRailTopZ - 0.6}}, 1});
	for (const StationPlatformArea& A : L.AreaList)
	{
		const std::vector<Rect>& Holes = A.Level == 1 ? DeckHoles : HallHoles;
		const double Base = A.Level == 1 ? kRailTopZ : (A.Level == -1 ? kMetroTopZ : -0.6);
		for (const Rect& R : Subtract(A.Area, A.Level == -1 ? std::vector<Rect>{} : Holes))
			L.SolidList.push_back({A.Level == 0 && A.Z == 0.0 ? StationSolidKind::Slab : StationSolidKind::PlatformDeck,
				{{R.MinX, R.MinY, Base}, {R.MaxX, R.MaxY, A.Z}}, A.Level});
	}
	for (const StationTrack& T : L.TrackList)
	{
		const double Half = T.Mode == TransitMode::Bus ? kBusLane * 0.5 : 1.5;
		L.SolidList.push_back({StationSolidKind::TrackBed, {{T.MinX, T.Y - Half, T.RailZ - 0.6}, {T.MaxX, T.Y + Half, T.RailZ}},
			T.Mode == TransitMode::Rail ? 1 : (T.Mode == TransitMode::Metro ? -1 : 0)});
	}
	const double MetroHalfY = MetroIslands * MetroUnit * 0.5;
	L.SolidList.push_back({StationSolidKind::Slab, {{-HalfX, -MetroHalfY - 1.0, kMetroTopZ - 1.2}, {HalfX, MetroHalfY + 1.0, kMetroTopZ - 0.6}}, -1});
	L.SolidList.push_back({StationSolidKind::Wall, {{-HalfX, -MetroHalfY - 1.6, kMetroTopZ - 1.2}, {HalfX, -MetroHalfY - 1.0, -0.6}}, -1});
	L.SolidList.push_back({StationSolidKind::Wall, {{-HalfX, MetroHalfY + 1.0, kMetroTopZ - 1.2}, {HalfX, MetroHalfY + 1.6, -0.6}}, -1});
	L.SolidList.push_back({StationSolidKind::Roof, {{-kHallHalfX, -HalfY, 31.0}, {kHallHalfX, HalfY, 32.0}}, 0});
	L.SolidList.push_back({StationSolidKind::Canopy, {{-kRailPlatformHalf, -DeckHalfY, kRailPlatformZ + 10.0}, {kRailPlatformHalf, DeckHalfY, kRailPlatformZ + 10.5}}, 1});
	return L;
}

StationRoute StationLayout::Route(int32_t From, int32_t To, bool bStepFree) const
{
	StationRoute R;
	if (From < 0 || To < 0) return R;
	std::vector<double> Best(Nodes.size(), 1e18);
	std::vector<int32_t> Prev(Nodes.size(), -1), PrevEdge(Nodes.size(), -1);
	using Item = std::pair<double, int32_t>;
	std::priority_queue<Item, std::vector<Item>, std::greater<Item>> Q;
	Best[size_t(From)] = 0.0;
	Q.push({0.0, From});
	while (!Q.empty())
	{
		const auto [D, N] = Q.top();
		Q.pop();
		if (D > Best[size_t(N)]) continue;
		if (N == To) break;
		for (int32_t Ei : Adj[size_t(N)])
		{
			const StationWalkEdge& E = Edges[size_t(Ei)];
			if (bStepFree && (E.Kind == WalkKind::Escalator || E.Kind == WalkKind::Stair)) continue;
			const int32_t M = E.A == N ? E.B : E.A;
			if (E.bOneWay && E.A != N) continue;
			const double Nd = D + E.TimeS;
			if (Nd < Best[size_t(M)])
			{
				Best[size_t(M)] = Nd;
				Prev[size_t(M)] = N;
				PrevEdge[size_t(M)] = Ei;
				Q.push({Nd, M});
			}
		}
	}
	if (Best[size_t(To)] >= 1e17) return R;
	R.bFound = true;
	R.TimeS = Best[size_t(To)];
	for (int32_t N = To; N >= 0; N = Prev[size_t(N)])
	{
		R.Nodes.insert(R.Nodes.begin(), N);
		if (PrevEdge[size_t(N)] >= 0 && Edges[size_t(PrevEdge[size_t(N)])].Kind != WalkKind::Walk) ++R.Changes;
	}
	return R;
}

double StationLayout::ClearanceTimeS(int32_t RailTrack, int32_t Passengers) const
{
	if (RailTrack <= 0 || RailTrack >= int32_t(TrackLinks.size())) return 1e9;
	double Capacity = 0.0;
	for (int32_t I : TrackLinks[size_t(RailTrack)])
	{
		const VerticalLink& V = LinkList[size_t(I)];
		if (V.Kind != VerticalKind::EscalatorUp) Capacity += V.CapacityPaxS; // the up escalator brings people in
	}
	return Capacity > 0.0 ? Passengers / Capacity : 1e9;
}

std::vector<std::string> StationLayout::BoardRows(const Timetable& T, const std::string& StationId, const DepartureBoard& B, double TimeS)
{
	std::vector<std::string> Rows;
	for (const Departure& D : T.NextDepartures(StationId, TimeS, 400))
	{
		if (Rows.size() >= B.Rows) break;
		const TransitLine* Line = nullptr;
		for (const TransitLine& Ln : T.GetLines())
			if (Ln.Id == D.LineId) Line = &Ln;
		if (!Line || Line->Mode != B.Mode) continue;
		if (!B.Platforms.empty() && std::find(B.Platforms.begin(), B.Platforms.end(), D.PlatformNumber) == B.Platforms.end()) continue;
		Rows.push_back(Clock(D.DepartureS) + "  " + D.LineId + "  " + D.Destination + "  " + D.PlatformLabel);
	}
	return Rows;
}

std::string StationLayout::Validate(const Station& S) const
{
	char Buf[200];
	// Every platform of the timetable has a track, a stopping place and a boarding point.
	for (const Platform& P : S.Platforms)
	{
		const StationTrack* T = FindTrack(P.Mode, P.Number);
		if (!T || BoardingNode(P.Mode, P.Number) < 0) return "geen spoor of instappunt voor " + P.Label;
		if (T->Label != P.Label) return "label klopt niet: " + T->Label + " / " + P.Label;
		const StationPlatformArea* A = nullptr;
		for (const StationPlatformArea& Ar : AreaList)
			if (Ar.Mode == P.Mode && std::find(Ar.Tracks.begin(), Ar.Tracks.end(), P.Number) != Ar.Tracks.end()) A = &Ar;
		if (!A) return "geen perron bij " + P.Label;
		const double Rear = T->StopX - T->Heading * T->VehicleLengthM;
		if ((std::min)(Rear, T->StopX) < A->Area.MinX - 1e-6 || (std::max)(Rear, T->StopX) > A->Area.MaxX + 1e-6)
			return "voertuig past niet langs het perron: " + P.Label;
		if ((std::min)(Rear, T->StopX) < T->MinX || (std::max)(Rear, T->StopX) > T->MaxX) return "stopplaats buiten het spoor: " + P.Label;
		// The track runs along the platform edge, not through it.
		const double Edge = T->PlatformSide > 0 ? A->Area.MinY : A->Area.MaxY;
		const double Gap = (Edge - T->Y) * T->PlatformSide;
		if (Gap < 1.4 || Gap > 3.6) return "afstand spoor-perronrand onjuist bij " + P.Label;
	}
	// Track spacing and nothing walkable on a track.
	for (size_t I = 0; I < TrackList.size(); ++I)
		for (size_t J = I + 1; J < TrackList.size(); ++J)
		{
			const StationTrack &A = TrackList[I], &B = TrackList[J];
			if (A.Mode != B.Mode || A.Y == B.Y) continue;
			const double Need = A.Mode == TransitMode::Rail ? 4.5 : (A.Mode == TransitMode::Metro ? 4.0 : 3.4);
			if (std::fabs(A.Y - B.Y) < Need && A.MinX < B.MaxX && B.MinX < A.MaxX)
				return "sporen te dicht bij elkaar: " + A.Label + " en " + B.Label;
		}
	for (const StationTrack& T : TrackList)
		for (const StationPlatformArea& A : AreaList)
		{
			const int32_t Lv = T.Mode == TransitMode::Rail ? 1 : (T.Mode == TransitMode::Metro ? -1 : 0);
			if (A.Level != Lv) continue;
			if (T.Y > A.Area.MinY - 1.2 && T.Y < A.Area.MaxY + 1.2 && T.MinX < A.Area.MaxX && A.Area.MinX < T.MaxX)
				return "spoor " + T.Label + " loopt door " + A.Name;
		}
	// Vertical circulation geometry.
	for (size_t I = 0; I < LinkList.size(); ++I)
	{
		const VerticalLink& V = LinkList[I];
		if (V.Kind == VerticalKind::Stair)
		{
			const double Step = 2.0 * V.RiserM + V.TreadM;
			if (V.RiserM < 0.15 || V.RiserM > 0.18 || V.TreadM < 0.28 || Step < 0.60 || Step > 0.66) return "trap voldoet niet aan de trapformule";
		}
		if (V.Kind == VerticalKind::EscalatorUp || V.Kind == VerticalKind::EscalatorDown)
		{
			const double Run = V.Opening.Width();
			const double Slope = RadToDeg(std::atan2(V.Top.Z - V.Bottom.Z, Run));
			if (Slope > 30.5) return "roltrap steiler dan 30 graden";
		}
		// Landings on walkable floor at the right level, not in a hole.
		for (int32_t End = 0; End < 2; ++End)
		{
			const Vec3& P = End == 0 ? V.Bottom : V.Top;
			const int32_t Lv = End == 0 ? V.LowerLevel : V.UpperLevel;
			bool bOk = false;
			for (const StationPlatformArea& A : AreaList)
				if (A.Level == Lv && Inside(A.Area, {P.X, P.Y}) && std::fabs(A.Z - P.Z) < 0.35) bOk = true;
			for (const Rect& B : BlockedRects[Lv + 1])
				if (StrictInside(B, {P.X, P.Y})) bOk = false;
			if (!bOk)
			{
				std::snprintf(Buf, sizeof(Buf), "landing %zu (%s) ligt niet op een vrije vloer op niveau %d", I, End == 0 ? "onder" : "boven", Lv);
				return Buf;
			}
		}
		// The hole lies inside one platform/hall with clear passage on both sides.
		for (int32_t Lv : {V.UpperLevel, V.LowerLevel})
		{
			const Rect& R = Lv == V.UpperLevel ? V.Opening : V.Footprint;
			const StationPlatformArea* Host = nullptr;
			for (const StationPlatformArea& A : AreaList)
				if (A.Level == Lv && A.Area.Contains(R)) Host = &A;
			if (!Host)
			{
				std::snprintf(Buf, sizeof(Buf), "opening van verbinding %zu valt buiten de vloer op niveau %d", I, Lv);
				return Buf;
			}
			if (Host->Mode != TransitMode::Rail || Host->Level != 0) // platforms (the hall is wide)
			{
				const double Clear = (std::min)(R.MinY - Host->Area.MinY, Host->Area.MaxY - R.MaxY);
				if (Clear < 2.0 + 0.8)
				{
					std::snprintf(Buf, sizeof(Buf), "%s: vrije doorgang naast verbinding %zu is %.1f m (minimaal 2,0 m + 0,8 m veiligheidsstrook)", Host->Name.c_str(), I, Clear);
					return Buf;
				}
			}
		}
		// No two links collide on any level.
		for (size_t J = I + 1; J < LinkList.size(); ++J)
		{
			const VerticalLink& W = LinkList[J];
			for (int32_t Lv = -1; Lv <= 1; ++Lv)
			{
				auto Occ = [&](const VerticalLink& X, Rect& Out)
				{
					if (X.UpperLevel == Lv) { Out = X.Opening; return true; }
					if (X.LowerLevel == Lv) { Out = X.Footprint; return true; }
					return false;
				};
				Rect A, B;
				if (Occ(V, A) && Occ(W, B) && A.Overlaps(B))
				{
					std::snprintf(Buf, sizeof(Buf), "verbindingen %zu en %zu botsen op niveau %d", I, J, Lv);
					return Buf;
				}
			}
		}
	}
	// Columns stand clear of tracks and lanes.
	for (const StationSolid& C : SolidList)
	{
		if (C.Kind != StationSolidKind::Column) continue;
		const Rect R{C.Box.Min.X, C.Box.Min.Y, C.Box.Max.X, C.Box.Max.Y};
		for (const StationTrack& T : TrackList)
		{
			if (T.Mode == TransitMode::Rail || T.Mode == TransitMode::Metro) continue;
			const double Half = T.Mode == TransitMode::Bus ? kBusLane * 0.5 : kTramZone * 0.5;
			if (R.MaxY > T.Y - Half && R.MinY < T.Y + Half && R.MaxX > T.MinX && R.MinX < T.MaxX) return "kolom op " + T.Label;
		}
	}
	// Reachability from every entrance, normally and step-free.
	for (size_t E = 0; E < EntranceNodes.size(); ++E)
		for (const BoardingRef& B : Boarding)
		{
			const StationRoute Fast = Route(EntranceNodes[E], B.Node, false);
			const StationRoute Free = Route(EntranceNodes[E], B.Node, true);
			if (!Fast.bFound || !Free.bFound)
			{
				std::snprintf(Buf, sizeof(Buf), "%s niet bereikbaar vanaf ingang %s%s", FindTrack(B.Mode, B.Number)->Label.c_str(),
					EntranceList[E].Name.c_str(), Fast.bFound ? " zonder trappen" : "");
				return Buf;
			}
		}
	return {};
}
namespace
{
double ModeDecel(TransitMode M)
{
	switch (M)
	{
	case TransitMode::Rail: return 0.7;
	case TransitMode::Metro: return 1.0;
	case TransitMode::Tram: return 1.1;
	case TransitMode::Bus: return 1.3;
	}
	return 1.0;
}
} // namespace

std::vector<PlatformVehicle> VehiclesAtStation(const Timetable& T, const StationLayout& L, const std::string& StationId, double TimeS)
{
	std::vector<PlatformVehicle> Out;
	const int32_t Si = T.FindStation(StationId);
	if (Si < 0) return Out;
	const double Day = 86400.0;
	const double Now = std::fmod(std::fmod(TimeS, Day) + Day, Day);
	const std::vector<Trip>& Trips = T.GetTrips();
	for (size_t Ti = 0; Ti < Trips.size(); ++Ti)
	{
		const Trip& Tr = Trips[Ti];
		for (size_t E = 0; E < Tr.Events.size(); ++E)
		{
			const StopEvent& Ev = Tr.Events[E];
			if (Ev.StationIndex != Si || Ev.PlatformNumber <= 0) continue;
			const TransitLine& Line = T.GetLines()[size_t(Tr.LineIndex)];
			const StationTrack* Track = L.FindTrack(Line.Mode, Ev.PlatformNumber);
			if (!Track) continue;
			const double A = ModeDecel(Line.Mode);
			// Distance available before the stop and beyond it along the track.
			const double Before = Track->Heading > 0 ? Track->StopX - Track->MinX : Track->MaxX - Track->StopX;
			const double After = Track->Heading > 0 ? Track->MaxX - Track->StopX : Track->StopX - Track->MinX;
			const double Window = std::sqrt(2.0 * (std::max)(Before, After + Track->VehicleLengthM) / A) + 1.0;
			for (double Shift : {0.0, Day, -Day}) // events after midnight belong to the previous service day
			{
				const double Arr = Ev.ArrivalS + Shift, Dep = Ev.DepartureS + Shift;
				if (Now < Arr - Window || Now > Dep + Window) continue;
				double Along = 0.0, V = 0.0; // metres past the stop point (negative: approaching)
				const bool bFirst = E == 0, bLast = E + 1 == Tr.Events.size();
				if (Now < Arr)
				{
					if (bFirst) continue; // starts here: the vehicle is placed at arrival time
					const double R = Arr - Now;
					Along = -0.5 * A * R * R;
					V = A * R;
					if (-Along > Before) continue;
				}
				else if (Now > Dep)
				{
					if (bLast) continue; // terminates here: leaves for the depot out of sight
					const double R = Now - Dep;
					Along = 0.5 * A * R * R;
					V = A * R;
					if (Along - Track->VehicleLengthM > After) continue;
				}
				PlatformVehicle P;
				P.Mode = Line.Mode;
				P.Number = Ev.PlatformNumber;
				P.TripIndex = int32_t(Ti);
				P.FrontX = Track->StopX + Track->Heading * Along;
				P.SpeedMs = V;
				P.bDoorsOpen = Now >= Arr + 3.0 && Now <= Dep - 5.0;
				P.DepartureS = Dep;
				P.LineId = Line.Id;
				P.Destination = T.GetStations()[size_t(Tr.Events.back().StationIndex)].Name;
				Out.push_back(P);
				break;
			}
		}
	}
	return Out;
}

std::vector<int32_t> StopsAhead(const Timetable& T, int32_t TripIndex, const std::string& StationId)
{
	std::vector<int32_t> Out;
	const int32_t Si = T.FindStation(StationId);
	if (TripIndex < 0 || TripIndex >= int32_t(T.GetTrips().size())) return Out;
	const Trip& Tr = T.GetTrips()[size_t(TripIndex)];
	bool bPassed = false;
	for (size_t E = 0; E < Tr.Events.size(); ++E)
	{
		if (bPassed) Out.push_back(int32_t(E));
		if (Tr.Events[E].StationIndex == Si) bPassed = true;
	}
	return Out;
}

RoundTrip PlanRoundTrip(const Timetable& T, const std::string& StationId, int32_t TripIndex, int32_t DestEvent)
{
	RoundTrip R;
	const int32_t Si = T.FindStation(StationId);
	if (Si < 0 || TripIndex < 0 || TripIndex >= int32_t(T.GetTrips().size())) return R;
	const Trip& Out = T.GetTrips()[size_t(TripIndex)];
	if (DestEvent <= 0 || DestEvent >= int32_t(Out.Events.size())) return R;
	const StopEvent& Dest = Out.Events[size_t(DestEvent)];
	R.Destination = T.GetStations()[size_t(Dest.StationIndex)].Name;
	R.ArriveDestS = Dest.ArrivalS;
	R.Mode = T.GetLines()[size_t(Out.LineIndex)].Mode;
	// Earliest trip of the same line that leaves the destination after we arrived (with 2 min to
	// change platforms) and calls here later; the next service day counts too.
	double Best = 1e18;
	for (const Trip& Back : T.GetTrips())
	{
		if (Back.LineIndex != Out.LineIndex) continue;
		for (size_t A = 0; A < Back.Events.size(); ++A)
		{
			if (Back.Events[A].StationIndex != Dest.StationIndex) continue;
			for (size_t B = A + 1; B < Back.Events.size(); ++B)
			{
				if (Back.Events[B].StationIndex != Si) continue;
				for (double Shift : {0.0, 86400.0})
				{
					const double Leave = Back.Events[A].DepartureS + Shift;
					if (Leave < R.ArriveDestS + 120.0) continue;
					const double Arrive = Back.Events[B].ArrivalS + Shift;
					if (Arrive < Best)
					{
						Best = Arrive;
						R.BackPlatform = Back.Events[B].PlatformNumber;
						R.BackLineId = T.GetLines()[size_t(Back.LineIndex)].Id;
					}
				}
			}
		}
	}
	if (Best < 1e17)
	{
		R.bFound = true;
		R.BackAtStationS = Best;
	}
	return R;
}
} // namespace genesis
