// Traffic signal controller with a geometric conflict model and safety validation.
// Right-hand traffic (GreenIsland drives on the right).
#pragma once

#include "Genesis/Common.h"
#include <string>
#include <vector>

namespace genesis
{
enum class Leg : uint8_t { North = 0, East = 1, South = 2, West = 3 };

enum class MovementKind : uint8_t { Vehicle, Pedestrian };

struct SignalGroup
{
	std::string Name;
	MovementKind Kind = MovementKind::Vehicle;
	Leg From = Leg::North; // vehicles: approach leg; pedestrians: crossed leg
	Leg To = Leg::South;   // vehicles only
};

enum class ConflictLevel : uint8_t
{
	None,
	Permissive, // allowed together, the turning vehicle yields (e.g. right turn vs parallel pedestrians)
	Hard        // never green together
};

enum class SignalAspect : uint8_t { Red, Amber, Green };

struct SignalPhase
{
	std::vector<int32_t> Groups;
	double MinGreenS = 8.0;
	double MaxGreenS = 30.0;
};

class Intersection
{
public:
	int32_t AddGroup(const SignalGroup& G);
	const std::vector<SignalGroup>& GetGroups() const { return Groups; }
	ConflictLevel Conflict(int32_t A, int32_t B) const;

	// Standard 4-leg intersection: 4 straight+right groups, 4 protected left groups, 4 pedestrian crossings.
	static Intersection MakeFourWay();

private:
	std::vector<SignalGroup> Groups;
};

class SignalController
{
public:
	SignalController(const Intersection& InIntersection, std::vector<SignalPhase> InPhases);

	// Returns an empty string when the plan is safe, otherwise a description of the first problem.
	std::string Validate() const;

	void SetActuated(bool bOn) { bActuated = bOn; }
	// Detector input: does a vehicle/pedestrian wait for this group?
	void SetDemand(int32_t Group, bool bWaiting);

	void Tick(double DeltaS);
	SignalAspect GetAspect(int32_t Group) const;
	int32_t GetCurrentPhase() const { return Phase; }
	double GetAmberS() const { return AmberS; }
	double GetAllRedS() const { return AllRedS; }

	static std::vector<SignalPhase> DefaultFourWayPlan();

private:
	enum class Stage : uint8_t { Green, Amber, AllRed };
	bool PhaseHasDemand(int32_t P) const;
	bool InPhase(int32_t P, int32_t Group) const;
	int32_t PickNextPhase() const;

	Intersection Junction;
	std::vector<SignalPhase> Phases;
	std::vector<bool> Demand;
	int32_t Phase = 0;
	int32_t NextPhase = 1;
	Stage CurrentStage = Stage::Green;
	double StageTime = 0.0;
	double AmberS = 3.0;
	double AllRedS = 2.0;
	bool bActuated = false;
};
} // namespace genesis
