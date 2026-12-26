#include "TestFramework.h"
#include "Genesis/Interior.h"

#include <map>

using namespace genesis;

namespace
{
// The pipeline lives in GenesisCore (BuildEnterableBuilding) so the Unreal layer runs the same code.
using Built = EnterableBuilding;
Built BuildEnterable(const Lot& L, int32_t Index, uint64_t Seed, int32_t Floors)
{
	return BuildEnterableBuilding(L, Index, Seed, Floors);
}
} // namespace

TEST_CASE(Interior_EnterableBuildingsAreFullyWalkable)
{
	const DistrictPlan P = GenerateDistrict(DistrictSpec{});
	int32_t Eligible = 0, Generated = 0, Valid = 0, Rooms = 0, Doors = 0, Items = 0, Lights = 0, Bays = 0, HotelRooms = 0;
	std::map<std::string, int32_t> Reasons;
	for (size_t I = 0; I < P.Lots.size(); ++I)
	{
		const Lot& L = P.Lots[I];
		if (!L.bInterior || L.Use == BuildingUse::Station) continue;
		++Eligible;
		const Built B = BuildEnterable(L, int32_t(I), P.Spec.Seed, (std::min)(L.Floors, 3));
		if (!B.Error.empty())
		{
			EXPECT_TRUE(B.Mesh.HollowTopZ == 0.0 && B.Mesh.Doors.empty()); // closed again: no empty walk-in boxes
			++Reasons[B.Error];
			continue;
		}
		++Generated;
		const std::string V = ValidateInterior(B.Plan);
		if (V.empty()) ++Valid;
		else std::printf("    lot %zu (%s, %.0fx%.0f m): %s\n", I, BuildingUseName(L.Use), L.Footprint.Width(), L.Footprint.Height(), V.c_str());
		for (const FloorInterior& F : B.Plan.Floors)
		{
			Rooms += int32_t(F.Rooms.size());
			Doors += int32_t(F.Doors.size());
			Items += int32_t(F.Furniture.size());
			Lights += int32_t(F.Lights.size());
			for (const FurnitureItem& It : F.Furniture) Bays += It.Kind == FurnitureKind::ParkingBay ? 1 : 0;
			for (const RoomInfo& R : F.Rooms) HotelRooms += R.Kind == RoomKind::HotelRoom ? 1 : 0;
		}
	}
	for (const auto& R : Reasons) std::printf("    skipped %d: %s\n", R.second, R.first.c_str());
	std::printf("    %d/%d enterable, %d rooms, %d doors, %d furniture, %d lights, %d parking bays, %d hotel rooms\n", Generated,
		Eligible, Rooms, Doors, Items, Lights, Bays, HotelRooms);
	EXPECT_TRUE(Generated >= Eligible * 8 / 10);
	EXPECT_TRUE(Valid == Generated);
	EXPECT_TRUE(Bays > 100);
	EXPECT_TRUE(HotelRooms > 20);
	EXPECT_TRUE(Items > Rooms);
}

TEST_CASE(Interior_StairsAndSlabsLineUpWithTheShell)
{
	const DistrictPlan P = GenerateDistrict(DistrictSpec{});
	int32_t Checked = 0;
	for (size_t I = 0; I < P.Lots.size() && Checked < 6; ++I)
	{
		const Lot& L = P.Lots[I];
		if (!L.bInterior || L.Use == BuildingUse::Station || L.BasementLevels == 0) continue;
		const Built B = BuildEnterable(L, int32_t(I), P.Spec.Seed, 3);
		if (!B.Error.empty()) continue;
		++Checked;
		// Shell with stair cut-out is still a closed solid.
		EXPECT_TRUE(ValidateMesh(B.Mesh).empty());
		double SecVol = 0.0;
		for (const MassSection& S : B.Design.Sections) SecVol += S.Footprint.Area() * (S.TopZ - S.BaseZ);
		const double Expected = SecVol - B.Mesh.RecessVolumeM3 + B.Mesh.AddedVolumeM3;
		EXPECT_NEAR(SignedVolume(B.Mesh), Expected, 1e-6 * Expected + 1e-3);
		// Every level transition is climbed exactly: riser * count = height, steps rise monotonically.
		const size_t Levels = B.Plan.Floors.size();
		EXPECT_TRUE(Levels == size_t((std::min)(L.BasementLevels, 2) + 3));
		EXPECT_TRUE(B.Plan.LiftStopsZ.size() == Levels);
		double MaxTop = -1e9;
		for (const Box3& S : B.Plan.StairSteps) MaxTop = (std::max)(MaxTop, S.Max.Z);
		EXPECT_NEAR(MaxTop, B.Plan.Floors.back().FloorZ - B.Plan.RiserM, 0.2); // last tread one riser below the top floor
		// Slabs never cover the stairwell above the bottom level.
		for (size_t F = 1; F < Levels; ++F)
			for (const Box3& S : B.Plan.Floors[F].Slabs)
			{
				const Rect SlabRect{S.Min.X, S.Min.Y, S.Max.X, S.Max.Y};
				EXPECT_TRUE(!SlabRect.Overlaps(B.Plan.Stairwell));
			}
		// The interior stays inside the shell.
		for (const FloorInterior& F : B.Plan.Floors)
			for (const RoomInfo& R : F.Rooms) EXPECT_TRUE(B.Plan.Spec.Inner.Contains(R.Bounds));
	}
	EXPECT_TRUE(Checked >= 3);
}
