#include "TestFramework.h"
#include "Genesis/Gameplay.h"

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
const CityDirectory& Dir()
{
	static const CityDirectory D = CityDirectory::Build(Plan(), Net());
	return D;
}
double Dist(const Vec2& A, const Vec2& B)
{
	return std::hypot(A.X - B.X, A.Y - B.Y);
}

// Drives a mission like a careful player: follows the GPS polyline at CruiseMs to each
// objective, then stands still until it is done. Returns the events of the whole run.
std::vector<MissionEvent> DriveMission(MissionSystem& Ms, Wallet& W, Vec2 Pos, double CruiseMs, double ConditionLossPerKm,
	double* OutTime = nullptr)
{
	std::vector<MissionEvent> All;
	const double Dt = 0.5;
	double T = 0.0, Condition = 1.0;
	PlayerSnapshot P;
	P.bInVehicle = true;
	for (int32_t Guard = 0; Guard < 64 && Ms.Active(); ++Guard)
	{
		const Objective& O = Ms.Active()->Objectives[Ms.Active()->Current];
		const GpsRoute Rt = Net().PlanRoute(Pos, O.Target);
		// Drive along the polyline.
		for (size_t I = 1; I < Rt.Polyline.size() && Ms.Active(); ++I)
		{
			const Vec2 A = Rt.Polyline[I - 1], B = Rt.Polyline[I];
			const double L = Dist(A, B);
			for (double S = 0.0; S < L && Ms.Active(); S += CruiseMs * Dt)
			{
				Pos = {A.X + (B.X - A.X) * S / L, A.Y + (B.Y - A.Y) * S / L};
				Condition -= ConditionLossPerKm * CruiseMs * Dt / 1000.0;
				P.Position = Pos;
				P.SpeedMs = CruiseMs;
				P.VehicleCondition = Condition;
				T += Dt;
				for (const MissionEvent& E : Ms.Tick(Dt, P, W, T)) All.push_back(E);
			}
		}
		// Arrive and stop on the target.
		Pos = O.Target;
		P.Position = Pos;
		P.SpeedMs = 0.0;
		for (int32_t K = 0; K < 60 && Ms.Active() && &Ms.Active()->Objectives[Ms.Active()->Current] == &O; ++K)
		{
			T += Dt;
			for (const MissionEvent& E : Ms.Tick(Dt, P, W, T)) All.push_back(E);
		}
	}
	if (OutTime) *OutTime = T;
	return All;
}
} // namespace

TEST_CASE(Gameplay_DirectoryHasAddressesAndOpeningHours)
{
	const CityDirectory& D = Dir();
	const std::string E = D.Validate(Plan(), Net());
	if (!E.empty()) std::printf("    %s\n", E.c_str());
	EXPECT_TRUE(E.empty());
	int32_t Counts[size_t(PoiKind::Count)] = {};
	for (const Poi& P : D.Pois()) ++Counts[size_t(P.Kind)];
	std::printf("    %zu adressen: %d winkels/horeca, %d dealers, %d tankstations, %d politie, %d woningen\n", D.Pois().size(),
		Counts[0] + Counts[1] + Counts[2] + Counts[3] + Counts[4], Counts[size_t(PoiKind::Dealership)], Counts[size_t(PoiKind::FuelStation)],
		Counts[size_t(PoiKind::Police)], Counts[size_t(PoiKind::Home)]);
	EXPECT_TRUE(Counts[size_t(PoiKind::Dealership)] == 2);
	EXPECT_TRUE(Counts[size_t(PoiKind::Home)] > 500);
	const Poi* Police = D.OfKind(PoiKind::Police).front();
	std::printf("    bv. %s, %s\n", Police->Name.c_str(), Police->Address().c_str());
	EXPECT_TRUE(!D.Search("politie").empty());
	EXPECT_TRUE(!D.Search("OCEAN").empty());
	for (const Poi* P : D.Search("ocean")) EXPECT_TRUE(P->Kind != PoiKind::Home); // private addresses stay private
	const Poi* Club = D.OfKind(PoiKind::Nightclub).front();
	EXPECT_TRUE(CityDirectory::IsOpen(*Club, 2.0) && !CityDirectory::IsOpen(*Club, 12.0));
	const Poi* Super = D.OfKind(PoiKind::Supermarket).front();
	EXPECT_TRUE(CityDirectory::IsOpen(*Super, 9.0) && !CityDirectory::IsOpen(*Super, 22.5));
	EXPECT_TRUE(CityDirectory::IsOpen(*D.OfKind(PoiKind::Hospital).front(), 3.0));
	const Poi* Near = D.Nearest(PoiKind::Cafe, Super->Entrance);
	for (const Poi* C : D.OfKind(PoiKind::Cafe)) EXPECT_TRUE(Dist(C->Entrance, Super->Entrance) >= Dist(Near->Entrance, Super->Entrance));
}

TEST_CASE(Gameplay_ShopsTakeMoneyOnlyWhenOpenAndAffordable)
{
	Wallet W(2000);
	Inventory Inv;
	const Poi& Cafe = *Dir().OfKind(PoiKind::Cafe).front();
	EXPECT_TRUE(BuyItem(W, Inv, Cafe, "food.coffee", 2, 9.0, 100.0) == ShopResult::Ok);
	EXPECT_TRUE(W.GetBalance() == 2000 - 560);
	EXPECT_TRUE(Inv.Count("food.coffee") == 2);
	EXPECT_TRUE(BuyItem(W, Inv, Cafe, "food.coffee", 1, 3.0, 200.0) == ShopResult::Closed);
	EXPECT_TRUE(BuyItem(W, Inv, Cafe, "tech.laptop", 1, 9.0, 200.0) == ShopResult::UnknownItem);
	EXPECT_TRUE(BuyItem(W, Inv, Cafe, "food.club", 0, 9.0, 200.0) == ShopResult::InvalidQuantity);
	const Poi& Tech = *Dir().OfKind(PoiKind::Electronics).front();
	EXPECT_TRUE(BuyItem(W, Inv, Tech, "phone.lumen_x", 1, 12.0, 300.0) == ShopResult::InsufficientFunds);
	EXPECT_TRUE(W.GetBalance() == 1440);
	EXPECT_TRUE(Inv.Remove("food.coffee") && Inv.Count("food.coffee") == 1);
	EXPECT_TRUE(!Inv.Remove("food.coffee", 5));
	EXPECT_TRUE(W.VerifyLedger(2000));
	EXPECT_TRUE(W.GetLedger().back().Category == TxCategory::Food);
	for (PoiKind K : {PoiKind::Supermarket, PoiKind::Clothing, PoiKind::Electronics, PoiKind::Restaurant, PoiKind::Cafe, PoiKind::FuelStation,
			 PoiKind::Mall, PoiKind::Station})
	{
		EXPECT_TRUE(!Catalog(K).empty());
		for (const ShopItem& I : Catalog(K)) EXPECT_TRUE(I.Price > 0 && !I.Name.empty());
	}
}

TEST_CASE(Gameplay_DealershipGarageAndRepairs)
{
	const Cents Start = 50000000; // 500.000 VC
	Wallet W(Start);
	Garage G;
	const Poi& Dealer = *Dir().OfKind(PoiKind::Dealership).front();
	const Poi& NotDealer = *Dir().OfKind(PoiKind::Cafe).front();
	const VehicleSpec& Gt = *FindVehicle("vehicle.zenvo_gt");
	std::string P1, P2;
	EXPECT_TRUE(G.Buy(W, Gt, NotDealer, 1.0) == TxResult::InvalidAmount);
	EXPECT_TRUE(G.Buy(W, Gt, Dealer, 1.0, &P1) == TxResult::Ok);
	EXPECT_TRUE(G.Buy(W, Gt, Dealer, 2.0, &P2) == TxResult::Ok);
	std::printf("    kentekens %s en %s\n", P1.c_str(), P2.c_str());
	EXPECT_TRUE(P1 != P2 && P1.size() == 9 && P1.rfind("GI-", 0) == 0);
	EXPECT_TRUE(W.GetBalance() == Start - 2 * Gt.PriceCents);
	EXPECT_TRUE(W.Owns(Gt.Id + "#" + P1));
	EXPECT_TRUE(Dist(G.Find(P1)->ParkedAt, Dealer.Kerb) < 1e-9);
	Wallet Poor(100);
	EXPECT_TRUE(G.Buy(Poor, Gt, Dealer, 3.0) == TxResult::InsufficientFunds);
	EXPECT_TRUE(G.Vehicles().size() == 2);
	// Crash, repair, sell.
	OwnedVehicle& V = *G.Find(P1);
	VehicleDamage D;
	D.ApplyImpact(14.0, -1, 0);
	for (size_t I = 0; I < 4; ++I) V.DamageZones[I] = D.Zone(DamageZone(I));
	V.EngineDamage = D.Engine();
	const Cents DamagedValue = G.ResaleValue(V);
	const Cents Before = W.GetBalance();
	EXPECT_TRUE(G.Repair(W, P1, 4.0) == TxResult::Ok);
	const Cents RepairCost = Before - W.GetBalance();
	EXPECT_TRUE(RepairCost == D.Effects(Gt).RepairCostCents && RepairCost > 0);
	EXPECT_TRUE(G.ResaleValue(*G.Find(P1)) > DamagedValue);
	EXPECT_TRUE(G.ResaleValue(*G.Find(P1)) < Gt.PriceCents);
	const Cents Value = G.ResaleValue(*G.Find(P1));
	const Cents B2 = W.GetBalance();
	EXPECT_TRUE(G.Sell(W, P1, 5.0) == TxResult::Ok);
	EXPECT_TRUE(W.GetBalance() - B2 == Value);
	EXPECT_TRUE(!W.Owns(Gt.Id + "#" + P1) && G.Find(P1) == nullptr);
	EXPECT_TRUE(G.Sell(W, P1, 6.0) == TxResult::NotOwned);
	// Impounded after an arrest: pay to get it back.
	G.Find(P2)->bImpounded = true;
	EXPECT_TRUE(G.Recover(W, P2, 7.0) == TxResult::Ok && !G.Find(P2)->bImpounded);
	EXPECT_TRUE(G.Recover(W, P2, 8.0) == TxResult::InvalidAmount);
	EXPECT_TRUE(W.VerifyLedger(Start));
}

TEST_CASE(Gameplay_PropertyMarket)
{
	PropertyMarket M = PropertyMarket::Build(Plan(), Dir());
	const auto& L = M.Listings();
	std::set<std::string> Ids;
	double LuxSum = 0, LuxN = 0, ResSum = 0, ResN = 0;
	for (const PropertyListing& P : L)
	{
		EXPECT_TRUE(Ids.insert(P.Id).second);
		EXPECT_TRUE(P.Price > 0 && P.AreaM2 >= 20.0 && P.Bedrooms >= 1);
		EXPECT_TRUE(!P.Address.empty());
		const double PerM2 = double(P.Price) / 100.0 / P.AreaM2;
		EXPECT_TRUE(PerM2 > 3000.0 && PerM2 < 15000.0);
		if (P.LotZone == Zone::LuxuryResidential) { LuxSum += PerM2; LuxN += 1; }
		if (P.LotZone == Zone::Residential) { ResSum += PerM2; ResN += 1; }
	}
	std::printf("    %zu woningen te koop; gemiddeld %.0f VC/m2 (woonwijk) en %.0f VC/m2 (luxe)\n", L.size(), ResSum / (std::max)(1.0, ResN),
		LuxSum / (std::max)(1.0, LuxN));
	EXPECT_TRUE(L.size() > 800);
	EXPECT_TRUE(ResN > 0 && LuxN > 0 && LuxSum / LuxN > 1.8 * ResSum / ResN);
	const Cents Budget = 30000000; // 300.000 VC
	const auto Cheap = M.Affordable(Budget);
	EXPECT_TRUE(!Cheap.empty());
	for (size_t I = 1; I < Cheap.size(); ++I) EXPECT_TRUE(Cheap[I - 1]->Price <= Cheap[I]->Price);
	Wallet W(Budget);
	const std::string Id = Cheap.front()->Id;
	std::printf("    goedkoopste: %s, %s, %.0f m2, %s\n", Cheap.front()->Title.c_str(), Cheap.front()->Address.c_str(),
		Cheap.front()->AreaM2, FormatVc(Cheap.front()->Price).c_str());
	EXPECT_TRUE(M.Buy(W, Id, 10.0) == TxResult::Ok);
	EXPECT_TRUE(M.HomeId() == Id);
	EXPECT_TRUE(M.Buy(W, Id, 11.0) == TxResult::AlreadyOwned);
	EXPECT_TRUE(!M.SetHome(W, L.back().Id));
	const Cents Before = W.GetBalance();
	EXPECT_TRUE(M.Sell(W, Id, 12.0) == TxResult::Ok);
	EXPECT_TRUE(W.GetBalance() - Before == Cents(double(M.Find(Id)->Price) * 0.92));
	EXPECT_TRUE(M.HomeId().empty());
	EXPECT_TRUE(W.VerifyLedger(Budget));
}

TEST_CASE(Gameplay_JobsAreDrivableAndPay)
{
	const Vec2 Start = Dir().OfKind(PoiKind::Station).front()->Kerb;
	Rng R(77);
	int32_t Done = 0;
	Cents Earned = 0;
	for (int32_t K = 0; K < 6; ++K)
	{
		Mission M = K % 3 == 0 ? MakeTaxiFare(Dir(), Net(), R, Start) : (K % 3 == 1 ? MakeDelivery(Dir(), Net(), R, Start) : MakeBusShift(Dir(), Net(), R, 5));
		EXPECT_TRUE(!M.Objectives.empty() && M.Reward > 0 && M.TimeLimitS > 0.0);
		MissionSystem Ms;
		Wallet W(0);
		const uint32_t Id = Ms.Offer(M);
		PlayerSnapshot OnFoot;
		EXPECT_TRUE(!Ms.Accept(Id, OnFoot)); // jobs need a vehicle
		PlayerSnapshot InCar;
		InCar.bInVehicle = true;
		InCar.Position = Start;
		EXPECT_TRUE(Ms.Accept(Id, InCar));
		double T = 0.0;
		// 9 m/s (32 km/h) average: city driving with lights and junctions.
		const auto Ev = DriveMission(Ms, W, Start, 9.0, 0.0, &T);
		const Mission& Res = *Ms.Find(Id);
		if (Res.State != MissionState::Completed) std::printf("    %s: %s na %.0f s (limiet %.0f s)\n", Res.Title.c_str(), Res.FailReason.c_str(), T, Res.TimeLimitS);
		EXPECT_TRUE(Res.State == MissionState::Completed);
		EXPECT_TRUE(Ev.size() == Res.Objectives.size() + 1);
		EXPECT_TRUE(W.GetBalance() == Res.Paid && Res.Paid >= Res.Reward); // on time and undamaged: at least the fare
		EXPECT_TRUE(W.GetLedger().back().Category == TxCategory::Wage);
		Done += Res.State == MissionState::Completed;
		Earned += Res.Paid;
		std::printf("    %-58s %4.0f s / %4.0f s  %s\n", Res.Title.c_str(), T, Res.TimeLimitS, FormatVc(Res.Paid).c_str());
	}
	EXPECT_TRUE(Done == 6);
	std::printf("    samen verdiend: %s\n", FormatVc(Earned).c_str());
	// Determinism: the same seed offers the same jobs.
	Rng A(5), B(5);
	EXPECT_TRUE(MakeTaxiFare(Dir(), Net(), A, Start).Title == MakeTaxiFare(Dir(), Net(), B, Start).Title);
	// Fares follow the published tariff.
	EXPECT_TRUE(TaxiFare(0.0, 0.0) == 350 && TaxiFare(10000.0, 600.0) == 350 + 2100 + 400);
}

TEST_CASE(Gameplay_MissionsFailHonestly)
{
	const Vec2 Start = Dir().OfKind(PoiKind::Station).front()->Kerb;
	Rng R(3);
	// Fragile cargo damaged on the way: pay drops.
	{
		MissionSystem Ms;
		Mission M = MakeDelivery(Dir(), Net(), R, Start);
		M.bFragileCargo = true;
		Wallet W(0);
		const uint32_t Id = Ms.Offer(M);
		PlayerSnapshot P;
		P.bInVehicle = true;
		EXPECT_TRUE(Ms.Accept(Id, P));
		DriveMission(Ms, W, Start, 9.0, 0.05); // 5% condition per km
		const Mission& Res = *Ms.Find(Id);
		EXPECT_TRUE(Res.State == MissionState::Completed);
		EXPECT_TRUE(Res.DamageTaken > 0.02 && Res.Paid < Res.Reward);
	}
	// Too slow: the taxi customer gives up.
	{
		MissionSystem Ms;
		Wallet W(0);
		const uint32_t Id = Ms.Offer(MakeTaxiFare(Dir(), Net(), R, Start));
		PlayerSnapshot P;
		P.bInVehicle = true;
		Ms.Accept(Id, P);
		DriveMission(Ms, W, Start, 1.5, 0.0);
		EXPECT_TRUE(Ms.Find(Id)->State == MissionState::Failed && Ms.Find(Id)->FailReason == "te laat");
		EXPECT_TRUE(W.GetBalance() == 0);
	}
	// Arrested during a mission.
	{
		MissionSystem Ms;
		Wallet W(0);
		const uint32_t Id = Ms.Offer(MakeDelivery(Dir(), Net(), R, Start));
		PlayerSnapshot P;
		P.bInVehicle = true;
		Ms.Accept(Id, P);
		P.bArrested = true;
		const auto Ev = Ms.Tick(0.1, P, W, 1.0);
		EXPECT_TRUE(Ev.size() == 1 && Ev[0].What == MissionEvent::Type::Failed);
		EXPECT_TRUE(Ms.Active() == nullptr);
	}
	// Story line exists and starts at the station.
	const auto Story = StoryMissions(Dir());
	EXPECT_TRUE(Story.size() == 3);
	for (const Mission& M : Story) EXPECT_TRUE(!M.Objectives.empty() && !M.Giver.empty());
	MissionSystem Ms;
	Wallet W(0);
	const uint32_t First = Ms.Offer(Story[0]);
	const uint32_t Second = Ms.Offer(Story[1]);
	PlayerSnapshot P;
	EXPECT_TRUE(Ms.Accept(First, P));
	EXPECT_TRUE(!Ms.Accept(Second, P)); // one at a time
	for (const Objective& O : Story[0].Objectives)
	{
		P.Position = O.Target;
		Ms.Tick(0.1, P, W, 1.0);
	}
	EXPECT_TRUE(Ms.Find(First)->State == MissionState::Completed && W.GetBalance() == Story[0].Reward);
	EXPECT_TRUE(W.GetLedger().back().Category == TxCategory::Mission);
	EXPECT_TRUE(Ms.CompletedCount(MissionKind::Story) == 1);
}

TEST_CASE(Gameplay_WantedLevelFinesAndPolice)
{
	// Traffic offences caught on camera become fines, not a chase.
	WantedSystem Wanted;
	Wanted.Report(Offence::Speeding, {}, true, 10.0, 23.0);
	Wanted.Report(Offence::RedLight, {}, true, 11.0);
	Wanted.Report(Offence::Speeding, {}, false, 12.0, 30.0); // nobody saw it
	EXPECT_TRUE(Wanted.Stars() == 0);
	EXPECT_TRUE(Wanted.PendingFines().size() == 2);
	EXPECT_TRUE(Wanted.PendingFines()[0].Amount == 5000 + 23 * 600);
	Phone Ph;
	Wallet W(100000);
	Ph.DeliverFines(Wanted.PendingFines(), W);
	EXPECT_TRUE(Wanted.PendingFines().empty() && Ph.Unread() == 2);
	EXPECT_TRUE(W.GetBalance() == 100000 - 18800 - 14000);
	std::printf("    %s\n", Ph.Inbox()[0].Text.c_str());

	const DistrictPlan& Pl = Plan();
	(void)Pl;
	const Poi& Scene = *Dir().OfKind(PoiKind::Mall).front();
	// 1) Hit a pedestrian in front of the police and stay put: arrested.
	{
		WantedSystem Wt;
		PoliceDispatch Pd(Net(), Dir(), 11);
		Wallet Wl(500000);
		Wt.Report(Offence::HitPedestrian, Scene.Kerb, true, 0.0);
		EXPECT_TRUE(Wt.Stars() == 2);
		bool bBusted = false;
		double T = 0.0;
		size_t MaxUnits = 0;
		bool bOnRoads = true;
		double MaxV = 0.0;
		for (; T < 300.0 && !bBusted; T += 0.25)
		{
			const PursuitOutcome O = Pd.Tick(0.25, Wt, Scene.Kerb, 0.0, Wl, T);
			bBusted = O.bBusted;
			if (bBusted)
			{
				EXPECT_TRUE(O.Fine == 80000);
				EXPECT_TRUE(Dist(O.ReleasedAt, Dir().Nearest(PoiKind::Police, Scene.Kerb)->Entrance) < 1e-9);
			}
			MaxUnits = (std::max)(MaxUnits, Pd.Units().size());
			for (const PoliceUnit& U : Pd.Units())
			{
				const NetEdge& E = Net().Edges()[size_t(U.Edge)];
				bOnRoads &= U.S >= 0.0 && U.S <= E.LengthM + 1e-9 && Dist(U.Pos, Net().LanePoint(U.Edge, 0, U.S)) < 1e-6;
				MaxV = (std::max)(MaxV, U.V);
			}
		}
		std::printf("    stilstaan met 2 sterren: gearresteerd na %.0f s (%zu eenheden, max %.0f km/h)\n", T, MaxUnits, MaxV * 3.6);
		EXPECT_TRUE(bBusted && T < 180.0);
		EXPECT_TRUE(Wt.Stars() == 0);
		EXPECT_TRUE(Wl.GetBalance() == 500000 - 80000);
		EXPECT_TRUE(MaxUnits == size_t(Pd.DesiredUnits(2)));
		EXPECT_TRUE(bOnRoads && MaxV <= 36.0);
	}
	// 2) Same offence, but the player got away unseen to the far side of the district: escape.
	{
		WantedSystem Wt;
		PoliceDispatch Pd(Net(), Dir(), 11);
		Wallet Wl(500000);
		Wt.Report(Offence::HitPedestrian, Scene.Kerb, true, 0.0);
		const Poi* Far = nullptr;
		for (const Poi* H : Dir().OfKind(PoiKind::Home))
			if (!Far || Dist(H->Entrance, Scene.Kerb) > Dist(Far->Entrance, Scene.Kerb)) Far = H;
		bool bEscaped = false, bBusted = false;
		double T = 0.0;
		for (; T < 400.0 && !bEscaped && !bBusted; T += 0.25)
		{
			const PursuitOutcome O = Pd.Tick(0.25, Wt, Far->Entrance, 0.0, Wl, T);
			bEscaped = O.bEscaped;
			bBusted = O.bBusted;
		}
		std::printf("    ongezien %.0f m verder: ontsnapt na %.0f s (afkoeltijd %.0f s)\n", Dist(Far->Entrance, Scene.Kerb), T,
			25.0 + 18.0 * 2);
		EXPECT_TRUE(bEscaped && !bBusted);
		EXPECT_TRUE(Wl.GetBalance() == 500000);
		// The extra units go back off duty.
		for (int32_t K = 0; K < 400; ++K) Pd.Tick(0.25, Wt, Far->Entrance, 0.0, Wl, T + K * 0.25);
		EXPECT_TRUE(Pd.Units().size() <= 3);
	}
	// 3) Line of sight follows the street grid.
	{
		PoliceDispatch Pd(Net(), Dir(), 1);
		const auto& Ed = Net().Edges();
		int32_t Long = -1;
		for (int32_t I = 0; I < int32_t(Ed.size()); ++I)
			if (Ed[size_t(I)].LengthM > 160.0 && (Long < 0 || Ed[size_t(I)].LengthM > Ed[size_t(Long)].LengthM)) Long = I;
		EXPECT_TRUE(Long >= 0);
		const Vec2 A = Net().LanePoint(Long, 0, 5.0), B = Net().LanePoint(Long, 0, 155.0);
		EXPECT_TRUE(Pd.CanSee(A, Long, B));
		// 120 m to the side of the street, behind the buildings.
		const NetEdge& E = Ed[size_t(Long)];
		const Vec2 Side{A.X - E.Dir.Y * 120.0, A.Y + E.Dir.X * 120.0};
		EXPECT_TRUE(!Pd.CanSee(A, Long, Side));
		EXPECT_TRUE(Pd.DesiredUnits(0) == 2 && Pd.DesiredUnits(5) == 10);
	}
	// Bystanders call in serious offences even without police nearby.
	WantedSystem Wt;
	Wt.Report(Offence::HitPedestrian, {}, false, 0.0);
	EXPECT_TRUE(Wt.Stars() == 1);
	Wt.Report(Offence::HitPolice, {}, true, 1.0);
	EXPECT_TRUE(Wt.Stars() == 4);
}

TEST_CASE(Gameplay_PhoneAndWorldMap)
{
	EXPECT_TRUE(FormatVc(123456) == "1.234,56 VC");
	EXPECT_TRUE(FormatVc(-1200) == "-12,00 VC");
	EXPECT_TRUE(FormatVc(5) == "0,05 VC");
	EXPECT_TRUE(FormatVc(100000000) == "1.000.000,00 VC");
	Wallet W(10000);
	W.Earn(2550, TxCategory::Wage, "Taxirit", 3600.0 * 26 + 60 * 5);
	const auto Lines = Phone::BankLines(W, 5);
	EXPECT_TRUE(Lines.size() == 2 && Lines[0] == "Saldo: 125,50 VC");
	std::printf("    bank: %s | %s\n", Lines[0].c_str(), Lines[1].c_str());
	EXPECT_TRUE(Lines[1].find("dag 2 02:05") == 0 && Lines[1].find("+25,50 VC") != std::string::npos);
	Phone Ph;
	Ph.Receive({"Mira", "Welkom!", 0.0, false, 1});
	EXPECT_TRUE(Ph.Unread() == 1);
	Ph.MarkAllRead();
	EXPECT_TRUE(Ph.Unread() == 0);
	Ph.Tick(3600.0 * 4, true);
	EXPECT_NEAR(Ph.Battery, 0.5, 1e-9);
	EXPECT_TRUE(std::string(PhoneAppNameNl(PhoneApp::Gps)) == "Navigatie");

	WorldMap M = WorldMap::Build(Plan(), Net(), Dir());
	const Vec2 Nw = M.ToMap({0.0, Plan().Spec.SizeYM}), Se = M.ToMap({Plan().Spec.SizeXM, 0.0});
	EXPECT_NEAR(Nw.X, 0.0, 1e-12);
	EXPECT_NEAR(Nw.Y, 0.0, 1e-12);
	EXPECT_NEAR(Se.X, 1.0, 1e-12);
	EXPECT_NEAR(Se.Y, 1.0, 1e-12);
	const Vec2 P{812.5, 433.0};
	const Vec2 Back = M.ToWorld(M.ToMap(P));
	EXPECT_NEAR(Back.X, P.X, 1e-9);
	EXPECT_NEAR(Back.Y, P.Y, 1e-9);
	EXPECT_TRUE(M.StreetLabels().size() == Net().StreetNames().size());
	for (const MapLabel& L : M.StreetLabels())
	{
		EXPECT_TRUE(L.AngleDeg > -90.0 && L.AngleDeg <= 90.0);
		double S = 0.0;
		const int32_t E = Net().NearestEdge(L.Pos, &S);
		EXPECT_TRUE(E >= 0 && Net().Edges()[size_t(E)].Street >= 0);
		EXPECT_TRUE(Dist(Net().LanePoint(E, 0, Clamp(S, 0.0, Net().Edges()[size_t(E)].LengthM)), L.Pos) < 12.0);
	}
	EXPECT_TRUE(M.ZoneLabels().size() >= 6);
	const Vec2 From = Dir().OfKind(PoiKind::Station).front()->Kerb;
	const Vec2 To = Dir().OfKind(PoiKind::Hospital).front()->Kerb;
	const GpsRoute R = M.SetWaypoint(From, To);
	EXPECT_TRUE(R.bFound && M.Route().DistanceM > 0.0 && !M.Route().Steps.empty());
	M.ClearWaypoint();
	EXPECT_TRUE(!M.Route().bFound);
}
