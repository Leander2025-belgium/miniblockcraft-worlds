#include "Genesis/TrafficSignal.h"

namespace genesis
{
namespace
{
// Movements are modelled as chords on a circle around the junction. Going clockwise from
// north, each leg contributes its entry point then its exit point (right-hand traffic):
// N_in=0, N_out=1, E_in=2, E_out=3, S_in=4, S_out=5, W_in=6, W_out=7.
int32_t EntryPoint(Leg L) { return 2 * int32_t(L); }
int32_t ExitPoint(Leg L) { return 2 * int32_t(L) + 1; }

bool StrictlyBetween(int32_t P, int32_t A, int32_t B)
{
	const int32_t Span = (B - A + 8) % 8;
	const int32_t Off = (P - A + 8) % 8;
	return Off > 0 && Off < Span;
}

Leg Opposite(Leg L) { return Leg((int32_t(L) + 2) % 4); }
} // namespace

int32_t Intersection::AddGroup(const SignalGroup& G)
{
	Groups.push_back(G);
	return int32_t(Groups.size()) - 1;
}

ConflictLevel Intersection::Conflict(int32_t A, int32_t B) const
{
	if (A == B) return ConflictLevel::None;
	const SignalGroup& Ga = Groups[size_t(A)];
	const SignalGroup& Gb = Groups[size_t(B)];

	if (Ga.Kind == MovementKind::Pedestrian && Gb.Kind == MovementKind::Pedestrian) return ConflictLevel::None;
	if (Ga.Kind == MovementKind::Pedestrian || Gb.Kind == MovementKind::Pedestrian)
	{
		const SignalGroup& Ped = Ga.Kind == MovementKind::Pedestrian ? Ga : Gb;
		const SignalGroup& Veh = Ga.Kind == MovementKind::Pedestrian ? Gb : Ga;
		if (Veh.From == Ped.From) return ConflictLevel::Hard;  // vehicle drives over the crossing it waits at
		if (Veh.To == Ped.From)
		{
			const bool bStraight = Veh.To == Opposite(Veh.From);
			return bStraight ? ConflictLevel::Hard : ConflictLevel::Permissive; // turning traffic yields
		}
		return ConflictLevel::None;
	}

	if (Ga.From == Gb.From && Ga.To == Gb.To) return ConflictLevel::None;
	if (Ga.To == Gb.To) return ConflictLevel::Hard;   // merging into the same exit
	if (Ga.From == Gb.From) return ConflictLevel::None; // diverging from the same approach

	const int32_t A0 = EntryPoint(Ga.From), A1 = ExitPoint(Ga.To);
	const int32_t B0 = EntryPoint(Gb.From), B1 = ExitPoint(Gb.To);
	const bool bCross = StrictlyBetween(B0, A0, A1) != StrictlyBetween(B1, A0, A1);
	return bCross ? ConflictLevel::Hard : ConflictLevel::None;
}

Intersection Intersection::MakeFourWay()
{
	Intersection X;
	const char* Names[4] = {"N", "E", "S", "W"};
	for (int32_t L = 0; L < 4; ++L) // straight
		X.AddGroup({std::string(Names[L]) + "_straight", MovementKind::Vehicle, Leg(L), Opposite(Leg(L))});
	for (int32_t L = 0; L < 4; ++L) // right turn: in right-hand traffic, from N turning right goes W
		X.AddGroup({std::string(Names[L]) + "_right", MovementKind::Vehicle, Leg(L), Leg((L + 3) % 4)});
	for (int32_t L = 0; L < 4; ++L) // left turn
		X.AddGroup({std::string(Names[L]) + "_left", MovementKind::Vehicle, Leg(L), Leg((L + 1) % 4)});
	for (int32_t L = 0; L < 4; ++L) // pedestrian crossing over leg L
		X.AddGroup({std::string("ped_") + Names[L], MovementKind::Pedestrian, Leg(L), Leg(L)});
	return X;
}

std::vector<SignalPhase> SignalController::DefaultFourWayPlan()
{
	// Group indices from MakeFourWay: straight 0..3, right 4..7, left 8..11, ped 12..15 (N,E,S,W).
	std::vector<SignalPhase> P;
	P.push_back({{0, 2, 4, 6, 13, 15}, 10.0, 35.0}); // N-S through + right, pedestrians over E and W legs
	P.push_back({{8, 10}, 5.0, 15.0});               // N-S protected left
	P.push_back({{1, 3, 5, 7, 12, 14}, 10.0, 35.0}); // E-W through + right, pedestrians over N and S legs
	P.push_back({{9, 11}, 5.0, 15.0});               // E-W protected left
	return P;
}

SignalController::SignalController(const Intersection& InIntersection, std::vector<SignalPhase> InPhases)
	: Junction(InIntersection), Phases(std::move(InPhases)), Demand(InIntersection.GetGroups().size(), false)
{
	NextPhase = Phases.size() > 1 ? 1 : 0;
}

std::string SignalController::Validate() const
{
	if (Phases.empty()) return "no phases";
	if (AmberS < 3.0) return "amber shorter than 3 s";
	if (AllRedS < 1.0) return "all-red clearance shorter than 1 s";
	const int32_t N = int32_t(Junction.GetGroups().size());
	std::vector<bool> Served(size_t(N), false);
	for (size_t P = 0; P < Phases.size(); ++P)
	{
		const SignalPhase& Ph = Phases[P];
		if (Ph.MinGreenS <= 0.0 || Ph.MaxGreenS < Ph.MinGreenS) return "phase " + std::to_string(P) + ": bad green times";
		for (size_t I = 0; I < Ph.Groups.size(); ++I)
		{
			const int32_t A = Ph.Groups[I];
			if (A < 0 || A >= N) return "phase " + std::to_string(P) + ": unknown group";
			Served[size_t(A)] = true;
			for (size_t J = I + 1; J < Ph.Groups.size(); ++J)
			{
				const int32_t B = Ph.Groups[J];
				if (Junction.Conflict(A, B) == ConflictLevel::Hard)
					return "phase " + std::to_string(P) + ": conflict " + Junction.GetGroups()[size_t(A)].Name + " x " +
						Junction.GetGroups()[size_t(B)].Name;
			}
		}
	}
	for (int32_t G = 0; G < N; ++G)
		if (!Served[size_t(G)]) return "group never green: " + Junction.GetGroups()[size_t(G)].Name;
	return std::string();
}

void SignalController::SetDemand(int32_t Group, bool bWaiting)
{
	if (Group >= 0 && size_t(Group) < Demand.size()) Demand[size_t(Group)] = bWaiting;
}

bool SignalController::InPhase(int32_t P, int32_t Group) const
{
	for (int32_t G : Phases[size_t(P)].Groups)
		if (G == Group) return true;
	return false;
}

bool SignalController::PhaseHasDemand(int32_t P) const
{
	for (int32_t G : Phases[size_t(P)].Groups)
		if (Demand[size_t(G)]) return true;
	return false;
}

int32_t SignalController::PickNextPhase() const
{
	const int32_t Count = int32_t(Phases.size());
	if (!bActuated) return (Phase + 1) % Count;
	for (int32_t Step = 1; Step <= Count; ++Step)
	{
		const int32_t Candidate = (Phase + Step) % Count;
		if (Candidate != Phase && PhaseHasDemand(Candidate)) return Candidate;
	}
	return Phase; // nobody else waiting: rest in green
}

void SignalController::Tick(double DeltaS)
{
	if (Phases.empty() || DeltaS <= 0.0) return;
	StageTime += DeltaS;
	const SignalPhase& Ph = Phases[size_t(Phase)];
	switch (CurrentStage)
	{
	case Stage::Green:
	{
		bool bEnd = false;
		if (!bActuated) bEnd = StageTime >= Ph.MaxGreenS;
		else if (StageTime >= Ph.MinGreenS)
		{
			const int32_t Candidate = PickNextPhase();
			const bool bOthersWaiting = Candidate != Phase;
			bEnd = bOthersWaiting && (!PhaseHasDemand(Phase) || StageTime >= Ph.MaxGreenS);
		}
		if (bEnd)
		{
			NextPhase = PickNextPhase();
			if (NextPhase == Phase) break;
			CurrentStage = Stage::Amber;
			StageTime = 0.0;
		}
		break;
	}
	case Stage::Amber:
		if (StageTime >= AmberS)
		{
			CurrentStage = Stage::AllRed;
			StageTime = 0.0;
		}
		break;
	case Stage::AllRed:
		if (StageTime >= AllRedS)
		{
			Phase = NextPhase;
			CurrentStage = Stage::Green;
			StageTime = 0.0;
		}
		break;
	}
}

SignalAspect SignalController::GetAspect(int32_t Group) const
{
	const bool bNow = InPhase(Phase, Group);
	switch (CurrentStage)
	{
	case Stage::Green: return bNow ? SignalAspect::Green : SignalAspect::Red;
	case Stage::Amber:
		if (bNow && InPhase(NextPhase, Group)) return SignalAspect::Green;
		return bNow ? SignalAspect::Amber : SignalAspect::Red;
	case Stage::AllRed: return (bNow && InPhase(NextPhase, Group)) ? SignalAspect::Green : SignalAspect::Red;
	}
	return SignalAspect::Red;
}
} // namespace genesis
