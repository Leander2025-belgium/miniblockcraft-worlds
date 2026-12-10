// Conversions between GenesisCore (std) and Unreal types, plus the world convention.
//
// World convention (documented in Docs/01-technisch-plan.md):
//   1 Unreal unit = 1 cm, +X = north, +Y = east, +Z = up. Yaw 0 = north, 90 = east,
//   which matches compass azimuth. District plans use metres with X = east, Y = north.
#pragma once

#include "CoreMinimal.h"
#include <string>

namespace GenesisConv
{
inline FString ToF(const std::string& S) { return FString(UTF8_TO_TCHAR(S.c_str())); }
inline std::string ToStd(const FString& S) { return std::string(TCHAR_TO_UTF8(*S)); }

// District metres (X east, Y north) -> Unreal centimetres (X north, Y east).
inline FVector DistrictToWorld(double EastM, double NorthM, double UpM, const FVector& Origin)
{
	return Origin + FVector(NorthM * 100.0, EastM * 100.0, UpM * 100.0);
}
} // namespace GenesisConv
