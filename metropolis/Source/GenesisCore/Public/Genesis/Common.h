// METROPOLIS: BEYOND LIMITS — GenesisCore
// Engine-independent kernel. Builds as an Unreal module and standalone (CMake),
// so the rules of Unreal apply here as well: no exceptions, no RTTI,
// no variable shadowing, no macros named like Unreal symbols (PI, check, ...).
#pragma once

#include <cstdint>
#include <cmath>
#include <algorithm>

namespace genesis
{
constexpr double kPi = 3.14159265358979323846;
constexpr double kTwoPi = 2.0 * kPi;

inline double DegToRad(double Deg) { return Deg * (kPi / 180.0); }
inline double RadToDeg(double Rad) { return Rad * (180.0 / kPi); }
inline double Clamp(double V, double Lo, double Hi) { return (std::min)((std::max)(V, Lo), Hi); }
inline double Clamp01(double V) { return Clamp(V, 0.0, 1.0); }
inline double Lerp(double A, double B, double T) { return A + (B - A) * T; }
inline double SmoothStep(double E0, double E1, double X)
{
	const double T = Clamp01((X - E0) / (E1 - E0));
	return T * T * (3.0 - 2.0 * T);
}
// Exponential approach of Current to Target with time constant Tau (seconds).
inline double Approach(double Current, double Target, double Dt, double Tau)
{
	if (Tau <= 0.0) return Target;
	return Target + (Current - Target) * std::exp(-Dt / Tau);
}
inline double WrapDegrees(double D)
{
	D = std::fmod(D, 360.0);
	return D < 0.0 ? D + 360.0 : D;
}

// Small deterministic RNG (SplitMix64). Same seed => same world on every platform.
class Rng
{
public:
	explicit Rng(uint64_t Seed = 0x9E3779B97F4A7C15ull) : State(Seed) {}
	uint64_t NextU64()
	{
		uint64_t Z = (State += 0x9E3779B97F4A7C15ull);
		Z = (Z ^ (Z >> 30)) * 0xBF58476D1CE4E5B9ull;
		Z = (Z ^ (Z >> 27)) * 0x94D049BB133111EBull;
		return Z ^ (Z >> 31);
	}
	// [0, 1)
	double NextDouble() { return double(NextU64() >> 11) * (1.0 / 9007199254740992.0); }
	double Range(double Lo, double Hi) { return Lo + (Hi - Lo) * NextDouble(); }
	// [Lo, Hi] inclusive
	int32_t RangeInt(int32_t Lo, int32_t Hi)
	{
		const uint64_t Span = uint64_t(int64_t(Hi) - int64_t(Lo) + 1);
		return int32_t(int64_t(Lo) + int64_t(NextU64() % Span));
	}
	bool Chance(double P) { return NextDouble() < P; }
	uint64_t GetState() const { return State; }
	void SetState(uint64_t S) { State = S; }

private:
	uint64_t State;
};

// Mixes several values into one well-distributed seed.
inline uint64_t HashCombine(uint64_t A, uint64_t B)
{
	Rng R(A ^ (B + 0x9E3779B97F4A7C15ull + (A << 6) + (A >> 2)));
	return R.NextU64();
}
} // namespace genesis
