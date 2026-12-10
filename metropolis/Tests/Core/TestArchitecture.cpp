#include "TestFramework.h"
#include "Genesis/Architecture.h"

#include <set>

using namespace genesis;

namespace
{
double VolumeAbout(const BuildingMesh& M, const Vec3& O)
{
	double V = 0.0;
	for (const MeshSection& S : M.Sections)
		for (size_t I = 0; I + 2 < S.Indices.size(); I += 3)
			V += Dot(S.Positions[S.Indices[I]] - O, Cross(S.Positions[S.Indices[I + 1]] - O, S.Positions[S.Indices[I + 2]] - O));
	return V / 6.0;
}

double SectionVolume(const BuildingDesign& D)
{
	double V = 0.0;
	for (const MassSection& S : D.Sections) V += S.Footprint.Area() * (S.TopZ - S.BaseZ);
	return V;
}

const DistrictPlan& Plan()
{
	static const DistrictPlan P = GenerateDistrict(DistrictSpec{});
	return P;
}

// Closed surface: the enclosed volume is independent of the reference point and matches
// massing - window reveals + projecting details.
bool CheckClosed(const BuildingDesign& D, const BuildingMesh& M, double* OutErr)
{
	const double Expected = SectionVolume(D) - M.RecessVolumeM3 + M.AddedVolumeM3;
	const double V0 = SignedVolume(M);
	const double V1 = VolumeAbout(M, {137.0, -59.0, 41.0});
	const double Tol = 1e-6 * Expected + 1e-3;
	*OutErr = (std::max)(std::fabs(V0 - Expected), std::fabs(V1 - V0));
	return std::fabs(V0 - Expected) <= Tol && std::fabs(V1 - V0) <= Tol;
}
} // namespace

TEST_CASE(Architecture_EveryLotGetsAValidUniqueDesign)
{
	const DistrictPlan& P = Plan();
	std::set<uint64_t> Signatures;
	std::set<int32_t> Styles, Roofs;
	int32_t Invalid = 0;
	std::string FirstError;
	for (size_t I = 0; I < P.Lots.size(); ++I)
	{
		const BuildingDesign D = DesignBuilding(P.Lots[I], int32_t(I), P.Spec.Seed);
		const std::string E = ValidateDesign(D, P.Lots[I]);
		if (!E.empty())
		{
			++Invalid;
			if (FirstError.empty()) FirstError = E;
		}
		Signatures.insert(D.Signature());
		Styles.insert(int32_t(D.Style));
		Roofs.insert(int32_t(D.Roof));
	}
	if (!FirstError.empty()) std::printf("    first design error: %s\n", FirstError.c_str());
	EXPECT_TRUE(Invalid == 0);
	// No copy-paste city: every lot has its own design.
	EXPECT_TRUE(Signatures.size() == P.Lots.size());
	EXPECT_TRUE(Styles.size() == size_t(ArchStyle::Count));
	EXPECT_TRUE(Roofs.size() >= 5);
	// Deterministic.
	EXPECT_TRUE(DesignBuilding(P.Lots[42], 42, P.Spec.Seed).Signature() == DesignBuilding(P.Lots[42], 42, P.Spec.Seed).Signature());
}

TEST_CASE(Architecture_TowersHaveSetbacksAndReachPlannedHeight)
{
	const DistrictPlan& P = Plan();
	size_t Tallest = 0;
	for (size_t I = 0; I < P.Lots.size(); ++I)
		if (P.Lots[I].HeightM > P.Lots[Tallest].HeightM) Tallest = I;
	const Lot& L = P.Lots[Tallest];
	const BuildingDesign D = DesignBuilding(L, int32_t(Tallest), P.Spec.Seed);
	EXPECT_TRUE(L.HeightM > 250.0);
	EXPECT_TRUE(D.Sections.size() >= 2);
	EXPECT_NEAR(D.Sections.back().TopZ, L.HeightM, 1.0);
	EXPECT_TRUE(D.TotalFloors() == L.Floors);
	int32_t Towers = 0, WithSetback = 0;
	for (size_t I = 0; I < P.Lots.size(); ++I)
		if (P.Lots[I].Floors >= 20)
		{
			++Towers;
			WithSetback += DesignBuilding(P.Lots[I], int32_t(I), P.Spec.Seed).Sections.size() >= 2 ? 1 : 0;
		}
	EXPECT_TRUE(Towers > 20 && WithSetback == Towers);
}

TEST_CASE(Architecture_FacadeMeshesAreClosedAndWellFormed)
{
	const DistrictPlan& P = Plan();
	int32_t Checked = 0, Bad = 0, Open = 0;
	double WorstErr = 0.0;
	size_t MaxTris = 0;
	for (size_t I = 0; I < P.Lots.size(); I += 23)
	{
		const BuildingDesign D = DesignBuilding(P.Lots[I], int32_t(I), P.Spec.Seed);
		for (int32_t Lod = 0; Lod <= 2; ++Lod)
		{
			MeshOptions O;
			O.Lod = Lod;
			const BuildingMesh M = BuildBuildingMesh(D, O);
			const std::string E = ValidateMesh(M);
			if (!E.empty())
			{
				if (Bad == 0) std::printf("    lot %zu lod %d: %s\n", I, Lod, E.c_str());
				++Bad;
			}
			double Err = 0.0;
			if (!CheckClosed(D, M, &Err))
			{
				if (Open == 0) std::printf("    lot %zu lod %d not closed, err %.6f m3\n", I, Lod, Err);
				++Open;
			}
			WorstErr = (std::max)(WorstErr, Err);
			if (Lod == 0) MaxTris = (std::max)(MaxTris, M.TriangleCount());
			++Checked;
		}
	}
	std::printf("    %d meshes checked, worst volume error %.2e m3, max %zu triangles\n", Checked, WorstErr, MaxTris);
	EXPECT_TRUE(Checked > 200);
	EXPECT_TRUE(Bad == 0);
	EXPECT_TRUE(Open == 0);
}

TEST_CASE(Architecture_WindowsAreRecessedAndLodsGetCheaper)
{
	const DistrictPlan& P = Plan();
	// A mid-rise building with punched windows.
	for (size_t I = 0; I < P.Lots.size(); ++I)
	{
		const BuildingDesign D = DesignBuilding(P.Lots[I], int32_t(I), P.Spec.Seed);
		if (D.Facade.bCurtainWall || D.Facade.bBalconies || D.TotalFloors() < 5) continue;
		MeshOptions L0, L1, L2;
		L1.Lod = 1;
		L2.Lod = 2;
		const BuildingMesh M0 = BuildBuildingMesh(D, L0), M1 = BuildBuildingMesh(D, L1), M2 = BuildBuildingMesh(D, L2);
		EXPECT_TRUE(M0.WindowCount > 20 && M0.WindowCount == M1.WindowCount);
		EXPECT_TRUE(M0.RecessVolumeM3 > 0.0 && M1.RecessVolumeM3 == 0.0);
		EXPECT_TRUE(M0.TriangleCount() > M1.TriangleCount() && M1.TriangleCount() > M2.TriangleCount());
		// Glass sits behind the outer wall plane at LOD 0 (real depth, not a painted texture).
		const Rect& F = D.Sections[0].Footprint;
		bool bAllInside = true;
		for (const Vec3& V : M0.Get(MeshMaterial::Glass).Positions)
			if (V.Z < D.Sections[0].TopZ - 0.01)
				bAllInside = bAllInside && (V.X <= F.MaxX + 1e-9 && V.X >= F.MinX - 1e-9 && V.Y <= F.MaxY + 1e-9 && V.Y >= F.MinY - 1e-9);
		EXPECT_TRUE(bAllInside);
		break;
	}
}

TEST_CASE(Architecture_HollowGroundFloorIsEnterable)
{
	const DistrictPlan& P = Plan();
	int32_t Tested = 0;
	for (size_t I = 0; I < P.Lots.size() && Tested < 12; ++I)
	{
		if (!P.Lots[I].bInterior) continue;
		const BuildingDesign D = DesignBuilding(P.Lots[I], int32_t(I), P.Spec.Seed);
		MeshOptions O;
		O.HollowFloors = 2;
		const BuildingMesh M = BuildBuildingMesh(D, O);
		double Err = 0.0;
		EXPECT_TRUE(ValidateMesh(M).empty());
		EXPECT_TRUE(CheckClosed(D, M, &Err));
		if (M.HollowTopZ <= 0.0) continue; // facade too narrow for a shell: stays solid
		++Tested;
		EXPECT_TRUE(M.Doors.size() == 1);
		if (!M.Doors.empty())
		{
			const DoorOpening& Door = M.Doors[0];
			EXPECT_TRUE(Door.WidthM >= 1.2 && Door.HeightM >= 2.2);
			EXPECT_NEAR(Door.Center.Z, 0.0, 1e-9);
			EXPECT_NEAR(Length(Door.Outward), 1.0, 1e-9);
		}
		// Upward-facing walkable floor exists inside the shell.
		bool bFloor = false;
		const MeshSection& Roof = M.Get(MeshMaterial::Roof);
		for (size_t K = 0; K < Roof.Normals.size(); ++K)
			bFloor = bFloor || (Roof.Normals[K].Z > 0.99 && std::fabs(Roof.Positions[K].Z) < 1e-9);
		EXPECT_TRUE(bFloor);
	}
	EXPECT_TRUE(Tested >= 5);
}
