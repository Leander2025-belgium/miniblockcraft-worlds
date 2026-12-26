#include "Genesis/CityRuntime.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace genesis
{
namespace
{
DistrictPlan MakePlan(const CityRuntimeSettings& S)
{
	DistrictSpec Spec = S.District;
	Spec.Seed = S.Seed;
	return GenerateDistrict(Spec);
}
CitySimSettings SimSettings(const CityRuntimeSettings& S)
{
	CitySimSettings C;
	C.Vehicles = S.Vehicles;
	C.Pedestrians = S.Pedestrians;
	C.Seed = S.Seed;
	return C;
}
} // namespace

CityRuntime::CityRuntime(const CityRuntimeSettings& InSettings)
	: Config(InSettings)
	, DistrictData(MakePlan(InSettings))
	, Net(RoadNetwork::FromDistrict(DistrictData))
	, Walk(SidewalkGraph::FromDistrict(DistrictData, Net))
	, Station(StationLayout::Build(MakeMunkbayCentraal(), DistrictData.StationFootprint))
	, Dir(CityDirectory::Build(DistrictData, Net))
	, Market(PropertyMarket::Build(DistrictData, Dir))
	, MapData(WorldMap::Build(DistrictData, Net, Dir))
	, Random(InSettings.Seed ^ 0xC17Full)
{
	Sim = std::make_unique<CitySim>(Net, Walk, SimSettings(Config));
	Cops = std::make_unique<PoliceDispatch>(Net, Dir, Config.Seed + 7);
	BuildMunkbayNetwork(Times);
	Times.Build();
	for (Mission& M : StoryMissions(Dir)) Jobs.Offer(std::move(M));
	Handset.Receive({"Gemeente Munkbay", "Welkom in Munkbay! Open de Kaart-app om de stad te verkennen.", 0.0, false, 0});
}

std::string CityRuntime::Validate() const
{
	if (std::string E = ValidateDistrict(DistrictData); !E.empty()) return "wijk: " + E;
	if (std::string E = Net.Validate(); !E.empty()) return "wegennet: " + E;
	if (std::string E = Dir.Validate(DistrictData, Net); !E.empty()) return "adresboek: " + E;
	if (std::string E = Station.Validate(MakeMunkbayCentraal()); !E.empty()) return "Munkbay Centraal: " + E;
	if (Times.GetTrips().empty()) return "dienstregeling is leeg";
	if (Market.Listings().empty()) return "geen woningen te koop";
	return {};
}

void CityRuntime::RefreshJobOffers(const Vec2& Near)
{
	for (uint32_t Id : OfferIds)
	{
		const Mission* M = Jobs.Find(Id);
		if (M && M->State == MissionState::Offered) Jobs.Abandon(Id);
	}
	OfferIds.clear();
	for (int32_t I = 0; I < Config.JobOffersPerKind; ++I)
	{
		OfferIds.push_back(Jobs.Offer(MakeTaxiFare(Dir, Net, Random, Near)));
		OfferIds.push_back(Jobs.Offer(MakeDelivery(Dir, Net, Random, Near)));
	}
}

uint32_t CityRuntime::OfferBusShift(int32_t Stops)
{
	const uint32_t Id = Jobs.Offer(MakeBusShift(Dir, Net, Random, Stops));
	OfferIds.push_back(Id);
	return Id;
}

std::vector<const Mission*> CityRuntime::OpenOffers() const
{
	std::vector<const Mission*> Out;
	for (const Mission& M : Jobs.All())
		if (M.State == MissionState::Offered) Out.push_back(&M);
	return Out;
}

EnterableBuilding CityRuntime::BuildLot(int32_t LotIndex) const
{
	const Lot& L = DistrictData.Lots[size_t(LotIndex)];
	// The station is built by StationLayout; other lots get interiors when the plan says so.
	const int32_t Floors = L.bInterior && L.Use != BuildingUse::Station ? (std::min)(L.Floors, Config.HollowFloors) : 0;
	if (Floors <= 0)
	{
		EnterableBuilding B;
		B.Design = DesignBuilding(L, LotIndex, DistrictData.Spec.Seed);
		B.Mesh = BuildBuildingMesh(B.Design, B.Options);
		B.Error = "niet toegankelijk volgens het stadsplan";
		return B;
	}
	return BuildEnterableBuilding(L, LotIndex, DistrictData.Spec.Seed, Floors);
}

void CityRuntime::ReportOffences(const PlayerFrame& P, double GameTimeS, RuntimeEvents& Out)
{
	bool bWitness = false;
	for (const PoliceUnit& U : Cops->Units())
		if (Cops->CanSee(U.Pos, U.Edge, P.Position)) bWitness = true;
	auto Report = [&](Offence O, double Over)
	{
		const size_t Before = WantedLevel.PendingFines().size();
		const int32_t StarsBefore = WantedLevel.Stars();
		WantedLevel.Report(O, P.Position, bWitness, GameTimeS, Over);
		if (WantedLevel.PendingFines().size() > Before)
			Out.Notifications.push_back("Boete: " + std::string(OffenceNameNl(O)) + ", " + FormatVc(WantedLevel.PendingFines().back().Amount));
		if (WantedLevel.Stars() > StarsBefore)
		{
			char Buf[64];
			std::snprintf(Buf, sizeof(Buf), "Gezocht: %d ster%s", WantedLevel.Stars(), WantedLevel.Stars() == 1 ? "" : "ren");
			Out.Notifications.push_back(Buf);
		}
	};
	if (P.bInVehicle)
	{
		double S = 0.0;
		const int32_t E = Net.NearestEdge(P.Position, &S);
		const double SpeedKmh = std::hypot(P.Velocity.X, P.Velocity.Y) * 3.6;
		if (E >= 0 && SpeedingCooldown <= 0.0)
		{
			const double Over = SpeedKmh - Net.Edges()[size_t(E)].SpeedLimitMs * 3.6;
			if (Over > 10.0) // tolerance as with real speed cameras
			{
				Report(Offence::Speeding, std::floor(Over));
				SpeedingCooldown = 30.0;
				if (bWitness) ++Tickets;
			}
		}
		if (P.bRanRedLight) Report(Offence::RedLight, 0.0);
		if (P.bCollidedWithVehicle) Report(Offence::HitVehicle, 0.0);
		if (P.bDrivesStolenVehicle) Report(Offence::VehicleTheft, 0.0);
	}
	if (P.bCollidedWithPedestrian) Report(Offence::HitPedestrian, 0.0);
}

RuntimeEvents CityRuntime::Tick(double Dt, const PlayerFrame& Player, Wallet& W, double GameTimeS, const TrafficConditions& C, double ClockScale)
{
	RuntimeEvents Out;
	SpeedingCooldown = (std::max)(0.0, SpeedingCooldown - Dt);
	// Traffic yields to the player's car or body.
	Sim->SetPlayerObstacle(true, Player.Position, Player.Velocity);
	Sim->Tick(Dt, C);

	ReportOffences(Player, GameTimeS, Out);
	const int32_t StarsBefore = WantedLevel.Stars();
	Out.Pursuit = Cops->Tick(Dt, WantedLevel, Player.Position, std::hypot(Player.Velocity.X, Player.Velocity.Y), W, GameTimeS);
	if (Out.Pursuit.bBusted)
		Out.Notifications.push_back("Gearresteerd. Boete " + FormatVc(Out.Pursuit.Fine) + "; je wordt vrijgelaten bij het politiebureau.");
	else if (Out.Pursuit.bEscaped)
		Out.Notifications.push_back("Je bent de politie kwijt.");
	else if (StarsBefore > 0 && WantedLevel.Stars() == 0)
		Out.Notifications.push_back("Niet meer gezocht.");

	if (!WantedLevel.PendingFines().empty()) Handset.DeliverFines(WantedLevel.PendingFines(), W);

	PlayerSnapshot S;
	S.Position = Player.Position;
	S.SpeedMs = std::hypot(Player.Velocity.X, Player.Velocity.Y);
	S.bInVehicle = Player.bInVehicle;
	S.VehicleCondition = Player.VehicleCondition;
	S.WantedStars = WantedLevel.Stars();
	S.bArrested = Out.Pursuit.bBusted;
	Out.Missions = Jobs.Tick(Dt, S, W, GameTimeS);
	for (const MissionEvent& E : Out.Missions)
	{
		Out.Notifications.push_back(E.Text);
		if (E.What != MissionEvent::Type::ObjectiveDone)
		{
			const Mission* M = Jobs.Find(E.MissionId);
			Handset.Receive({M ? M->Giver : std::string("Munkbay"), E.Text, GameTimeS, false, E.MissionId});
		}
	}
	// Keep the GPS on the active objective.
	if (const Mission* M = Jobs.Active(); M && M->Current < M->Objectives.size())
	{
		const Vec2 Goal = M->Objectives[M->Current].Target;
		const GpsRoute& R = MapData.Route();
		const bool bStale = !R.bFound || R.Polyline.empty() ||
			std::hypot(R.Polyline.back().X - Goal.X, R.Polyline.back().Y - Goal.Y) > 30.0;
		if (bStale) MapData.SetWaypoint(Player.Position, Goal);
	}
	Handset.Tick(Dt * ClockScale, Player.bPhoneScreenOn);
	return Out;
}
} // namespace genesis
