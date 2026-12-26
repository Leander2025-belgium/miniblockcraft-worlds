#include "TestFramework.h"
#include "Genesis/CityRuntime.h"

using namespace genesis;

namespace
{
CityRuntime& City()
{
	static CityRuntime C;
	return C;
}
double Dist(const Vec2& A, const Vec2& B)
{
	return std::hypot(A.X - B.X, A.Y - B.Y);
}
} // namespace

TEST_CASE(CityRuntime_AllPartsAreConsistent)
{
	const std::string E = City().Validate();
	if (!E.empty()) std::printf("    %s\n", E.c_str());
	EXPECT_TRUE(E.empty());
	// The station sits on the station lot of the plan, the map covers the whole district.
	const Vec2 O = City().StationOrigin();
	EXPECT_TRUE(City().Plan().StationFootprint.Contains(Rect{O.X, O.Y, O.X, O.Y}));
	EXPECT_TRUE(City().Map().Bounds().Contains(City().Plan().StationFootprint));
	EXPECT_TRUE(City().Missions().All().size() == 3); // the story missions are on offer from the start
	EXPECT_TRUE(City().GetPhone().Unread() == 1);
}

TEST_CASE(CityRuntime_LotsAreBuiltEnterableOrClosed)
{
	const DistrictPlan& P = City().Plan();
	int32_t Open = 0, Closed = 0, Checked = 0;
	for (size_t I = 0; I < P.Lots.size() && Checked < 60; I += 7, ++Checked)
	{
		const EnterableBuilding B = City().BuildLot(int32_t(I));
		EXPECT_TRUE(ValidateMesh(B.Mesh).empty());
		if (B.Error.empty())
		{
			++Open;
			EXPECT_TRUE(!B.Mesh.Doors.empty() && !B.Plan.Floors.empty());
			EXPECT_TRUE(ValidateInterior(B.Plan).empty());
		}
		else
		{
			++Closed;
			EXPECT_TRUE(B.Mesh.Doors.empty()); // never a doorway into an empty box
		}
		if (P.Lots[I].Use == BuildingUse::Station) EXPECT_TRUE(!B.Error.empty()); // built by StationLayout
	}
	std::printf("    %d van %d steekproefgebouwen toegankelijk, %d gesloten\n", Open, Checked, Closed);
	EXPECT_TRUE(Open > 0 && Closed > 0);
}

TEST_CASE(CityRuntime_TaxiJobEndToEnd)
{
	CityRuntime& C = City();
	Wallet W(100000);
	const Poi* Home = C.Directory().OfKind(PoiKind::Home).front();
	Vec2 Pos = Home->Kerb;
	C.RefreshJobOffers(Pos);
	const auto Offers = C.OpenOffers();
	const Mission* Taxi = nullptr;
	for (const Mission* M : Offers)
		if (M->Kind == MissionKind::Taxi) Taxi = M;
	EXPECT_TRUE(Taxi != nullptr && Offers.size() >= 6);
	if (!Taxi) return;
	PlayerFrame F;
	F.bInVehicle = true;
	PlayerSnapshot S;
	S.Position = Pos;
	S.bInVehicle = true;
	const uint32_t Id = Taxi->Id;
	EXPECT_TRUE(C.Missions().Accept(Id, S));
	// Refreshing the offers must not touch the accepted job.
	C.RefreshJobOffers(Pos);
	EXPECT_TRUE(C.Missions().Active() && C.Missions().Active()->Id == Id);

	// Follow the GPS the runtime keeps on the active objective, at 11 m/s, then stop.
	const double Dt = 0.25;
	double T = 8.0 * 3600.0;
	const Cents Before = W.GetBalance();
	bool bDone = false;
	int32_t Notes = 0;
	size_t RouteSize = 0, Idx = 0;
	Vec2 RouteEnd;
	for (int32_t Step = 0; Step < 40000 && !bDone; ++Step)
	{
		const GpsRoute& R = C.Map().Route();
		Vec2 Vel{0.0, 0.0};
		if (R.bFound && !R.Polyline.empty())
		{
			// Like a player: drive to the next GPS point, then the one after (restart on a new route).
			if (R.Polyline.size() != RouteSize || Dist(R.Polyline.back(), RouteEnd) > 1e-6)
			{
				RouteSize = R.Polyline.size();
				RouteEnd = R.Polyline.back();
				Idx = 0;
			}
			while (Idx + 1 < R.Polyline.size() && Dist(R.Polyline[Idx], Pos) < 0.5) ++Idx;
			const Vec2 Goal = R.Polyline[Idx];
			const double D = Dist(Goal, Pos);
			const double V = (std::min)(11.0, D / Dt);
			if (D > 1e-9) Vel = {(Goal.X - Pos.X) / D * V, (Goal.Y - Pos.Y) / D * V};
		}
		Pos = {Pos.X + Vel.X * Dt, Pos.Y + Vel.Y * Dt};
		F.Position = Pos;
		F.Velocity = Vel;
		T += Dt;
		const RuntimeEvents Ev = C.Tick(Dt, F, W, T);
		Notes += int32_t(Ev.Notifications.size());
		for (const MissionEvent& E : Ev.Missions)
			if (E.MissionId == Id && E.What != MissionEvent::Type::ObjectiveDone)
			{
				bDone = true;
				EXPECT_TRUE(E.What == MissionEvent::Type::Completed);
				if (E.What != MissionEvent::Type::Completed) std::printf("    mislukt: %s\n", E.Text.c_str());
			}
	}
	EXPECT_TRUE(bDone);
	EXPECT_TRUE(W.GetBalance() > Before);
	EXPECT_TRUE(W.VerifyLedger(100000));
	EXPECT_TRUE(Notes >= 2);
	std::printf("    taxirit verdiend: %s in %.0f s speltijd; verkeer: %llu ritten voltooid, %d agenten\n",
		FormatVc(W.GetBalance() - Before).c_str(), T - 8.0 * 3600.0, (unsigned long long)C.Traffic().GetStats().VehicleTrips,
		int32_t(C.Police().Units().size()));
	EXPECT_TRUE(C.Traffic().GetStats().VehicleTrips > 0);
	EXPECT_TRUE(C.Traffic().GetStats().RedLightEntries == 0);
}

TEST_CASE(CityRuntime_SpeedingInFrontOfPoliceCostsMoney)
{
	CityRuntime C;
	Wallet W(100000);
	const double T0 = 9.0 * 3600.0;
	// Warm up so the patrol cars are on the road.
	PlayerFrame Idle;
	Idle.Position = C.Directory().OfKind(PoiKind::Home).front()->Kerb;
	for (int32_t I = 0; I < 20; ++I) C.Tick(0.5, Idle, W, T0 + I * 0.5);
	const PoliceUnit U = C.Police().Units().front(); // copy: the unit list grows when the chase starts
	const NetEdge& E = C.Roads().Edges()[size_t(U.Edge)];
	// Race past the patrol car along its street at 2x the limit.
	PlayerFrame F;
	F.bInVehicle = true;
	F.Position = U.Pos;
	F.Velocity = {E.Dir.X * E.SpeedLimitMs * 2.0, E.Dir.Y * E.SpeedLimitMs * 2.0};
	const Cents Before = W.GetBalance();
	const int32_t Unread = C.GetPhone().Unread();
	const RuntimeEvents Ev = C.Tick(0.1, F, W, T0 + 11.0);
	EXPECT_TRUE(C.SpeedingTickets() == 1);
	EXPECT_TRUE(W.GetBalance() < Before);
	EXPECT_TRUE(C.GetPhone().Unread() == Unread + 1);
	EXPECT_TRUE(!Ev.Notifications.empty());
	if (!Ev.Notifications.empty()) std::printf("    %s\n", Ev.Notifications.front().c_str());
	// Within the 30 s cooldown the same camera/patrol does not fine twice.
	C.Tick(0.1, F, W, T0 + 11.1);
	EXPECT_TRUE(C.SpeedingTickets() == 1);
	// Unwitnessed speeding (far from every patrol) is not fined.
	CityRuntime C2;
	Wallet W2(100000);
	PlayerFrame Far;
	Far.bInVehicle = true;
	Far.Position = U.Pos;
	Far.Velocity = F.Velocity;
	// Move far away from every unit of the fresh runtime.
	double Best = -1.0;
	for (const NetEdge& Ed : C2.Roads().Edges())
	{
		double Nearest = 1e18;
		for (const PoliceUnit& P : C2.Police().Units()) Nearest = (std::min)(Nearest, Dist(P.Pos, Ed.A));
		if (C2.Police().Units().empty()) Nearest = 1e9;
		if (Nearest > Best)
		{
			Best = Nearest;
			Far.Position = Ed.A;
		}
	}
	C2.Tick(0.1, Far, W2, T0);
	EXPECT_TRUE(C2.SpeedingTickets() == 0 && W2.GetBalance() == 100000);
}
