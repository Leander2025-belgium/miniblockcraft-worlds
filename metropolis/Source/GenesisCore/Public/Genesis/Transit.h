// Public transport: stations with platforms on several levels, lines with time-banded
// headways, a generated service-day timetable, conflict-free platform allocation,
// departure boards and vehicle positions for in-world trains, trams, metros and buses.
#pragma once

#include "Genesis/Common.h"
#include <string>
#include <vector>

namespace genesis
{
enum class TransitMode : uint8_t { Rail, Tram, Bus, Metro };
const char* TransitModeName(TransitMode M);

struct Platform
{
	TransitMode Mode = TransitMode::Rail;
	int32_t Level = 0;   // +1 rail deck, 0 street level, -1 metro
	int32_t Number = 1;  // unique per mode within a station
	std::string Label;   // shown on boards, e.g. "Spoor 12", "Tram 3", "Perron B7", "Metro 2"
};

struct Station
{
	std::string Id;
	std::string Name;
	std::vector<Platform> Platforms; // empty = simple halt (platform 1 per direction)
};

// The central hub required by the design: +1: 30 rail tracks, 0: 10 tram tracks and 15 bus bays, -1: 10 metro platforms.
Station MakeMunkbayCentraal();

struct LineStop
{
	std::string StationId;
	double RunTimeFromPrevS = 0.0; // running time from the previous stop
	double DwellS = 30.0;
};

struct HeadwayBand
{
	double FromHour = 6.0;
	double ToHour = 23.0;
	double HeadwayMin = 15.0;
};

struct TransitLine
{
	std::string Id;
	std::string Name;
	TransitMode Mode = TransitMode::Rail;
	std::vector<LineStop> Stops;
	std::vector<HeadwayBand> Bands;
	bool bBidirectional = true;
	double TerminalLayoverS = 300.0;
	std::vector<int32_t> PreferredPlatforms; // at stations with platform lists, tried first (by Number)
	bool bCanon = false;                     // fixed by the designer (see greenisland-canon.md)
};

struct StopEvent
{
	int32_t StationIndex = -1;
	double ArrivalS = 0.0;   // seconds after service-day midnight
	double DepartureS = 0.0;
	int32_t PlatformNumber = 0; // 0 = not assigned / simple halt
};

struct Trip
{
	int32_t LineIndex = -1;
	int32_t Direction = 0; // 0 = as listed, 1 = reverse
	int32_t Number = 0;
	std::vector<StopEvent> Events;
};

struct Departure
{
	std::string LineId;
	std::string Destination;
	double DepartureS = 0.0;
	int32_t PlatformNumber = 0;
	std::string PlatformLabel;
	int32_t TripIndex = -1;
};

struct TripPosition
{
	bool bInService = false;
	bool bAtStop = false;
	int32_t EventIndex = 0;  // at stop: this stop; moving: segment starts at this stop
	double SegmentFraction = 0.0;
};

class Timetable
{
public:
	int32_t AddStation(const Station& S);
	int32_t AddLine(const TransitLine& L);
	int32_t FindStation(const std::string& Id) const;
	const std::vector<Station>& GetStations() const { return Stations; }
	const std::vector<TransitLine>& GetLines() const { return Lines; }
	const std::vector<Trip>& GetTrips() const { return Trips; }

	// Generates all trips of one service day and assigns platforms. Returns "" on success.
	std::string Build();
	int32_t GetUnassignedCount() const { return Unassigned; }
	// Minimum gap kept between two vehicles on the same platform (seconds).
	void SetPlatformBuffer(double S) { PlatformBufferS = S; }

	std::vector<Departure> NextDepartures(const std::string& StationId, double FromS, size_t MaxCount) const;
	TripPosition GetTripPosition(int32_t TripIndex, double TimeS) const;
	// The trip whose vehicle stands at the given platform at TimeS (player boarding), or -1.
	int32_t FindTripAtPlatform(const std::string& StationId, TransitMode Mode, int32_t PlatformNumber, double TimeS) const;

private:
	double HeadwayAt(const TransitLine& L, double Hour) const;
	void AssignPlatforms();
	std::string Validate() const;

	std::vector<Station> Stations;
	std::vector<TransitLine> Lines;
	std::vector<Trip> Trips;
	int32_t Unassigned = 0;
	double PlatformBufferS = 60.0;
};

// Phase-1 network around Munkbay Centraal (canon lines marked bCanon).
void BuildMunkbayNetwork(Timetable& Out);
} // namespace genesis
