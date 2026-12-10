#include "Genesis/Transit.h"

namespace genesis
{
const char* TransitModeName(TransitMode M)
{
	switch (M)
	{
	case TransitMode::Rail: return "Rail";
	case TransitMode::Tram: return "Tram";
	case TransitMode::Bus: return "Bus";
	case TransitMode::Metro: return "Metro";
	}
	return "?";
}

Station MakeMunkbayCentraal()
{
	Station S;
	S.Id = "MBC";
	S.Name = "Munkbay Centraal";
	for (int32_t I = 1; I <= 30; ++I) S.Platforms.push_back({TransitMode::Rail, 1, I, "Spoor " + std::to_string(I)});
	for (int32_t I = 1; I <= 10; ++I) S.Platforms.push_back({TransitMode::Tram, 0, I, "Tram " + std::to_string(I)});
	const char* Rows = "ABC";
	for (int32_t I = 1; I <= 15; ++I)
		S.Platforms.push_back({TransitMode::Bus, 0, I, std::string("Perron ") + Rows[(I - 1) / 5] + std::to_string((I - 1) % 5 + 1)});
	for (int32_t I = 1; I <= 10; ++I) S.Platforms.push_back({TransitMode::Metro, -1, I, "Metro " + std::to_string(I)});
	return S;
}

int32_t Timetable::AddStation(const Station& S)
{
	Stations.push_back(S);
	return int32_t(Stations.size()) - 1;
}

int32_t Timetable::AddLine(const TransitLine& L)
{
	Lines.push_back(L);
	return int32_t(Lines.size()) - 1;
}

int32_t Timetable::FindStation(const std::string& Id) const
{
	for (size_t I = 0; I < Stations.size(); ++I)
		if (Stations[I].Id == Id) return int32_t(I);
	return -1;
}

double Timetable::HeadwayAt(const TransitLine& L, double Hour) const
{
	for (const HeadwayBand& B : L.Bands)
		if (Hour >= B.FromHour && Hour < B.ToHour) return B.HeadwayMin;
	return -1.0;
}

std::string Timetable::Validate() const
{
	for (const TransitLine& L : Lines)
	{
		if (L.Stops.size() < 2) return "line " + L.Id + " has fewer than 2 stops";
		for (const LineStop& S : L.Stops)
			if (FindStation(S.StationId) < 0) return "line " + L.Id + " uses unknown station " + S.StationId;
		for (const HeadwayBand& B : L.Bands)
			if (B.HeadwayMin <= 0.0 || B.ToHour <= B.FromHour) return "line " + L.Id + " has an invalid headway band";
	}
	return std::string();
}

std::string Timetable::Build()
{
	Trips.clear();
	const std::string Err = Validate();
	if (!Err.empty()) return Err;

	for (size_t Li = 0; Li < Lines.size(); ++Li)
	{
		const TransitLine& L = Lines[Li];
		const int32_t Dirs = L.bBidirectional ? 2 : 1;
		for (int32_t Dir = 0; Dir < Dirs; ++Dir)
		{
			// Each direction is offset by half a headway so terminals are not hit by both at once.
			int32_t Number = 0;
			for (const HeadwayBand& B : L.Bands)
			{
				const double Head = B.HeadwayMin * 60.0;
				double T = B.FromHour * 3600.0 + (Dir == 1 ? Head * 0.5 : 0.0);
				for (; T < B.ToHour * 3600.0; T += Head)
				{
					Trip Tr;
					Tr.LineIndex = int32_t(Li);
					Tr.Direction = Dir;
					Tr.Number = ++Number;
					double Clock = T;
					const size_t N = L.Stops.size();
					for (size_t K = 0; K < N; ++K)
					{
						const size_t Idx = Dir == 0 ? K : N - 1 - K;
						const LineStop& S = L.Stops[Idx];
						if (K > 0)
						{
							// running time of the segment between previous and this stop (stored on the later stop in list order)
							const LineStop& SegOwner = Dir == 0 ? S : L.Stops[Idx + 1];
							Clock += SegOwner.RunTimeFromPrevS;
						}
						StopEvent E;
						E.StationIndex = FindStation(S.StationId);
						if (K == 0)
						{
							E.ArrivalS = Clock - L.TerminalLayoverS;
							E.DepartureS = Clock;
						}
						else if (K == N - 1)
						{
							E.ArrivalS = Clock;
							E.DepartureS = Clock + 120.0; // alighting and clearing the platform
						}
						else
						{
							E.ArrivalS = Clock;
							E.DepartureS = Clock + S.DwellS;
							Clock += S.DwellS;
						}
						Tr.Events.push_back(E);
					}
					Trips.push_back(Tr);
				}
			}
		}
	}
	AssignPlatforms();
	return std::string();
}

void Timetable::AssignPlatforms()
{
	Unassigned = 0;
	struct Ref
	{
		int32_t TripIdx;
		int32_t EventIdx;
	};
	for (size_t Si = 0; Si < Stations.size(); ++Si)
	{
		const Station& St = Stations[Si];
		std::vector<Ref> Events;
		for (size_t Ti = 0; Ti < Trips.size(); ++Ti)
			for (size_t Ei = 0; Ei < Trips[Ti].Events.size(); ++Ei)
				if (Trips[Ti].Events[Ei].StationIndex == int32_t(Si)) Events.push_back({int32_t(Ti), int32_t(Ei)});

		if (St.Platforms.empty())
		{
			for (const Ref& R : Events) Trips[size_t(R.TripIdx)].Events[size_t(R.EventIdx)].PlatformNumber = Trips[size_t(R.TripIdx)].Direction + 1;
			continue;
		}
		std::sort(Events.begin(), Events.end(), [this](const Ref& A, const Ref& B) {
			return Trips[size_t(A.TripIdx)].Events[size_t(A.EventIdx)].ArrivalS < Trips[size_t(B.TripIdx)].Events[size_t(B.EventIdx)].ArrivalS;
		});
		std::vector<double> FreeAt(St.Platforms.size(), -1e18);
		for (const Ref& R : Events)
		{
			Trip& Tr = Trips[size_t(R.TripIdx)];
			StopEvent& E = Tr.Events[size_t(R.EventIdx)];
			const TransitLine& L = Lines[size_t(Tr.LineIndex)];
			int32_t Chosen = -1;
			auto TryNumber = [&](int32_t Number) {
				for (size_t P = 0; P < St.Platforms.size(); ++P)
					if (St.Platforms[P].Mode == L.Mode && St.Platforms[P].Number == Number && FreeAt[P] <= E.ArrivalS) return int32_t(P);
				return -1;
			};
			// Preferred platforms: by convention direction 0 uses even list positions, direction 1 odd ones.
			for (size_t K = 0; K < L.PreferredPlatforms.size() && Chosen < 0; ++K)
				if (L.PreferredPlatforms.size() < 2 || int32_t(K % 2) == Tr.Direction) Chosen = TryNumber(L.PreferredPlatforms[K]);
			for (size_t K = 0; K < L.PreferredPlatforms.size() && Chosen < 0; ++K) Chosen = TryNumber(L.PreferredPlatforms[K]);
			for (size_t P = 0; P < St.Platforms.size() && Chosen < 0; ++P)
				if (St.Platforms[P].Mode == L.Mode && FreeAt[P] <= E.ArrivalS) Chosen = int32_t(P);
			if (Chosen < 0)
			{
				++Unassigned;
				E.PlatformNumber = 0;
				continue;
			}
			E.PlatformNumber = St.Platforms[size_t(Chosen)].Number;
			FreeAt[size_t(Chosen)] = E.DepartureS + PlatformBufferS;
		}
	}
}

std::vector<Departure> Timetable::NextDepartures(const std::string& StationId, double FromS, size_t MaxCount) const
{
	std::vector<Departure> Out;
	const int32_t Si = FindStation(StationId);
	if (Si < 0) return Out;
	const Station& St = Stations[size_t(Si)];
	for (size_t Ti = 0; Ti < Trips.size(); ++Ti)
	{
		const Trip& Tr = Trips[Ti];
		for (size_t Ei = 0; Ei + 1 < Tr.Events.size(); ++Ei) // the final stop has no departure
		{
			const StopEvent& E = Tr.Events[Ei];
			if (E.StationIndex != Si || E.DepartureS < FromS) continue;
			const TransitLine& L = Lines[size_t(Tr.LineIndex)];
			Departure D;
			D.LineId = L.Id;
			D.Destination = Stations[size_t(Tr.Events.back().StationIndex)].Name;
			D.DepartureS = E.DepartureS;
			D.PlatformNumber = E.PlatformNumber;
			D.TripIndex = int32_t(Ti);
			for (const Platform& P : St.Platforms)
				if (P.Mode == L.Mode && P.Number == E.PlatformNumber) D.PlatformLabel = P.Label;
			if (D.PlatformLabel.empty()) D.PlatformLabel = std::to_string(E.PlatformNumber);
			Out.push_back(D);
		}
	}
	std::sort(Out.begin(), Out.end(), [](const Departure& A, const Departure& B) { return A.DepartureS < B.DepartureS; });
	if (Out.size() > MaxCount) Out.resize(MaxCount);
	return Out;
}

TripPosition Timetable::GetTripPosition(int32_t TripIndex, double TimeS) const
{
	TripPosition P;
	if (TripIndex < 0 || size_t(TripIndex) >= Trips.size()) return P;
	const Trip& Tr = Trips[size_t(TripIndex)];
	if (Tr.Events.empty() || TimeS < Tr.Events.front().ArrivalS || TimeS > Tr.Events.back().DepartureS) return P;
	P.bInService = true;
	for (size_t I = 0; I < Tr.Events.size(); ++I)
	{
		const StopEvent& E = Tr.Events[I];
		if (TimeS >= E.ArrivalS && TimeS <= E.DepartureS)
		{
			P.bAtStop = true;
			P.EventIndex = int32_t(I);
			return P;
		}
		if (I + 1 < Tr.Events.size() && TimeS > E.DepartureS && TimeS < Tr.Events[I + 1].ArrivalS)
		{
			P.EventIndex = int32_t(I);
			P.SegmentFraction = (TimeS - E.DepartureS) / (Tr.Events[I + 1].ArrivalS - E.DepartureS);
			return P;
		}
	}
	return P;
}

int32_t Timetable::FindTripAtPlatform(const std::string& StationId, TransitMode Mode, int32_t PlatformNumber, double TimeS) const
{
	const int32_t Si = FindStation(StationId);
	for (size_t Ti = 0; Ti < Trips.size(); ++Ti)
	{
		const Trip& Tr = Trips[Ti];
		if (Lines[size_t(Tr.LineIndex)].Mode != Mode) continue;
		for (const StopEvent& E : Tr.Events)
			if (E.StationIndex == Si && E.PlatformNumber == PlatformNumber && TimeS >= E.ArrivalS && TimeS <= E.DepartureS) return int32_t(Ti);
	}
	return -1;
}

namespace
{
TransitLine MakeLine(const char* Id, const char* Name, TransitMode Mode, std::vector<LineStop> Stops, std::vector<HeadwayBand> Bands,
	std::vector<int32_t> Preferred, bool bCanon, double Layover)
{
	TransitLine L;
	L.Id = Id;
	L.Name = Name;
	L.Mode = Mode;
	L.Stops = std::move(Stops);
	L.Bands = std::move(Bands);
	L.PreferredPlatforms = std::move(Preferred);
	L.bCanon = bCanon;
	L.TerminalLayoverS = Layover;
	return L;
}
} // namespace

void BuildMunkbayNetwork(Timetable& Out)
{
	Out.AddStation(MakeMunkbayCentraal());
	const char* Halts[][2] = {
		{"MWE", "West Munkbay"}, {"MHB", "Munkbay Harbour"}, {"MUN", "Munkbay University"}, {"MCP", "Munkbay Central Park"},
		{"MOT", "Munkbay Old Town"}, {"MES", "Eastside"}, {"MEP", "Eastport Central"}, {"MAP", "Munkbay Airport"},
		{"EHV", "Easthaven"}, {"SBY", "Southbay"}, {"RSD", "Riverside"}, {"VIR", "Viridonia"}, {"WPT", "Westport"},
		{"FRA", "Frankfurt (Noordzeetunnel)"}, {"AMS", "Amsterdam Centraal (Noordzeetunnel)"},
		{"MNO", "Munkbay-Noord"}, {"MZU", "Munkbay-Zuid"}, {"MWS", "Munkbay-West"}, {"MOO", "Munkbay-Oost"}, {"FOR", "Forum"},
		{"UNP", "Universiteitsplein"}, {"EXP", "Expo Munkbay"}, {"BRS", "Beurs"}, {"MBW", "Marina Boulevard"}, {"HSP", "Ziekenhuis"},
		{"KBV", "Kustboulevard"}, {"GML", "Grand Mall"}, {"STD", "Stadion"}, {"IND", "Industriepark"}};
	for (const auto& H : Halts) Out.AddStation({H[0], H[1], {}});

	const std::vector<HeadwayBand> Day15 = {{6.5, 23.0, 15.0}};
	const std::vector<HeadwayBand> S1Bands = {{5.0, 24.0, 15.0}};
	const std::vector<HeadwayBand> Hourly = {{6.0, 22.0, 60.0}};
	const std::vector<HeadwayBand> HalfHour = {{5.5, 23.5, 30.0}};
	const std::vector<HeadwayBand> Metro10 = {{5.5, 24.0, 10.0}};
	const std::vector<HeadwayBand> Tram10 = {{6.0, 23.5, 10.0}};
	const std::vector<HeadwayBand> Bus = {{6.0, 9.0, 7.5}, {9.0, 16.0, 12.0}, {16.0, 19.0, 7.5}, {19.0, 23.5, 20.0}};

	// Rail (deck +1, 30 tracks). Canon: track 1 ICE Frankfurt, 2 AX1 Airport Express, 3 ICE Amsterdam, 5 S1.
	Out.AddLine(MakeLine("ICE-F", "ICE Munkbay - Frankfurt", TransitMode::Rail, {{"MBC", 0, 0}, {"MEP", 420, 60}, {"FRA", 5400, 0}}, Hourly, {1}, true, 900));
	Out.AddLine(MakeLine("AX1", "AX1 Airport Express", TransitMode::Rail, {{"MBC", 0, 0}, {"MAP", 540, 0}}, {{5.0, 24.0, 15.0}}, {2}, true, 360));
	Out.AddLine(MakeLine("ICE-A", "ICE Munkbay - Amsterdam", TransitMode::Rail, {{"MBC", 0, 0}, {"MEP", 420, 60}, {"AMS", 6000, 0}}, Hourly, {3}, true, 900));
	Out.AddLine(MakeLine("IC1", "IC1 Oostkustlijn", TransitMode::Rail, {{"EHV", 0, 0}, {"MEP", 900, 60}, {"MBC", 420, 180}, {"MZU", 360, 60}, {"SBY", 1500, 0}},
		HalfHour, {4, 7}, true, 600));
	Out.AddLine(MakeLine("S1", "S1 Munkbay S-Bahn", TransitMode::Rail,
		{{"MWE", 0, 0}, {"MHB", 180, 40}, {"MUN", 150, 40}, {"MCP", 150, 40}, {"MBC", 180, 90}, {"MOT", 150, 40}, {"MES", 180, 40}, {"MEP", 180, 0}}, S1Bands,
		{5, 8}, true, 300));
	Out.AddLine(MakeLine("IC2", "IC2 Viridonia Express", TransitMode::Rail, {{"MBC", 0, 0}, {"RSD", 1200, 90}, {"VIR", 1500, 90}, {"WPT", 2700, 0}}, HalfHour,
		{6}, true, 900));

	// Metro (level -1, 10 platforms; two per line, one per direction).
	Out.AddLine(MakeLine("M1", "M1 Noord-Zuid", TransitMode::Metro, {{"MNO", 0, 0}, {"FOR", 90, 25}, {"MBC", 90, 40}, {"BRS", 90, 25}, {"MZU", 120, 25}, {"MAP", 300, 0}},
		Day15, {1, 2}, true, 240));
	Out.AddLine(MakeLine("M2", "M2 West-Oost", TransitMode::Metro, {{"MWS", 0, 0}, {"UNP", 120, 25}, {"MBC", 120, 40}, {"MOO", 150, 25}, {"EXP", 180, 0}}, Day15, {3, 4},
		true, 240));
	Out.AddLine(MakeLine("M3", "M3 Ringlijn", TransitMode::Metro, {{"FOR", 0, 0}, {"MBC", 100, 40}, {"HSP", 120, 25}, {"STD", 150, 25}, {"UNP", 180, 0}}, Day15, {5, 6},
		true, 240));
	Out.AddLine(MakeLine("M5", "M5 Binnenstad", TransitMode::Metro, {{"MOT", 0, 0}, {"MBC", 90, 40}, {"BRS", 90, 25}, {"MHB", 150, 0}}, Metro10, {7, 8}, false, 240));
	Out.AddLine(MakeLine("M6", "M6 Express", TransitMode::Metro, {{"MBC", 0, 0}, {"EXP", 300, 25}, {"MAP", 360, 0}}, Metro10, {9, 10}, false, 240));

	// Tram (street level, 10 tracks).
	Out.AddLine(MakeLine("T1", "T1 Kustboulevard", TransitMode::Tram, {{"MBW", 0, 0}, {"KBV", 240, 20}, {"MBC", 300, 40}, {"MOT", 240, 20}, {"MUN", 300, 0}}, Day15,
		{1, 2}, true, 300));
	Out.AddLine(MakeLine("T2", "T2 Grand Mall", TransitMode::Tram, {{"MBC", 0, 0}, {"GML", 360, 20}, {"STD", 300, 0}}, Tram10, {3, 4}, true, 300));
	Out.AddLine(MakeLine("T3", "T3 Haven", TransitMode::Tram, {{"MBC", 0, 0}, {"MHB", 420, 20}, {"IND", 360, 0}}, Tram10, {5, 6}, true, 300));
	Out.AddLine(MakeLine("T4", "T4 Ziekenhuis", TransitMode::Tram, {{"MBC", 0, 0}, {"HSP", 300, 20}, {"MNO", 360, 0}}, Tram10, {7, 8}, true, 300));

	// Buses (street level, 15 bays).
	const char* BusLines[][3] = {{"B1", "B1 Oude Stad", "MOT"}, {"B2", "B2 Universiteit", "MUN"}, {"B3", "B3 Kustboulevard", "KBV"}, {"B4", "B4 Stadion", "STD"},
		{"B5", "B5 Industriepark", "IND"}, {"X10", "X10 Snelbus Airport", "MAP"}, {"X20", "X20 Snelbus Riverside", "RSD"}};
	int32_t Bay = 1;
	for (const auto& B : BusLines)
	{
		Out.AddLine(MakeLine(B[0], B[1], TransitMode::Bus, {{"MBC", 0, 0}, {B[2], 900, 0}}, Bus, {Bay, Bay + 1}, false, 240));
		Bay += 2;
	}
}
} // namespace genesis
