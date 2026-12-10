#include "TestFramework.h"
#include "Genesis/TrafficSignal.h"
#include "Genesis/Transit.h"

using namespace genesis;

TEST_CASE(Signals_ConflictModel)
{
	const Intersection X = Intersection::MakeFourWay();
	// straight 0..3 (N,E,S,W), right 4..7, left 8..11, ped 12..15
	EXPECT_TRUE(X.Conflict(0, 1) == ConflictLevel::Hard);   // N straight x E straight
	EXPECT_TRUE(X.Conflict(0, 2) == ConflictLevel::None);   // opposing straights
	EXPECT_TRUE(X.Conflict(8, 2) == ConflictLevel::Hard);   // N left x S straight
	EXPECT_TRUE(X.Conflict(8, 10) == ConflictLevel::None);  // opposing protected lefts
	EXPECT_TRUE(X.Conflict(4, 2) == ConflictLevel::None);   // N right x S straight
	EXPECT_TRUE(X.Conflict(4, 10) == ConflictLevel::Hard);  // N right and S left both enter the W exit (merge)
	EXPECT_TRUE(X.Conflict(4, 11) == ConflictLevel::None);  // N right (to W) x W left (to S): separate paths
	EXPECT_TRUE(X.Conflict(0, 13) == ConflictLevel::None);  // N straight x pedestrians over E leg
	EXPECT_TRUE(X.Conflict(0, 12) == ConflictLevel::Hard);  // N straight x pedestrians over N leg
	EXPECT_TRUE(X.Conflict(4, 15) == ConflictLevel::Permissive); // N right turn x pedestrians over W leg
	EXPECT_TRUE(X.Conflict(12, 13) == ConflictLevel::None);
}

TEST_CASE(Signals_DefaultPlanIsSafe)
{
	const Intersection X = Intersection::MakeFourWay();
	SignalController Ctl(X, SignalController::DefaultFourWayPlan());
	EXPECT_EQ_STR(Ctl.Validate(), "");

	std::vector<SignalPhase> Bad = SignalController::DefaultFourWayPlan();
	Bad[0].Groups.push_back(1); // E straight together with N-S straight
	SignalController BadCtl(X, Bad);
	EXPECT_TRUE(!BadCtl.Validate().empty());
}

static bool ActiveSetSafe(const Intersection& X, const SignalController& C)
{
	const int32_t N = int32_t(X.GetGroups().size());
	for (int32_t A = 0; A < N; ++A)
		for (int32_t B = A + 1; B < N; ++B)
			if (C.GetAspect(A) != SignalAspect::Red && C.GetAspect(B) != SignalAspect::Red && X.Conflict(A, B) == ConflictLevel::Hard) return false;
	return true;
}

TEST_CASE(Signals_SimulationNeverShowsConflictingGreens)
{
	const Intersection X = Intersection::MakeFourWay();
	for (int32_t Mode = 0; Mode < 2; ++Mode)
	{
		SignalController Ctl(X, SignalController::DefaultFourWayPlan());
		Ctl.SetActuated(Mode == 1);
		Rng R(99);
		bool bSafe = true;
		std::vector<double> GreenTime(X.GetGroups().size(), 0.0);
		for (int32_t Step = 0; Step < 36000; ++Step) // 1 hour at 0.1 s
		{
			if (Step % 50 == 0)
				for (int32_t G = 0; G < int32_t(X.GetGroups().size()); ++G) Ctl.SetDemand(G, R.Chance(0.3));
			Ctl.Tick(0.1);
			bSafe = bSafe && ActiveSetSafe(X, Ctl);
			for (int32_t G = 0; G < int32_t(X.GetGroups().size()); ++G)
				if (Ctl.GetAspect(G) == SignalAspect::Green) GreenTime[size_t(G)] += 0.1;
		}
		EXPECT_TRUE(bSafe);
		bool bAllServed = true;
		for (double T : GreenTime) bAllServed = bAllServed && T > 60.0;
		EXPECT_TRUE(bAllServed); // no starvation
	}
}

TEST_CASE(Transit_MunkbayCentraalLayout)
{
	const Station S = MakeMunkbayCentraal();
	int32_t Rail = 0, Tram = 0, Bus = 0, Metro = 0;
	bool bLevels = true;
	for (const Platform& P : S.Platforms)
	{
		switch (P.Mode)
		{
		case TransitMode::Rail: ++Rail; bLevels = bLevels && P.Level == 1; break;
		case TransitMode::Tram: ++Tram; bLevels = bLevels && P.Level == 0; break;
		case TransitMode::Bus: ++Bus; bLevels = bLevels && P.Level == 0; break;
		case TransitMode::Metro: ++Metro; bLevels = bLevels && P.Level == -1; break;
		}
	}
	EXPECT_TRUE(Rail == 30 && Tram == 10 && Bus == 15 && Metro == 10);
	EXPECT_TRUE(bLevels);
}

TEST_CASE(Transit_TimetableAndPlatformsWithoutConflicts)
{
	Timetable T;
	BuildMunkbayNetwork(T);
	EXPECT_EQ_STR(T.Build(), "");
	EXPECT_TRUE(T.GetTrips().size() > 1000);
	EXPECT_TRUE(T.GetUnassignedCount() == 0);

	// No two vehicles of the same mode on the same platform at once.
	const int32_t Hub = T.FindStation("MBC");
	struct Occ
	{
		int32_t Mode, Platform;
		double A, D;
	};
	std::vector<Occ> Occs;
	for (const Trip& Tr : T.GetTrips())
		for (const StopEvent& E : Tr.Events)
			if (E.StationIndex == Hub) Occs.push_back({int32_t(T.GetLines()[size_t(Tr.LineIndex)].Mode), E.PlatformNumber, E.ArrivalS, E.DepartureS});
	bool bClash = false;
	for (size_t I = 0; I < Occs.size() && !bClash; ++I)
		for (size_t J = I + 1; J < Occs.size(); ++J)
			if (Occs[I].Mode == Occs[J].Mode && Occs[I].Platform == Occs[J].Platform && Occs[I].A < Occs[J].D && Occs[J].A < Occs[I].D)
			{
				bClash = true;
				break;
			}
	EXPECT_TRUE(!bClash);

	// Canon: S1 runs every 15 minutes during the day and stops at Munkbay Centraal.
	const std::vector<Departure> Board = T.NextDepartures("MBC", 8.0 * 3600.0, 400);
	int32_t S1 = 0;
	bool bSorted = true;
	for (size_t I = 0; I < Board.size(); ++I)
	{
		if (Board[I].LineId == "S1" && Board[I].DepartureS < 9.0 * 3600.0) ++S1;
		if (I > 0 && Board[I].DepartureS < Board[I - 1].DepartureS) bSorted = false;
	}
	EXPECT_TRUE(S1 == 8); // 4 per hour in each direction
	EXPECT_TRUE(bSorted);
	// Canon platforms: ICE Frankfurt departs from track 1, AX1 from track 2, ICE Amsterdam from 3.
	bool bIce = false, bAx = false, bIceA = false;
	for (const Departure& D : T.NextDepartures("MBC", 6.0 * 3600.0, 2000))
	{
		if (D.LineId == "ICE-F" && D.PlatformLabel == "Spoor 1") bIce = true;
		if (D.LineId == "AX1" && D.PlatformLabel == "Spoor 2") bAx = true;
		if (D.LineId == "ICE-A" && D.PlatformLabel == "Spoor 3") bIceA = true;
	}
	EXPECT_TRUE(bIce && bAx && bIceA);
}

TEST_CASE(Transit_TripPositionAndBoarding)
{
	Timetable T;
	BuildMunkbayNetwork(T);
	T.Build();
	const std::vector<Departure> Board = T.NextDepartures("MBC", 10.0 * 3600.0, 50);
	EXPECT_TRUE(!Board.empty());
	const Departure& D = Board.front();
	const TripPosition AtStop = T.GetTripPosition(D.TripIndex, D.DepartureS - 1.0);
	EXPECT_TRUE(AtStop.bInService && AtStop.bAtStop);
	const TripPosition Moving = T.GetTripPosition(D.TripIndex, D.DepartureS + 30.0);
	EXPECT_TRUE(Moving.bInService && !Moving.bAtStop && Moving.SegmentFraction > 0.0 && Moving.SegmentFraction < 1.0);
	const TransitMode Mode = T.GetLines()[size_t(T.GetTrips()[size_t(D.TripIndex)].LineIndex)].Mode;
	EXPECT_TRUE(T.FindTripAtPlatform("MBC", Mode, D.PlatformNumber, D.DepartureS - 1.0) == D.TripIndex);
	EXPECT_TRUE(!T.GetTripPosition(D.TripIndex, 3.0 * 3600.0).bInService);
}
