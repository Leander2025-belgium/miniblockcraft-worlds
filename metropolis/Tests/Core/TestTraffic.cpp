#include "TestFramework.h"
#include "Genesis/Traffic.h"

#include <set>

using namespace genesis;

namespace
{
const DistrictPlan& Plan()
{
	static const DistrictPlan P = GenerateDistrict(DistrictSpec{});
	return P;
}
const RoadNetwork& Net()
{
	static const RoadNetwork N = RoadNetwork::FromDistrict(Plan());
	return N;
}
} // namespace

TEST_CASE(Roads_NetworkIsConnectedAndNamed)
{
	const RoadNetwork& N = Net();
	const std::string E = N.Validate();
	if (!E.empty()) std::printf("    %s\n", E.c_str());
	EXPECT_TRUE(E.empty());
	EXPECT_TRUE(N.Edges().size() == Plan().Roads.size() * 2);
	std::set<std::string> Names(N.StreetNames().begin(), N.StreetNames().end());
	EXPECT_TRUE(Names.size() == N.StreetNames().size()); // every street has its own name
	EXPECT_TRUE(Names.count("Ocean Boulevard") == 1);
	// Right-hand traffic: lane 0 of an eastbound edge lies south of the centre line.
	for (size_t I = 0; I < N.Edges().size(); ++I)
		if (N.Edges()[I].Dir.X > 0.99)
		{
			const Vec2 P = N.LanePoint(int32_t(I), 0, 1.0);
			EXPECT_TRUE(P.Y < N.Edges()[I].A.Y);
			break;
		}
}

TEST_CASE(Gps_RoutesWithTurnByTurnInstructions)
{
	const RoadNetwork& N = Net();
	Rng R(7);
	int32_t Found = 0, Turns = 0;
	bool bGeometryOk = true, bArrives = true, bMonotonic = true;
	for (int32_t K = 0; K < 60; ++K)
	{
		const Vec2 A{R.Range(-1100.0, 1100.0), R.Range(-800.0, 900.0)};
		const Vec2 B{R.Range(-1100.0, 1100.0), R.Range(-800.0, 900.0)};
		const GpsRoute G = N.PlanRoute(A, B);
		if (!G.bFound) continue;
		++Found;
		bArrives = bArrives && !G.Steps.empty() && G.Steps.back().Text.find("Bestemming") == 0;
		// Never shorter than the straight-line distance between the snapped endpoints.
		bGeometryOk = bGeometryOk && G.DistanceM + 1e-6 >= std::hypot(G.Polyline.front().X - G.Polyline.back().X, G.Polyline.front().Y - G.Polyline.back().Y);
		for (size_t S = 1; S < G.Steps.size(); ++S) bMonotonic = bMonotonic && G.Steps[S].AtDistanceM >= G.Steps[S - 1].AtDistanceM;
		// A "linksaf" instruction really turns left (counter-clockwise).
		for (size_t E = 0; E + 1 < G.Edges.size(); ++E)
		{
			const Turn T = N.Classify(G.Edges[E], G.Edges[E + 1]);
			const Vec2 D0 = N.Edges()[size_t(G.Edges[E])].Dir, D1 = N.Edges()[size_t(G.Edges[E + 1])].Dir;
			const double Cr = D0.X * D1.Y - D0.Y * D1.X;
			if (T == Turn::Left) bGeometryOk = bGeometryOk && Cr > 0.5;
			if (T == Turn::Right) bGeometryOk = bGeometryOk && Cr < -0.5;
			Turns += T != Turn::Straight ? 1 : 0;
		}
	}
	EXPECT_TRUE(Found == 60);
	EXPECT_TRUE(bArrives && bGeometryOk && bMonotonic);
	EXPECT_TRUE(Turns > 60);
	const GpsRoute G = N.PlanRoute({-900.0, 600.0}, {900.0, -500.0});
	if (G.bFound && G.Steps.size() > 1) std::printf("    e.g. \"%s\" ... %.0f m, ETA %.0f s\n", G.Steps[0].Text.c_str(), G.DistanceM, G.EtaS);
}

TEST_CASE(CitySim_TrafficFlowsSafelyAndPersistently)
{
	const RoadNetwork& N = Net();
	const SidewalkGraph W = SidewalkGraph::FromDistrict(Plan(), N);
	int32_t Crossings = 0, JunctionCrossings = 0;
	for (const WalkEdge& E : W.Edges)
	{
		Crossings += E.bCrossing ? 1 : 0;
		JunctionCrossings += (E.bCrossing && E.RoadNode >= 0) ? 1 : 0;
	}
	std::printf("    %d crossings, %d at junctions\n", Crossings, JunctionCrossings);
	EXPECT_TRUE(Crossings > 300 && JunctionCrossings == Crossings);
	CitySimSettings S;
	S.Vehicles = 450;
	S.Pedestrians = 700;
	CitySim Sim(N, W, S);
	const size_t Cars0 = Sim.GetVehicles().size(), Peds0 = Sim.GetPedestrians().size();
	for (int32_t T = 0; T < 1200; ++T) Sim.Tick(1.0); // 20 simulated minutes
	const CitySimStats& St = Sim.GetStats();
	std::printf("    %zu cars, %zu peds | min gap %.2f m, red-light %d, conflicts %d, mean %.1f km/h, max queue %d, max wait %.0f s,"
		" reroutes %d | trips: %llu cars, %llu peds | ped-car %.1f m\n",
		Cars0, Peds0, St.MinGapM, St.RedLightEntries, St.ConflictingEntries, St.MeanSpeedMs * 3.6, St.MaxQueue, St.MaxWaitS, St.Reroutes,
		(unsigned long long)St.VehicleTrips, (unsigned long long)St.PedestrianTrips, St.MinPedVehicleM);
	EXPECT_TRUE(Cars0 == 450 && Sim.GetVehicles().size() == Cars0); // nobody vanishes
	EXPECT_TRUE(Peds0 == 700 && Sim.GetPedestrians().size() == Peds0);
	EXPECT_TRUE(St.MinGapM > 0.0);           // no rear-end overlaps
	EXPECT_TRUE(St.RedLightEntries == 0);    // never past a red stop line
	EXPECT_TRUE(St.ConflictingEntries == 0);
	EXPECT_TRUE(St.MinPedVehicleM > 1.5);    // no car near a pedestrian on a crossing
	EXPECT_TRUE(St.MeanSpeedMs > 3.0);
	EXPECT_TRUE(St.MaxQueue >= 3);           // queues form at junctions
	EXPECT_TRUE(St.VehicleTrips > 200 && St.PedestrianTrips > 300);
	// No gridlock: every car finished at least one trip; the longest standstill is a few signal
	// cycles in a queue (busy junctions), not a deadlock.
	int32_t NoTrip = 0;
	for (const SimVehicle& V : Sim.GetVehicles()) NoTrip += V.Trips == 0 ? 1 : 0;
	EXPECT_TRUE(NoTrip == 0);
	EXPECT_TRUE(St.MaxWaitS < 420.0);
}

TEST_CASE(CitySim_VehiclesBrakeForThePlayer)
{
	const RoadNetwork& N = Net();
	const SidewalkGraph W = SidewalkGraph::FromDistrict(Plan(), N);
	CitySimSettings S;
	S.Vehicles = 60;
	S.Pedestrians = 0;
	CitySim Sim(N, W, S);
	for (int32_t T = 0; T < 30; ++T) Sim.Tick(1.0);
	// Park the player 25 m in front of a moving car.
	size_t Pick = 0;
	for (size_t I = 0; I < Sim.GetVehicles().size(); ++I)
		if (!Sim.GetVehicles()[I].bInJunction && Sim.GetVehicles()[I].V > 8.0)
		{
			const SimVehicle& V = Sim.GetVehicles()[I];
			if (N.Edges()[size_t(V.Edge)].LengthM - V.S > 60.0) { Pick = I; break; }
		}
	const SimVehicle Before = Sim.GetVehicles()[Pick];
	const Pose2 P = Sim.VehiclePose(Pick);
	const Vec2 H{std::cos(DegToRad(P.HeadingDeg)), std::sin(DegToRad(P.HeadingDeg))};
	const Vec2 Player{P.P.X + H.X * 25.0, P.P.Y + H.Y * 25.0};
	Sim.SetPlayerObstacle(true, Player, {});
	double Closest = 1e9;
	for (int32_t T = 0; T < 100; ++T)
	{
		Sim.Tick(0.1);
		const Pose2 Q = Sim.VehiclePose(Pick);
		Closest = (std::min)(Closest, std::hypot(Q.P.X - Player.X, Q.P.Y - Player.Y));
	}
	EXPECT_TRUE(Before.V > 8.0);
	EXPECT_TRUE(Sim.GetVehicles()[Pick].V < 0.5);
	EXPECT_TRUE(Closest > 4.0);
}
