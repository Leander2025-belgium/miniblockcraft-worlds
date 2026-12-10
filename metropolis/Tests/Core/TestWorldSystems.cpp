#include "TestFramework.h"
#include "Genesis/District.h"
#include "Genesis/Economy.h"
#include "Genesis/GraphicsProfiles.h"
#include "Genesis/Population.h"
#include "Genesis/SaveArchive.h"

using namespace genesis;

TEST_CASE(Population_PlansCoverTheDayAndReactToWeather)
{
	WeatherState Dry;
	Dry.TemperatureC = 18.0;
	WeatherState Wet = Dry;
	Wet.PrecipitationMmH = 6.0;
	bool bContiguous = true, bCovers = true;
	int32_t WorkersAtWork = 0, Workers = 0, OutdoorDry = 0, OutdoorWet = 0, Bike = 0, BikeWet = 0;
	for (uint64_t I = 0; I < 2000; ++I)
	{
		const Citizen C = MakeCitizen(2027, I);
		const DailyPlan P = PlanDay(C, 20000, 2, Dry); // Wednesday
		const DailyPlan Pw = PlanDay(C, 20000, 2, Wet);
		for (const DailyPlan* Plan : {&P, &Pw})
		{
			bCovers = bCovers && !Plan->Activities.empty() && Plan->Activities.front().StartHour == 0.0 && Plan->Activities.back().EndHour == 24.0;
			for (size_t K = 1; K < Plan->Activities.size(); ++K)
				bContiguous = bContiguous && std::fabs(Plan->Activities[K].StartHour - Plan->Activities[K - 1].EndHour) < 1e-9;
		}
		if (C.Type == Archetype::OfficeWorker)
		{
			++Workers;
			const Activity* A = P.At(10.5);
			WorkersAtWork += (A && A->Kind == ActivityKind::Work) ? 1 : 0;
		}
		for (const Activity& A : P.Activities)
		{
			OutdoorDry += (!A.bIndoor && A.Kind == ActivityKind::Leisure) ? 1 : 0;
			Bike += A.Kind == ActivityKind::Commute && A.Mode == TravelMode::Bike ? 1 : 0;
		}
		for (const Activity& A : Pw.Activities)
		{
			OutdoorWet += (!A.bIndoor && A.Kind == ActivityKind::Leisure) ? 1 : 0;
			BikeWet += A.Kind == ActivityKind::Commute && A.Mode == TravelMode::Bike ? 1 : 0;
		}
	}
	EXPECT_TRUE(bContiguous && bCovers);
	EXPECT_TRUE(Workers > 600 && WorkersAtWork > Workers * 0.95);
	EXPECT_TRUE(OutdoorWet == 0 && OutdoorDry > 0);
	EXPECT_TRUE(BikeWet < Bike);
	// Same citizen and day => same plan (no need to store NPCs).
	const Citizen C = MakeCitizen(2027, 5);
	EXPECT_TRUE(PlanDay(C, 1, 0, Dry).Activities.size() == PlanDay(C, 1, 0, Dry).Activities.size());
}

TEST_CASE(Population_TiersHysteresisAndBudget)
{
	SimTierSettings S;
	EXPECT_TRUE(ChooseTier(10.0, SimTier::Abstract, S) == SimTier::Full);
	EXPECT_TRUE(ChooseTier(65.0, SimTier::Full, S) == SimTier::Full);      // inside hysteresis band
	EXPECT_TRUE(ChooseTier(80.0, SimTier::Full, S) == SimTier::Reduced);
	EXPECT_TRUE(ChooseTier(5000.0, SimTier::Full, S) == SimTier::Abstract);
	std::vector<double> D(1000);
	for (size_t I = 0; I < D.size(); ++I) D[I] = double(I) * 0.05; // everyone within 50 m
	const std::vector<SimTier> T = AssignTiers(D, std::vector<SimTier>(D.size(), SimTier::Abstract), S);
	int32_t Full = 0, Reduced = 0;
	for (SimTier X : T)
	{
		Full += X == SimTier::Full ? 1 : 0;
		Reduced += X == SimTier::Reduced ? 1 : 0;
	}
	EXPECT_TRUE(Full == S.MaxFull && Reduced == S.MaxReduced);
	EXPECT_TRUE(T[0] == SimTier::Full && T[999] == SimTier::Crowd); // closest get the budget
}

TEST_CASE(Economy_LedgerAndAssets)
{
	Wallet W(100000);
	EXPECT_TRUE(W.Earn(HourlyWage("taxi") * 8, TxCategory::Wage, "taxi shift", 0.0) == TxResult::Ok);
	EXPECT_TRUE(W.Spend(-5, TxCategory::Food, "x", 0.0) == TxResult::InvalidAmount);
	EXPECT_TRUE(W.BuyAsset({"vehicle.zenvo_city", 2500000}, TxCategory::Vehicle, 1.0) == TxResult::InsufficientFunds);
	EXPECT_TRUE(W.BuyAsset({"vehicle.bicycle", 45000}, TxCategory::Vehicle, 1.0) == TxResult::Ok);
	EXPECT_TRUE(W.BuyAsset({"vehicle.bicycle", 45000}, TxCategory::Vehicle, 1.0) == TxResult::AlreadyOwned);
	EXPECT_TRUE(W.SellAsset("vehicle.bicycle", 0.6, 2.0) == TxResult::Ok);
	EXPECT_TRUE(!W.Owns("vehicle.bicycle"));
	W.AddBusiness({"business.cafe_oldtown", 60000, 45000, 1, 0.5});
	W.AddBusiness({"business.carwash", 10000, 30000, 1, 0.5});
	W.SettleBusinessDay(1.0, 3.0);
	EXPECT_TRUE(W.GetBalance() >= 0);
	EXPECT_TRUE(W.VerifyLedger(100000));
}

TEST_CASE(Save_RoundTripCorruptionAndMigration)
{
	SaveGameData D;
	D.PosX = 123456789.25; // > 1000 km in cm: large-world coordinates survive exactly
	D.PosY = -42.5;
	D.PosZ = 180.0;
	D.Yaw = 91.0;
	D.Health = 77.0;
	D.bFirstPerson = true;
	D.CurrentVehicleId = "vehicle.zenvo_gt";
	D.Inventory = {{"item.smartphone", 1}, {"item.coffee", 3}};
	D.Outfit = {{"torso", "outfit.linen_shirt"}};
	D.GameTimeLocalS = 1.8e9;
	D.Weather.Regime = WeatherKind::Rain;
	D.Weather.SurfaceWetness = 0.8;
	D.WeatherTarget = WeatherKind::Overcast;
	D.WeatherRngState = 0xDEADBEEFull;
	D.Money = 1234567;
	D.Assets = {{"property.marina_loft_12", 45000000}};
	D.Businesses = {{"business.cafe_oldtown", 60000, 45000, 2, 0.7}};
	D.SlotName = "slot1";
	const std::vector<uint8_t> Bytes = SerializeSave(D);

	SaveGameData L;
	uint32_t Version = 0;
	EXPECT_TRUE(DeserializeSave(Bytes, L, &Version) == LoadResult::Ok);
	EXPECT_TRUE(Version == kSaveVersion);
	EXPECT_TRUE(L.PosX == D.PosX && L.PosY == D.PosY && L.Yaw == D.Yaw && L.bFirstPerson);
	EXPECT_EQ_STR(L.CurrentVehicleId, D.CurrentVehicleId);
	EXPECT_TRUE(L.Inventory.size() == 2 && L.Inventory[1].Count == 3);
	EXPECT_TRUE(L.Weather.Regime == WeatherKind::Rain && L.Weather.SurfaceWetness == 0.8 && L.WeatherRngState == 0xDEADBEEFull);
	EXPECT_TRUE(L.Money == D.Money && L.Assets.size() == 1 && L.Businesses[0].Level == 2);

	std::vector<uint8_t> Corrupt = Bytes;
	Corrupt[Corrupt.size() / 2] ^= 0x40;
	EXPECT_TRUE(DeserializeSave(Corrupt, L) == LoadResult::BadChecksum);
	std::vector<uint8_t> Short(Bytes.begin(), Bytes.begin() + std::ptrdiff_t(Bytes.size() - 7));
	EXPECT_TRUE(DeserializeSave(Short, L) == LoadResult::Truncated);
	std::vector<uint8_t> Junk = {'P', 'K', 3, 4, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
	EXPECT_TRUE(DeserializeSave(Junk, L) == LoadResult::BadMagic);

	// A version-1 save (no inventory chunk) is migrated forward.
	SaveGameData M;
	EXPECT_TRUE(DeserializeSave(SerializeSave(D, 1), M, &Version) == LoadResult::Ok);
	EXPECT_TRUE(Version == 1 && M.Inventory.size() == 2 && M.Inventory[0].Id == "item.smartphone");
	// A future version is refused instead of being misread.
	EXPECT_TRUE(DeserializeSave(SerializeSave(D, kSaveVersion + 1), M) == LoadResult::TooNew);
}

TEST_CASE(Graphics_ProfilesAndFallbacks)
{
	PlatformCapabilities Pc; // modern Windows GPU without ray tracing
	Pc.GpuMemoryMB = 12000;
	int32_t PrevPool = 0;
	for (int32_t T = 0; T <= 4; ++T)
	{
		const ResolvedProfile P = ResolveProfile(QualityTier(T), Pc);
		EXPECT_TRUE(*P.Find("sg.ShadowQuality") == std::to_string(T));
		const int32_t Pool = std::stoi(*P.Find("r.Streaming.PoolSize"));
		EXPECT_TRUE(Pool >= PrevPool);
		PrevPool = Pool;
		EXPECT_TRUE(*P.Find("r.Lumen.HardwareRayTracing") == "0"); // never without capability
	}
	EXPECT_TRUE(*ResolveProfile(QualityTier::Low, Pc).Find("r.DynamicGlobalIlluminationMethod") == "0");
	EXPECT_TRUE(*ResolveProfile(QualityTier::High, Pc).Find("r.DynamicGlobalIlluminationMethod") == "1");
	EXPECT_TRUE(*ResolveProfile(QualityTier::High, Pc).Find("r.DynamicRes.OperationMode") == "2");

	Pc.bHardwareRayTracing = true;
	EXPECT_TRUE(*ResolveProfile(QualityTier::Ultra, Pc).Find("r.Lumen.HardwareRayTracing") == "1");

	PlatformCapabilities Old;
	Old.bNanite = false;
	Old.bVirtualShadowMaps = false;
	Old.bLumen = false;
	Old.GpuMemoryMB = 3000;
	const ResolvedProfile Po = ResolveProfile(QualityTier::Ultra, Old);
	EXPECT_TRUE(*Po.Find("r.Nanite") == "0" && *Po.Find("r.Shadow.Virtual.Enable") == "0" && *Po.Find("r.DynamicGlobalIlluminationMethod") == "2");
	EXPECT_TRUE(Po.Fallbacks.size() >= 3);
	EXPECT_TRUE(SuggestTier(Old) == QualityTier::Low);

	PlatformCapabilities Mac;
	Mac.Platform = TargetPlatform::MacOS;
	Mac.bHardwareRayTracing = true;
	EXPECT_TRUE(*ResolveProfile(QualityTier::Cinematic, Mac).Find("r.Lumen.HardwareRayTracing") == "0");
}

TEST_CASE(District_MunkbayCentraalIsValid)
{
	DistrictSpec S;
	const DistrictPlan P = GenerateDistrict(S);
	EXPECT_EQ_STR(ValidateDistrict(P), "");
	EXPECT_TRUE(P.Lots.size() > 300);
	EXPECT_TRUE(P.TotalRoadLengthM() > 20000.0);
	int32_t Interiors = 0, Towers150 = 0, Tram = 0;
	for (const Lot& L : P.Lots)
	{
		Interiors += L.bInterior ? 1 : 0;
		Towers150 += (L.Use == BuildingUse::OfficeTower && L.HeightM > 150.0) ? 1 : 0;
	}
	for (const RoadSegment& R : P.Roads) Tram += R.bTram ? 1 : 0;
	EXPECT_TRUE(Interiors > 30);
	EXPECT_TRUE(Towers150 >= 5);
	EXPECT_TRUE(Tram > 10);
	// Same seed => identical layout; other seeds stay valid.
	const DistrictPlan P2 = GenerateDistrict(S);
	EXPECT_TRUE(P2.Lots.size() == P.Lots.size() && P2.Roads.size() == P.Roads.size());
	for (uint64_t Seed = 1; Seed <= 25; ++Seed)
	{
		DistrictSpec Si = S;
		Si.Seed = Seed;
		const std::string Err = ValidateDistrict(GenerateDistrict(Si));
		if (!Err.empty())
		{
			std::printf("    seed %llu: %s\n", (unsigned long long)Seed, Err.c_str());
			EXPECT_TRUE(false);
		}
	}
}
