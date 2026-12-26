#include "TestFramework.h"
#include "Genesis/VehicleSystems.h"

#include <set>

using namespace genesis;

namespace
{
WeatherState Dry()
{
	return WeatherState{};
}
WeatherState Wet()
{
	WeatherState W;
	W.SurfaceWetness = 1.0;
	W.PuddleAmount = 0.3;
	W.PrecipitationMmH = 6.0;
	return W;
}
WeatherState Snowy()
{
	WeatherState W;
	W.SnowCover = 1.0;
	W.SnowDepthCm = 6.0;
	W.TemperatureC = -2.0;
	return W;
}
WeatherState Icy()
{
	WeatherState W;
	W.IceRisk = 1.0;
	W.TemperatureC = -4.0;
	return W;
}

// Full throttle from standstill; returns the time to TargetKmh (or 999 when never reached).
double ZeroTo(const VehicleSpec& S, double TargetKmh, int32_t* MaxRpmPct = nullptr, int32_t* Shifts = nullptr)
{
	Drivetrain D(S);
	DriveInput In;
	In.Throttle = 1.0;
	double MaxRpm = 0.0;
	for (int32_t I = 0; I < 60 * 100; ++I)
	{
		D.Tick(0.01, In, SurfaceGrip(Dry(), D.GetSpeedMs()));
		MaxRpm = (std::max)(MaxRpm, D.GetRpm());
		if (D.GetSpeedMs() >= TargetKmh / 3.6)
		{
			if (MaxRpmPct) *MaxRpmPct = int32_t(MaxRpm / S.RedlineRpm * 100.0);
			if (Shifts) *Shifts = D.GetShiftCount();
			return (I + 1) * 0.01;
		}
	}
	return 999.0;
}

double TopSpeedKmh(const VehicleSpec& S)
{
	Drivetrain D(S);
	DriveInput In;
	In.Throttle = 1.0;
	double Best = 0.0;
	for (int32_t I = 0; I < 240 * 20; ++I)
	{
		D.Tick(0.05, In, SurfaceGrip(Dry(), D.GetSpeedMs()));
		Best = (std::max)(Best, D.GetSpeedMs() * 3.6);
	}
	return Best;
}

double StoppingDistance(const VehicleSpec& S, const WeatherState& W, double FromKmh)
{
	Drivetrain D(S);
	D.SetSpeedMs(FromKmh / 3.6);
	DriveInput In;
	In.Brake = 1.0;
	const double Start = D.GetDistanceM();
	for (int32_t I = 0; I < 120 * 100 && D.GetSpeedMs() > 0.0; ++I) D.Tick(0.01, In, SurfaceGrip(W, D.GetSpeedMs()));
	return D.GetDistanceM() - Start;
}
} // namespace

TEST_CASE(Vehicles_FleetIsValidAndFictional)
{
	std::set<std::string> Ids;
	std::set<VehicleClass> Classes;
	for (const VehicleSpec& S : StandardFleet())
	{
		const std::string E = ValidateSpec(S);
		if (!E.empty()) std::printf("    %s\n", E.c_str());
		EXPECT_TRUE(E.empty());
		EXPECT_TRUE(Ids.insert(S.Id).second);
		EXPECT_TRUE(S.PriceCents > 0);
		Classes.insert(S.Class);
	}
	EXPECT_TRUE(Classes.size() == size_t(VehicleClass::Count));
	EXPECT_TRUE(FindVehicle("vehicle.zenvo_gt") != nullptr);
	EXPECT_TRUE(FindVehicle("vehicle.bestaat_niet") == nullptr);
	// The short form is what the Unreal component's SpecId holds by default.
	EXPECT_TRUE(FindVehicle("zenvo_city") == FindVehicle("vehicle.zenvo_city") && FindVehicle("zenvo_city") != nullptr);
	EXPECT_TRUE(FindVehicle("city") == nullptr && FindVehicle("") == nullptr && FindVehicle("vehicle.") == nullptr);
}

TEST_CASE(Vehicles_AccelerationAndTopSpeedArePlausible)
{
	// Real-world bands per category (0-100 km/h in s, top speed in km/h). Trucks and buses are
	// governed at 90/100 km/h, so for them the sprint is 0-80 km/h.
	struct Band
	{
		const char* Id;
		double MinT, MaxT, MinV, MaxV;
	};
	const Band Bands[] = {
		{"vehicle.zenvo_city", 9.0, 14.0, 160.0, 200.0},
		{"vehicle.zenvo_tourer", 6.0, 9.5, 200.0, 250.0},
		{"vehicle.zenvo_volt", 4.5, 8.0, 160.0, 230.0},
		{"vehicle.zenvo_gt", 3.6, 5.5, 250.0, 320.0},
		{"vehicle.zenvo_apex", 2.5, 3.8, 300.0, 370.0},
		{"vehicle.greenline_cargo", 9.0, 16.0, 150.0, 190.0},
		{"vehicle.haven_hauler", 18.0, 45.0, 88.0, 92.0},
		{"vehicle.greenline_citybus", 18.0, 45.0, 98.0, 102.0},
	};
	for (const Band& B : Bands)
	{
		const VehicleSpec* S = FindVehicle(B.Id);
		EXPECT_TRUE(S != nullptr);
		if (!S) continue;
		int32_t RpmPct = 0, Shifts = 0;
		const double Target = S->MaxSpeedKmh > 0.0 ? 80.0 : 100.0;
		const double T = ZeroTo(*S, Target, &RpmPct, &Shifts);
		const double V = TopSpeedKmh(*S);
		std::printf("    %-20s 0-%.0f %5.1f s | top %5.0f km/h | max %3d%% toeren | %d schakelingen\n", S->Name.c_str(), Target, T, V,
			RpmPct, Shifts);
		EXPECT_TRUE(T >= B.MinT && T <= B.MaxT);
		EXPECT_TRUE(V >= B.MinV && V <= B.MaxV);
		EXPECT_TRUE(RpmPct <= 102); // the limiter holds
	}
}

TEST_CASE(Vehicles_GearboxShiftsSensiblyAndDoesNotHunt)
{
	const VehicleSpec& S = *FindVehicle("vehicle.zenvo_tourer");
	Drivetrain D(S);
	DriveInput In;
	// Accelerate gently to 50 km/h and hold it with a simple cruise controller.
	int32_t ShiftsAtCruise = -1;
	int32_t MinGear = 99, MaxGear = 0;
	double Integral = 0.0;
	for (int32_t I = 0; I < 120 * 50; ++I)
	{
		const double Err = 50.0 / 3.6 - D.GetSpeedMs();
		Integral = Clamp(Integral + Err * 0.02 * 0.03, 0.0, 0.5);
		In.Throttle = Clamp01(0.08 + Err * 0.12 + Integral);
		In.Brake = Err < -1.5 ? 0.2 : 0.0;
		D.Tick(0.02, In, SurfaceGrip(Dry(), D.GetSpeedMs()));
		if (I == 60 * 50) ShiftsAtCruise = D.GetShiftCount();
		if (I > 60 * 50)
		{
			MinGear = (std::min)(MinGear, D.GetGear());
			MaxGear = (std::max)(MaxGear, D.GetGear());
		}
	}
	std::printf("    50 km/h: versnelling %d, %d toeren, %d schakelingen in de laatste minuut\n", D.GetGear(), int(D.GetRpm()),
		D.GetShiftCount() - ShiftsAtCruise);
	EXPECT_NEAR(D.GetSpeedMs() * 3.6, 50.0, 3.0);
	EXPECT_TRUE(D.GetShiftCount() - ShiftsAtCruise <= 1); // no hunting
	EXPECT_TRUE(MinGear == MaxGear);
	EXPECT_TRUE(D.GetGear() >= 4);                       // relaxed cruise in a high gear
	EXPECT_TRUE(D.GetRpm() > S.IdleRpm && D.GetRpm() < 2200.0);
	// Braking to a stop shifts down to first.
	In.Throttle = 0.0;
	In.Brake = 0.6;
	for (int32_t I = 0; I < 20 * 50 && D.GetSpeedMs() > 0.0; ++I) D.Tick(0.02, In, SurfaceGrip(Dry(), D.GetSpeedMs()));
	for (int32_t I = 0; I < 50; ++I) D.Tick(0.02, In, SurfaceGrip(Dry(), D.GetSpeedMs()));
	EXPECT_TRUE(D.GetSpeedMs() == 0.0);
	EXPECT_TRUE(D.GetGear() <= 2);
	// Reverse: only from standstill with the brake held.
	In.bReverseRequest = true;
	D.Tick(0.02, In, SurfaceGrip(Dry(), 0.0));
	EXPECT_TRUE(D.GearLetter() == 'R');
	In.Brake = 0.0;
	In.Throttle = 0.5;
	for (int32_t I = 0; I < 3 * 50; ++I) D.Tick(0.02, In, SurfaceGrip(Dry(), D.GetSpeedMs()));
	EXPECT_TRUE(D.GetSpeedMs() < -1.0);
	// Manual mode: a downshift that would over-rev is refused.
	Drivetrain M(S);
	M.Mode = GearMode::Manual;
	DriveInput Mi;
	Mi.Throttle = 1.0;
	for (int32_t K = 0; K < 6; ++K)
	{
		for (int32_t I = 0; I < 120; ++I) M.Tick(0.02, Mi, SurfaceGrip(Dry(), M.GetSpeedMs()));
		Mi.ManualShift = 1;
		M.Tick(0.02, Mi, SurfaceGrip(Dry(), M.GetSpeedMs()));
		Mi.ManualShift = 0;
	}
	for (int32_t I = 0; I < 200; ++I) M.Tick(0.02, Mi, SurfaceGrip(Dry(), M.GetSpeedMs()));
	const int32_t High = M.GetGear();
	Mi.ManualShift = -5; // a single request for five gears down at speed
	M.Tick(0.02, Mi, SurfaceGrip(Dry(), M.GetSpeedMs()));
	for (int32_t I = 0; I < 30; ++I) M.Tick(0.02, DriveInput{}, SurfaceGrip(Dry(), M.GetSpeedMs()));
	EXPECT_TRUE(High >= 5);
	EXPECT_TRUE(M.GetRpm() < S.RedlineRpm * 1.02);
}

TEST_CASE(Vehicles_GripAndStoppingDistanceDependOnWeather)
{
	const VehicleSpec& S = *FindVehicle("vehicle.zenvo_tourer");
	const double DDry = StoppingDistance(S, Dry(), 100.0), DWet = StoppingDistance(S, Wet(), 100.0);
	const double DSnow = StoppingDistance(S, Snowy(), 100.0), DIce = StoppingDistance(S, Icy(), 100.0);
	std::printf("    remweg 100->0: droog %.0f m, nat %.0f m, sneeuw %.0f m, ijzel %.0f m\n", DDry, DWet, DSnow, DIce);
	EXPECT_TRUE(DDry > 34.0 && DDry < 46.0);
	EXPECT_TRUE(DWet > 1.2 * DDry && DWet < 75.0);
	EXPECT_TRUE(DSnow > 100.0 && DSnow < 170.0);
	EXPECT_TRUE(DIce > 200.0); // braking tests on ice from 50 km/h give 50-90 m, i.e. 200-360 m from 100
	// Aquaplaning grows with speed on standing water.
	WeatherState Puddles = Wet();
	Puddles.PuddleAmount = 1.0;
	const GripInfo Slow = SurfaceGrip(Puddles, 40.0 / 3.6), Fast = SurfaceGrip(Puddles, 115.0 / 3.6);
	EXPECT_TRUE(Slow.AquaplaningRisk < 0.05);
	EXPECT_TRUE(Fast.AquaplaningRisk > 0.9);
	EXPECT_TRUE(Fast.Mu < 0.4 * Slow.Mu);
	EXPECT_TRUE(std::string(Fast.Surface) == "aquaplaning");
	EXPECT_TRUE(std::string(SurfaceGrip(Snowy(), 10.0).Surface) == "sneeuw");
	// Cornering limit: a 50 m bend is fine at 70 km/h when dry, not on snow.
	EXPECT_TRUE(MaxCorneringSpeedMs(50.0, SurfaceGrip(Dry(), 20.0).Mu) * 3.6 > 70.0);
	EXPECT_TRUE(MaxCorneringSpeedMs(50.0, SurfaceGrip(Snowy(), 20.0).Mu) * 3.6 < 50.0);
	// Wheelspin when flooring a supercar on ice, none on a dry launch of the city car at half throttle.
	const VehicleSpec& Apex = *FindVehicle("vehicle.zenvo_apex");
	Drivetrain A(Apex);
	DriveInput Full;
	Full.Throttle = 1.0;
	A.Tick(0.02, Full, SurfaceGrip(Icy(), 0.0));
	for (int32_t I = 0; I < 10; ++I) A.Tick(0.02, Full, SurfaceGrip(Icy(), A.GetSpeedMs()));
	EXPECT_TRUE(A.GetWheelSlip() > 0.5);
	EXPECT_TRUE(A.GetAccelMs2() < 0.15 * 9.81);
	Drivetrain C(*FindVehicle("vehicle.zenvo_city"));
	DriveInput Half;
	Half.Throttle = 0.5;
	for (int32_t I = 0; I < 100; ++I) C.Tick(0.02, Half, SurfaceGrip(Dry(), C.GetSpeedMs()));
	EXPECT_TRUE(C.GetWheelSlip() == 0.0);
}

TEST_CASE(Vehicles_LightsAndIndicators)
{
	VehicleLights L;
	LightInputs Day, Night;
	Night.SunElevationDeg = -10.0;
	// Automatic headlights.
	L.Tick(0.1, 0, 0, 1, 0, Day, false);
	EXPECT_TRUE(!L.HeadlightsOn());
	L.Tick(0.1, 0, 0, 1, 0, Night, false);
	EXPECT_TRUE(L.HeadlightsOn());
	// Short bright spell (e.g. leaving a tunnel at night is not this; daylight after a bridge): hold time.
	LightInputs Tunnel = Day;
	Tunnel.bInTunnel = true;
	VehicleLights T;
	T.Tick(0.1, 0, 0, 1, 0, Tunnel, false);
	T.Tick(1.0, 0, 0, 1, 0, Day, false);
	EXPECT_TRUE(T.HeadlightsOn());
	for (int32_t I = 0; I < 50; ++I) T.Tick(0.1, 0, 0, 1, 0, Day, false);
	EXPECT_TRUE(!T.HeadlightsOn());
	// Fog lights in thick fog; broken headlights stay dark.
	LightInputs Fog = Day;
	Fog.VisibilityM = 90.0;
	L.Tick(0.1, 0, 0, 1, 0, Fog, false);
	EXPECT_TRUE(L.FogLightsOn());
	L.Tick(0.1, 0, 0, 1, 0, Night, true);
	EXPECT_TRUE(!L.HeadlightsOn());
	// Brake and reverse lights.
	L.Tick(0.1, 0, 0.5, 1, 4.0, Day, false);
	EXPECT_TRUE(L.BrakeLightsOn());
	L.Tick(0.1, 0, 0.0, -1, 0.0, Day, false);
	EXPECT_TRUE(L.ReverseLightsOn() && !L.BrakeLightsOn());
	L.Tick(0.1, 0, 0.0, 1, 1.6, Day, false); // strong regen deceleration
	EXPECT_TRUE(L.BrakeLightsOn());

	// Indicators: 90 flashes a minute, lit at once, mirrored on the dashboard.
	VehicleLights I;
	I.RequestIndicator(IndicatorState::Left);
	I.Tick(0.01, 0, 0, 1, 0, Day, false);
	EXPECT_TRUE(I.LeftLampOn() && !I.RightLampOn());
	int32_t Flashes = 0;
	bool Prev = I.LeftLampOn();
	for (int32_t K = 0; K < 6000; ++K)
	{
		I.Tick(0.01, -0.02, 0, 1, 0, Day, false);
		if (I.LeftLampOn() && !Prev) ++Flashes;
		Prev = I.LeftLampOn();
	}
	EXPECT_TRUE(Flashes >= 89 && Flashes <= 91);
	// Self-cancel after a left turn: steer left past the threshold, then back to centre.
	for (int32_t K = 0; K < 100; ++K) I.Tick(0.02, -0.6, 0, 1, 0, Day, false);
	EXPECT_TRUE(I.GetIndicator() == IndicatorState::Left);
	for (int32_t K = 0; K < 10; ++K) I.Tick(0.02, -0.6 + 0.06 * K, 0, 1, 0, Day, false);
	I.Tick(0.02, 0.0, 0, 1, 0, Day, false);
	EXPECT_TRUE(I.GetIndicator() == IndicatorState::Off);
	EXPECT_TRUE(!I.LeftLampOn());
	// A small steering correction (lane keeping) does not cancel it.
	I.RequestIndicator(IndicatorState::Right);
	for (int32_t K = 0; K < 100; ++K) I.Tick(0.02, (K % 2) ? 0.15 : 0.0, 0, 1, 0, Day, false);
	EXPECT_TRUE(I.GetIndicator() == IndicatorState::Right);
	I.RequestIndicator(IndicatorState::Right); // stalk again cancels
	EXPECT_TRUE(I.GetIndicator() == IndicatorState::Off);
	// Hazards blink both sides and survive steering.
	I.ToggleHazards();
	I.Tick(0.01, 0.9, 0, 1, 0, Day, false);
	EXPECT_TRUE(I.LeftLampOn() && I.RightLampOn());
	for (int32_t K = 0; K < 100; ++K) I.Tick(0.02, 0.0, 0, 1, 0, Day, false);
	EXPECT_TRUE(I.GetIndicator() == IndicatorState::Hazard);
	EXPECT_TRUE(I.TickCount() > 150); // relay clicks for the audio
}

TEST_CASE(Vehicles_DamageZonesAndEffects)
{
	const VehicleSpec& S = *FindVehicle("vehicle.zenvo_gt");
	VehicleDamage D;
	EXPECT_TRUE(D.ApplyImpact(1.5, -1, 0) == 0.0); // parking bump
	EXPECT_TRUE(D.Condition() == 1.0);
	EXPECT_TRUE(D.Effects(S).RepairCostCents == 0);
	// Head-on at ~55 km/h: the impact normal points backwards into the car.
	D.ApplyImpact(15.0, -1, 0);
	EXPECT_TRUE(D.Zone(DamageZone::Front) > 0.7);
	EXPECT_TRUE(D.Zone(DamageZone::Rear) == 0.0);
	DamageEffects E = D.Effects(S);
	EXPECT_TRUE(E.bHeadlightsBroken && !E.bTaillightsBroken);
	EXPECT_TRUE(E.PowerFactor < 0.7 && E.PowerFactor > 0.3);
	EXPECT_TRUE(E.SmokeLevel > 0.2);
	EXPECT_TRUE(E.bDriveable);
	EXPECT_TRUE(E.RepairCostCents > 15000 && E.RepairCostCents < S.PriceCents);
	// Side impact from the left bends the left suspension: pulls left.
	VehicleDamage Side;
	Side.ApplyImpact(10.0, 0, 1);
	EXPECT_TRUE(Side.Zone(DamageZone::Left) > 0.3);
	EXPECT_TRUE(Side.Effects(S).SteeringPull < -0.03);
	// Repeated heavy crashes wreck the engine.
	for (int32_t K = 0; K < 4; ++K) D.ApplyImpact(20.0, -1, 0);
	E = D.Effects(S);
	EXPECT_TRUE(!E.bDriveable && E.bOnFire);
	EXPECT_TRUE(D.Condition() < 0.3);
	// Damage reduces the drivetrain's acceleration.
	Drivetrain Healthy(S), Damaged(S);
	DriveInput In;
	In.Throttle = 1.0;
	VehicleDamage Mid;
	Mid.ApplyImpact(12.0, -1, 0);
	for (int32_t K = 0; K < 600; ++K)
	{
		Healthy.Tick(0.02, In, SurfaceGrip(Dry(), Healthy.GetSpeedMs()));
		Damaged.Tick(0.02, In, SurfaceGrip(Dry(), Damaged.GetSpeedMs()), Mid.Effects(S).PowerFactor);
	}
	EXPECT_TRUE(Damaged.GetSpeedMs() < Healthy.GetSpeedMs() * 0.9);
	D.Repair();
	EXPECT_TRUE(D.Condition() == 1.0);
	const double Z[4] = {0.2, 0.0, 0.5, 0.0};
	D.Restore(Z, 0.1);
	EXPECT_NEAR(D.Zone(DamageZone::Left), 0.5, 1e-12);
}

TEST_CASE(Vehicles_AudioMirrorsAndDashboard)
{
	const VehicleSpec& S = *FindVehicle("vehicle.zenvo_city");
	Drivetrain D(S);
	DriveInput In;
	In.Throttle = 0.6;
	for (int32_t K = 0; K < 400; ++K) D.Tick(0.02, In, SurfaceGrip(Dry(), D.GetSpeedMs()));
	const GripInfo G = SurfaceGrip(Dry(), D.GetSpeedMs());
	const VehicleAudioParams Straight = ComputeAudio(S, D, 0.6, 0.0, G, 0.0);
	const VehicleAudioParams Limit = ComputeAudio(S, D, 0.6, 9.6, G, 0.0);
	const VehicleAudioParams Rain = ComputeAudio(S, D, 0.6, 0.0, SurfaceGrip(Wet(), D.GetSpeedMs()), 1.0);
	EXPECT_TRUE(Straight.TyreSqueal < 0.01);
	EXPECT_TRUE(Limit.TyreSqueal > 0.8);
	EXPECT_TRUE(Rain.RoadHiss > 0.5 && Straight.RoadHiss == 0.0);
	EXPECT_TRUE(Straight.EngineRpmNorm > 0.05 && Straight.EngineRpmNorm < 1.0);
	// ABS braking at the limit makes the tyres audible.
	Drivetrain B(S);
	B.SetSpeedMs(25.0);
	DriveInput Stop;
	Stop.Brake = 1.0;
	B.Tick(0.02, Stop, SurfaceGrip(Dry(), 25.0));
	EXPECT_TRUE(ComputeAudio(S, B, 0.0, 0.0, SurfaceGrip(Dry(), 25.0), 0.0).TyreSqueal > 0.2);

	// Left door mirror: eye at the origin, mirror 0.9 m ahead and 0.75 m to the left, facing back.
	const double Eye[3] = {0, 0, 1.2}, Center[3] = {0.9, -0.75, 1.1}, Normal[3] = {-1, 0, 0};
	const MirrorCamera M = ComputeMirror(Eye, Center, Normal, 0.2);
	EXPECT_NEAR(M.Pos[0], 1.8, 1e-9);
	EXPECT_NEAR(M.Pos[1], 0.0, 1e-9);
	EXPECT_TRUE(M.Dir[0] < -0.7 && M.Dir[1] < 0.0); // looks backwards and out to the left
	EXPECT_TRUE(M.FovDeg > 5.0 && M.FovDeg < 20.0);

	// Dashboard.
	VehicleLights L;
	L.RequestIndicator(IndicatorState::Right);
	L.Tick(0.01, 0, 0, D.GetGear(), 0, LightInputs{}, false);
	VehicleDamage Dmg;
	const Dashboard Dash = BuildDashboard(S, D, L, Dmg, D.GetFuelUsed(), 12345.0, false);
	EXPECT_TRUE(Dash.SpeedKmh == int32_t(std::lround(D.GetSpeedMs() * 3.6)));
	EXPECT_TRUE(Dash.Gear == D.GearLetter() && Dash.Gear >= '2');
	EXPECT_TRUE(Dash.bRight && !Dash.bLeft);
	EXPECT_TRUE(!Dash.bCheckEngine && !Dash.bLowFuel);
	EXPECT_TRUE(Dash.OdometerKm > 12345.0);
	const int Km = std::atoi(Dash.Range.c_str());
	std::printf("    dashboard: %d km/h, %c, %d tpm, bereik %s, kilometerstand %.1f\n", Dash.SpeedKmh, Dash.Gear, Dash.Rpm,
		Dash.Range.c_str(), Dash.OdometerKm);
	EXPECT_TRUE(Km > 400 && Km < 1200); // a 42 L tank
	// Electric: 'D', no shifting, regenerative braking when coasting.
	const VehicleSpec& Ev = *FindVehicle("vehicle.zenvo_volt");
	Drivetrain E(Ev);
	DriveInput Go;
	Go.Throttle = 1.0;
	for (int32_t K = 0; K < 500; ++K) E.Tick(0.02, Go, SurfaceGrip(Dry(), E.GetSpeedMs()));
	EXPECT_TRUE(E.GearLetter() == 'D' && E.GetShiftCount() == 0);
	E.Tick(0.02, DriveInput{}, SurfaceGrip(Dry(), E.GetSpeedMs()));
	EXPECT_TRUE(-E.GetAccelMs2() > 1.3);
	EXPECT_TRUE(ComputeAudio(Ev, E, 1.0, 0.0, G, 0.0).ElectricWhine > 0.1);
}
