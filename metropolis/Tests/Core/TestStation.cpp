#include "TestFramework.h"
#include "Genesis/District.h"
#include "Genesis/StationLayout.h"

#include <map>

using namespace genesis;

namespace
{
const StationLayout& Layout()
{
	static const StationLayout L = []
	{
		const DistrictPlan P = GenerateDistrict(DistrictSpec{});
		return StationLayout::Build(MakeMunkbayCentraal(), P.StationFootprint);
	}();
	return L;
}
int32_t Count(TransitMode M)
{
	int32_t N = 0;
	for (const StationTrack& T : Layout().Tracks()) N += T.Mode == M;
	return N;
}
} // namespace

TEST_CASE(Station_LayoutIsCompleteAndValid)
{
	const StationLayout& L = Layout();
	const std::string E = L.Validate(MakeMunkbayCentraal());
	if (!E.empty()) std::printf("    %s\n", E.c_str());
	EXPECT_TRUE(E.empty());
	EXPECT_TRUE(Count(TransitMode::Rail) == 30 && Count(TransitMode::Tram) == 10 && Count(TransitMode::Bus) == 15 && Count(TransitMode::Metro) == 10);
	int32_t Esc = 0, Stairs = 0, Lifts = 0;
	for (const VerticalLink& V : L.Links())
	{
		Esc += V.Kind == VerticalKind::EscalatorUp || V.Kind == VerticalKind::EscalatorDown;
		Stairs += V.Kind == VerticalKind::Stair;
		Lifts += V.Kind == VerticalKind::Lift;
	}
	int32_t Columns = 0;
	for (const StationSolid& S : L.Solids()) Columns += S.Kind == StationSolidKind::Column;
	std::printf("    hal %.0f x %.0f m | %d roltrappen, %d trappen, %d liften | %d kolommen | %zu borden | %zu looppunten\n", L.Hall().Width(),
		L.Hall().Height(), Esc, Stairs, Lifts, Columns, L.Boards().size(), L.WalkNodes().size());
	EXPECT_TRUE(Esc == 40 && Stairs == 20 && Lifts == 20);
	EXPECT_TRUE(Columns > 20);
	// Levels as designed: rail deck above, metro below the street.
	EXPECT_TRUE(L.FindTrack(TransitMode::Rail, 1)->RailZ > 8.0);
	EXPECT_TRUE(L.FindTrack(TransitMode::Metro, 1)->RailZ < -5.0);
	EXPECT_TRUE(L.FindTrack(TransitMode::Tram, 1)->RailZ == 0.0);
	// Everything fits the station block (tracks may continue east and west beyond it).
	const double HalfY = L.GetFootprint().Height() * 0.5, HalfX = L.GetFootprint().Width() * 0.5;
	for (const StationPlatformArea& A : L.Areas())
		EXPECT_TRUE(A.Area.MinY >= -HalfY - 1e-9 && A.Area.MaxY <= HalfY + 1e-9 && A.Area.MinX >= -HalfX && A.Area.MaxX <= HalfX);
	for (const StationTrack& T : L.Tracks()) EXPECT_TRUE(std::fabs(T.Y) < HalfY - 2.0);
	// Platform heights: 76 cm rail, level boarding for metro and tram.
	EXPECT_NEAR(L.LevelZ(1) - L.FindTrack(TransitMode::Rail, 7)->RailZ, 0.76, 1e-9);
	const Vec2 P = L.ToPlan({0.0, 0.0});
	EXPECT_NEAR(P.X, L.GetFootprint().Center().X, 1e-9);
}

TEST_CASE(Station_EveryPlatformReachableQuicklyAndStepFree)
{
	const StationLayout& L = Layout();
	double WorstFast = 0.0, WorstFree = 0.0, WorstNearest = 0.0;
	std::string WorstLabel;
	int32_t Routes = 0;
	std::vector<double> Nearest(L.Tracks().size(), 1e18);
	for (size_t E = 0; E < L.Entrances().size(); ++E)
		for (size_t Ti = 0; Ti < L.Tracks().size(); ++Ti)
		{
			const StationTrack& T = L.Tracks()[Ti];
			const int32_t B = L.BoardingNode(T.Mode, T.Number);
			const StationRoute Fast = L.Route(L.EntranceNode(E), B, false);
			const StationRoute Free = L.Route(L.EntranceNode(E), B, true);
			EXPECT_TRUE(Fast.bFound && Free.bFound);
			EXPECT_TRUE(Free.TimeS >= Fast.TimeS - 1e-9);
			if (Fast.TimeS > WorstFast)
			{
				WorstFast = Fast.TimeS;
				WorstLabel = T.Label + " vanaf " + L.Entrances()[E].Name;
			}
			WorstFree = (std::max)(WorstFree, Free.TimeS);
			Nearest[Ti] = (std::min)(Nearest[Ti], Fast.TimeS);
			// Rail and metro need exactly one level change; tram and bus none.
			const int32_t Want = T.Mode == TransitMode::Rail || T.Mode == TransitMode::Metro ? 1 : 0;
			EXPECT_TRUE(Fast.Changes == Want);
			// Step-free routes never use escalators or stairs.
			for (size_t K = 1; K < Free.Nodes.size(); ++K)
			{
				const int32_t A = Free.Nodes[K - 1], C = Free.Nodes[K];
				bool bOk = false;
				for (const StationWalkEdge& W : L.WalkEdges())
					if (((W.A == A && W.B == C) || (W.A == C && W.B == A && !W.bOneWay)) && W.Kind != WalkKind::Escalator && W.Kind != WalkKind::Stair)
						bOk = true;
				EXPECT_TRUE(bOk);
			}
			++Routes;
		}
	for (double N : Nearest) WorstNearest = (std::max)(WorstNearest, N);
	std::printf("    %d routes: vanaf de dichtstbijzijnde ingang hooguit %.0f s; langste %.0f s (%s); zonder trappen hooguit %.0f s\n", Routes,
		WorstNearest, WorstFast, WorstLabel.c_str(), WorstFree);
	// The hall is 326 m deep with entrances at both ends, so the middle platforms are ~165 m from
	// the nearest door: every platform within 4 minutes of an entrance.
	EXPECT_TRUE(WorstNearest <= 240.0);
	EXPECT_TRUE(WorstFast <= 360.0);    // and within 6 minutes from the far end of the hall
	EXPECT_TRUE(WorstFree <= 420.0);
	// Escalators run one way: going up the "down" escalator is impossible.
	for (const StationWalkEdge& W : L.WalkEdges())
		if (W.Kind == WalkKind::Escalator) EXPECT_TRUE(W.bOneWay);
}

TEST_CASE(Station_VerticalCirculationClearsATrain)
{
	const StationLayout& L = Layout();
	double Worst = 0.0;
	for (int32_t T = 1; T <= 30; ++T) Worst = (std::max)(Worst, L.ClearanceTimeS(T, 800));
	std::printf("    800 reizigers van een volle trein: perron leeg in %.0f s (norm: 240 s)\n", Worst);
	EXPECT_TRUE(Worst <= 240.0);
	for (const VerticalLink& V : L.Links())
	{
		if (V.Kind != VerticalKind::Stair) continue;
		EXPECT_TRUE(V.RiserM >= 0.15 && V.RiserM <= 0.18);
		EXPECT_NEAR(V.RiserM * V.Steps, V.Top.Z - V.Bottom.Z, 1e-9);
	}
}

TEST_CASE(Station_SlabsHaveHolesWhereLinksPass)
{
	const StationLayout& L = Layout();
	for (const VerticalLink& V : L.Links())
		for (const StationSolid& S : L.Solids())
		{
			if (S.Kind != StationSolidKind::Slab && S.Kind != StationSolidKind::PlatformDeck) continue;
			if (S.Level != V.UpperLevel) continue;
			const Rect R{S.Box.Min.X, S.Box.Min.Y, S.Box.Max.X, S.Box.Max.Y};
			// The upper floor must be open above the link (nothing to bump your head on).
			const bool bCovers = R.MinX < V.Opening.MaxX - 1e-6 && V.Opening.MinX < R.MaxX - 1e-6 && R.MinY < V.Opening.MaxY - 1e-6 &&
				V.Opening.MinY < R.MaxY - 1e-6;
			EXPECT_TRUE(!bCovers);
		}
	// Columns never stand on a walking node.
	for (const StationSolid& S : L.Solids())
		if (S.Kind == StationSolidKind::Column)
			for (const Vec3& N : L.WalkNodes())
				if (N.Z > -1.0 && N.Z < 1.0) EXPECT_TRUE(!(N.X > S.Box.Min.X && N.X < S.Box.Max.X && N.Y > S.Box.Min.Y && N.Y < S.Box.Max.Y));
}

TEST_CASE(Station_BoardsShowTheTimetable)
{
	Timetable T;
	BuildMunkbayNetwork(T);
	EXPECT_TRUE(T.Build().empty());
	const StationLayout& L = Layout();
	const double At = 8.0 * 3600.0;
	size_t Checked = 0;
	for (const DepartureBoard& B : L.Boards())
	{
		const auto Rows = StationLayout::BoardRows(T, "MBC", B, At);
		EXPECT_TRUE(Rows.size() <= B.Rows);
		for (size_t I = 1; I < Rows.size(); ++I) EXPECT_TRUE(Rows[I - 1].substr(0, 5) <= Rows[I].substr(0, 5));
		if (B.Title == "Vertrek treinen" && Checked == 0)
		{
			std::printf("    %s om 08:00:\n", B.Title.c_str());
			for (size_t I = 0; I < Rows.size() && I < 4; ++I) std::printf("      %s\n", Rows[I].c_str());
			EXPECT_TRUE(Rows.size() >= 10);
			for (const std::string& R : Rows) EXPECT_TRUE(R.find("Spoor ") != std::string::npos);
			++Checked;
		}
		if (B.Title == "Metro") for (const std::string& R : Rows) EXPECT_TRUE(R.find("Metro ") != std::string::npos);
		if (B.Title == "Bus") for (const std::string& R : Rows) EXPECT_TRUE(R.find("Perron ") != std::string::npos);
		if (B.Title == "Spoor 1 / 2")
			for (const std::string& R : Rows) EXPECT_TRUE(R.find("Spoor 1") != std::string::npos || R.find("Spoor 2") != std::string::npos);
	}
	EXPECT_TRUE(Checked == 1);
	// Every platform the timetable uses exists in 3D with a boarding point.
	const int32_t Mbc = T.FindStation("MBC");
	int32_t Used = 0;
	for (const Trip& Tr : T.GetTrips())
		for (const StopEvent& Ev : Tr.Events)
			if (Ev.StationIndex == Mbc && Ev.PlatformNumber > 0)
			{
				const TransitMode M = T.GetLines()[size_t(Tr.LineIndex)].Mode;
				EXPECT_TRUE(L.BoardingNode(M, Ev.PlatformNumber) >= 0);
				++Used;
			}
	std::printf("    %d stops in Munkbay Centraal per dag, allemaal op een gebouwd perron\n", Used);
	EXPECT_TRUE(Used > 500);
}

TEST_CASE(Station_VehiclesStopAtTheirPlatformsAndBoardingWorks)
{
	Timetable T;
	BuildMunkbayNetwork(T);
	EXPECT_TRUE(T.Build().empty());
	const StationLayout& L = Layout();
	// Over a morning hour every few seconds: vehicles only stand inside their track, never two on one track
	// with doors open, and doors only open while standing still at the stop.
	int32_t Samples = 0, Standing = 0, Moving = 0;
	for (double Tm = 7.5 * 3600.0; Tm < 8.5 * 3600.0; Tm += 7.0)
	{
		const auto V = VehiclesAtStation(T, L, "MBC", Tm);
		std::map<std::pair<int, int>, int> Open;
		for (const PlatformVehicle& P : V)
		{
			const StationTrack* Tr = L.FindTrack(P.Mode, P.Number);
			EXPECT_TRUE(Tr != nullptr);
			if (!Tr) continue;
			const double Rear = P.FrontX - Tr->Heading * Tr->VehicleLengthM;
			EXPECT_TRUE((std::min)(P.FrontX, Rear) >= Tr->MinX - Tr->VehicleLengthM - 1e-6 && (std::max)(P.FrontX, Rear) <= Tr->MaxX + Tr->VehicleLengthM + 1e-6);
			if (P.bDoorsOpen)
			{
				EXPECT_NEAR(P.SpeedMs, 0.0, 1e-9);
				EXPECT_NEAR(P.FrontX, Tr->StopX, 1e-9);
				++Open[{int(P.Mode), P.Number}];
				++Standing;
			}
			if (P.SpeedMs > 0.0) ++Moving;
			EXPECT_TRUE(!P.Destination.empty() && !P.LineId.empty());
		}
		for (const auto& O : Open) EXPECT_TRUE(O.second == 1);
		++Samples;
	}
	std::printf("    %d momenten: %d keer deuren open aan een perron, %d keer een voertuig dat binnenrijdt of vertrekt\n", Samples, Standing, Moving);
	EXPECT_TRUE(Standing > Samples && Moving > Samples / 2);

	// Board a train standing with open doors at 07:59 and ride to its last stop and back.
	int32_t Boarded = 0;
	for (const PlatformVehicle& P : VehiclesAtStation(T, L, "MBC", 8.0 * 3600.0 - 60.0))
	{
		if (!P.bDoorsOpen || P.Mode != TransitMode::Rail) continue;
		const auto Ahead = StopsAhead(T, P.TripIndex, "MBC");
		if (Ahead.empty()) continue;
		const RoundTrip R = PlanRoundTrip(T, "MBC", P.TripIndex, Ahead.back());
		EXPECT_TRUE(R.bFound);
		if (!R.bFound) continue;
		EXPECT_TRUE(R.ArriveDestS > 8.0 * 3600.0 - 600.0 && R.BackAtStationS > R.ArriveDestS + 120.0);
		EXPECT_TRUE(L.BoardingNode(R.Mode, R.BackPlatform) >= 0);
		if (Boarded == 0)
			std::printf("    instappen 07:59 (%s), naar %s: aankomst %s, terug in Centraal %s op %s\n", P.LineId.c_str(), R.Destination.c_str(),
				[&] { char B[8]; std::snprintf(B, 8, "%02d:%02d", int(R.ArriveDestS / 3600) % 24, int(R.ArriveDestS / 60) % 60); return std::string(B); }().c_str(),
				[&] { char B[8]; std::snprintf(B, 8, "%02d:%02d", int(R.BackAtStationS / 3600) % 24, int(R.BackAtStationS / 60) % 60); return std::string(B); }().c_str(),
				L.FindTrack(R.Mode, R.BackPlatform)->Label.c_str());
		++Boarded;
	}
	EXPECT_TRUE(Boarded > 0);
}
