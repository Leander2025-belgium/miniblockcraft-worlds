#include "Genesis/Population.h"

#include <numeric>

namespace genesis
{
const char* ActivityName(ActivityKind K)
{
	switch (K)
	{
	case ActivityKind::Sleep: return "Sleep";
	case ActivityKind::Home: return "Home";
	case ActivityKind::Commute: return "Commute";
	case ActivityKind::Work: return "Work";
	case ActivityKind::Study: return "Study";
	case ActivityKind::Shop: return "Shop";
	case ActivityKind::Eat: return "Eat";
	case ActivityKind::Leisure: return "Leisure";
	case ActivityKind::Count: break;
	}
	return "?";
}

const Activity* DailyPlan::At(double Hour) const
{
	for (const Activity& A : Activities)
		if (Hour >= A.StartHour && Hour < A.EndHour) return &A;
	return Activities.empty() ? nullptr : &Activities.back();
}

Citizen MakeCitizen(uint64_t WorldSeed, uint64_t Index)
{
	Rng R(HashCombine(WorldSeed, Index));
	Citizen C;
	C.Id = Index;
	const double P = R.NextDouble();
	if (P < 0.42) C.Type = Archetype::OfficeWorker;
	else if (P < 0.58) C.Type = Archetype::ShopWorker;
	else if (P < 0.70) C.Type = Archetype::Student;
	else if (P < 0.85) C.Type = Archetype::Retiree;
	else if (P < 0.92) C.Type = Archetype::NightWorker;
	else C.Type = Archetype::Tourist;
	C.HomePlace = R.RangeInt(0, 9999);
	C.WorkPlace = R.RangeInt(0, 2999);
	C.bOwnsCar = R.Chance(C.Type == Archetype::Student ? 0.15 : 0.55);
	return C;
}

namespace
{
struct PlanBuilder
{
	DailyPlan Plan;
	double Cursor = 0.0;
	void Add(ActivityKind K, PlaceKind P, double UntilHour, bool bIndoor = true, TravelMode M = TravelMode::Walk)
	{
		UntilHour = Clamp(UntilHour, Cursor, 24.0);
		if (UntilHour - Cursor < 1e-6) return;
		Activity A;
		A.Kind = K;
		A.Place = P;
		A.StartHour = Cursor;
		A.EndHour = UntilHour;
		A.bIndoor = bIndoor;
		A.Mode = M;
		Plan.Activities.push_back(A);
		Cursor = UntilHour;
	}
};

TravelMode ChooseMode(const Citizen& C, Rng& R, const WeatherState& W)
{
	const bool bBadWeather = W.PrecipitationMmH > 0.5 || W.SnowCover > 0.2 || W.WindGustMs > 18.0;
	double PCar = C.bOwnsCar ? 0.45 : 0.0;
	double PTransit = 0.35;
	double PBike = bBadWeather ? 0.03 : 0.15;
	if (bBadWeather)
	{
		PCar *= 1.25;
		PTransit *= 1.3;
	}
	const double Sum = PCar + PTransit + PBike + 0.1;
	const double X = R.NextDouble() * Sum;
	if (X < PCar) return TravelMode::Car;
	if (X < PCar + PTransit) return TravelMode::PublicTransport;
	if (X < PCar + PTransit + PBike) return TravelMode::Bike;
	return TravelMode::Walk;
}
} // namespace

DailyPlan PlanDay(const Citizen& C, int64_t DayIndex, int32_t DayOfWeekIndex, const WeatherState& Weather)
{
	Rng R(HashCombine(C.Id * 0x51ED27ull + 7, uint64_t(DayIndex)));
	const bool bWeekend = DayOfWeekIndex >= 5;
	const bool bOutdoorOk = Weather.PrecipitationMmH < 0.3 && Weather.TemperatureC > 3.0 && Weather.WindGustMs < 17.0;
	const PlaceKind LeisurePlace = bOutdoorOk ? (R.Chance(0.5) ? PlaceKind::Park : PlaceKind::Shop) : (R.Chance(0.6) ? PlaceKind::Mall : PlaceKind::Home);
	const bool bLeisureIndoor = !(LeisurePlace == PlaceKind::Park);
	PlanBuilder B;

	switch (C.Type)
	{
	case Archetype::NightWorker:
	{
		const double Wake = R.Range(13.0, 15.0);
		B.Add(ActivityKind::Sleep, PlaceKind::Home, Wake);
		B.Add(ActivityKind::Home, PlaceKind::Home, Wake + 1.5);
		B.Add(ActivityKind::Shop, PlaceKind::Shop, Wake + 2.5);
		B.Add(ActivityKind::Eat, PlaceKind::Home, 20.5);
		if (!bWeekend)
		{
			B.Add(ActivityKind::Commute, PlaceKind::Office, 21.5, false, ChooseMode(C, R, Weather));
			B.Add(ActivityKind::Work, PlaceKind::Office, 24.0);
		}
		else
		{
			B.Add(ActivityKind::Leisure, PlaceKind::Club, 24.0);
		}
		break;
	}
	case Archetype::Retiree:
	{
		const double Wake = R.Range(6.5, 8.5);
		B.Add(ActivityKind::Sleep, PlaceKind::Home, Wake);
		B.Add(ActivityKind::Home, PlaceKind::Home, Wake + 2.0);
		B.Add(ActivityKind::Shop, PlaceKind::Shop, Wake + 3.0, true, TravelMode::Walk);
		B.Add(ActivityKind::Eat, PlaceKind::Restaurant, 13.5);
		B.Add(ActivityKind::Leisure, LeisurePlace, 16.5, bLeisureIndoor);
		B.Add(ActivityKind::Home, PlaceKind::Home, R.Range(21.5, 22.5));
		B.Add(ActivityKind::Sleep, PlaceKind::Home, 24.0);
		break;
	}
	case Archetype::Tourist:
	{
		const double Wake = R.Range(7.5, 9.5);
		B.Add(ActivityKind::Sleep, PlaceKind::Hotel, Wake);
		B.Add(ActivityKind::Eat, PlaceKind::Hotel, Wake + 1.0);
		B.Add(ActivityKind::Leisure, bOutdoorOk ? PlaceKind::Park : PlaceKind::Mall, 13.0, !bOutdoorOk);
		B.Add(ActivityKind::Eat, PlaceKind::Restaurant, 14.5);
		B.Add(ActivityKind::Shop, PlaceKind::Mall, 18.0);
		B.Add(ActivityKind::Eat, PlaceKind::Restaurant, 20.5);
		B.Add(ActivityKind::Leisure, R.Chance(0.35) ? PlaceKind::Club : PlaceKind::Hotel, 23.5);
		B.Add(ActivityKind::Sleep, PlaceKind::Hotel, 24.0);
		break;
	}
	default: // office, shop worker, student
	{
		const bool bWorks = !bWeekend || (C.Type == Archetype::ShopWorker && DayOfWeekIndex == 5);
		const double Wake = R.Range(6.0, 7.5) + (bWorks ? 0.0 : 1.5);
		B.Add(ActivityKind::Sleep, PlaceKind::Home, Wake);
		if (bWorks)
		{
			const TravelMode Mode = ChooseMode(C, R, Weather);
			const double CommuteH = Mode == TravelMode::Walk ? 0.4 : R.Range(0.3, 0.8);
			const double Start = C.Type == Archetype::ShopWorker ? R.Range(8.5, 9.5) : R.Range(8.0, 9.25);
			const double End = Start + (C.Type == Archetype::Student ? 7.0 : 8.5);
			const ActivityKind Job = C.Type == Archetype::Student ? ActivityKind::Study : ActivityKind::Work;
			const PlaceKind JobPlace = C.Type == Archetype::Student ? PlaceKind::School : (C.Type == Archetype::ShopWorker ? PlaceKind::Shop : PlaceKind::Office);
			B.Add(ActivityKind::Home, PlaceKind::Home, Start - CommuteH);
			B.Add(ActivityKind::Commute, JobPlace, Start, false, Mode);
			B.Add(Job, JobPlace, 12.25);
			B.Add(ActivityKind::Eat, PlaceKind::Restaurant, 13.0);
			B.Add(Job, JobPlace, End);
			B.Add(ActivityKind::Commute, PlaceKind::Home, End + CommuteH, false, Mode);
			if (R.Chance(0.35)) B.Add(ActivityKind::Shop, PlaceKind::Shop, End + CommuteH + 0.75);
		}
		else
		{
			B.Add(ActivityKind::Home, PlaceKind::Home, Wake + 2.0);
			B.Add(ActivityKind::Shop, R.Chance(0.5) ? PlaceKind::Mall : PlaceKind::Shop, Wake + 4.0);
			B.Add(ActivityKind::Leisure, LeisurePlace, 18.0, bLeisureIndoor);
		}
		B.Add(ActivityKind::Eat, R.Chance(0.2) ? PlaceKind::Restaurant : PlaceKind::Home, (std::max)(B.Cursor + 1.0, 19.5));
		if (C.Type == Archetype::Student && bWeekend && R.Chance(0.4)) B.Add(ActivityKind::Leisure, PlaceKind::Club, 23.75);
		B.Add(ActivityKind::Home, PlaceKind::Home, R.Range(22.0, 23.5));
		B.Add(ActivityKind::Sleep, PlaceKind::Home, 24.0);
		break;
	}
	}
	if (B.Cursor < 24.0) B.Add(ActivityKind::Sleep, PlaceKind::Home, 24.0);
	return B.Plan;
}

SimTier ChooseTier(double D, SimTier Previous, const SimTierSettings& S)
{
	const double Radii[3] = {S.FullRadiusM, S.ReducedRadiusM, S.CrowdRadiusM};
	// Without hysteresis:
	int32_t Raw = 3;
	for (int32_t I = 0; I < 3; ++I)
		if (D < Radii[I])
		{
			Raw = I;
			break;
		}
	const int32_t Prev = int32_t(Previous);
	if (Raw > Prev)
	{
		// Moving to a coarser tier: only once clearly beyond the boundary of the previous tier.
		if (Prev < 3 && D < Radii[Prev] + S.HysteresisM) return Previous;
	}
	return SimTier(Raw);
}

std::vector<SimTier> AssignTiers(const std::vector<double>& Distances, const std::vector<SimTier>& Previous, const SimTierSettings& S)
{
	const size_t N = Distances.size();
	std::vector<SimTier> Out(N, SimTier::Abstract);
	std::vector<size_t> Order(N);
	std::iota(Order.begin(), Order.end(), size_t(0));
	std::sort(Order.begin(), Order.end(), [&](size_t A, size_t B) { return Distances[A] < Distances[B]; });
	int32_t Full = 0, Reduced = 0;
	for (size_t I : Order)
	{
		SimTier T = ChooseTier(Distances[I], I < Previous.size() ? Previous[I] : SimTier::Abstract, S);
		if (T == SimTier::Full && Full >= S.MaxFull) T = SimTier::Reduced;
		if (T == SimTier::Reduced && Reduced >= S.MaxReduced) T = SimTier::Crowd;
		if (T == SimTier::Full) ++Full;
		if (T == SimTier::Reduced) ++Reduced;
		Out[I] = T;
	}
	return Out;
}
} // namespace genesis
