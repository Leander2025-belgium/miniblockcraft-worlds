#include "Genesis/VehicleSystems.h"

#include <cstdio>

namespace genesis
{
namespace
{
constexpr double kG = 9.81;
constexpr double kAirDensity = 1.225;

VehicleSpec Make(const char* Id, const char* Name, VehicleClass C, double Mass, double Torque, double TorqueRpm,
	double Redline, std::vector<double> Ratios, double Final, double CdA, double Share, double Brake, int64_t PriceVc)
{
	VehicleSpec S;
	S.Id = Id;
	S.Name = Name;
	S.Class = C;
	S.MassKg = Mass;
	S.PeakTorqueNm = Torque;
	S.PeakTorqueRpm = TorqueRpm;
	S.RedlineRpm = Redline;
	S.GearRatios = std::move(Ratios);
	S.FinalDrive = Final;
	S.CdA = CdA;
	S.DrivenAxleShare = Share;
	S.MaxBrakeDecelG = Brake;
	S.PriceCents = PriceVc * 100;
	return S;
}
} // namespace

const char* VehicleClassName(VehicleClass C)
{
	switch (C)
	{
	case VehicleClass::Sedan: return "Sedan";
	case VehicleClass::SportsCar: return "Sportwagen";
	case VehicleClass::Supercar: return "Supercar";
	case VehicleClass::Electric: return "Elektrisch";
	case VehicleClass::Van: return "Bestelwagen";
	case VehicleClass::Truck: return "Vrachtwagen";
	case VehicleClass::Bus: return "Bus";
	default: return "?";
	}
}

const std::vector<VehicleSpec>& StandardFleet()
{
	static const std::vector<VehicleSpec> Fleet = []
	{
		std::vector<VehicleSpec> F;
		F.push_back(Make("vehicle.zenvo_city", "Zenvo City", VehicleClass::Sedan, 1180, 165, 2000, 6300,
			{3.55, 1.95, 1.28, 0.97, 0.78}, 4.05, 0.62, 0.62, 1.0, 22000));
		F.back().FuelTankL = 42;
		F.back().LengthM = 4.0;
		F.push_back(Make("vehicle.zenvo_tourer", "Zenvo Tourer", VehicleClass::Sedan, 1560, 340, 1900, 6200,
			{4.6, 2.72, 1.86, 1.46, 1.22, 1.0, 0.82, 0.66}, 3.2, 0.70, 0.58, 1.0, 41000));
		F.back().FuelTankL = 60;
		F.back().LengthM = 4.85;
		{
			VehicleSpec V = Make("vehicle.zenvo_volt", "Zenvo Volt", VehicleClass::Electric, 1890, 420, 0, 14500, {1.0},
				9.1, 0.58, 0.55, 1.0, 52000);
			V.bElectric = true;
			V.IdleRpm = 0.0;
			V.PeakTorqueRpm = 5200.0; // base speed of the motor: constant torque below, constant power above
			V.FuelTankL = 75.0;       // kWh
			V.FuelPerKWh = 1.12;      // battery kWh per kWh at the wheels (losses)
			V.AccessoryKW = 0.8;
			V.ShiftTimeS = 0.0;
			V.LengthM = 4.7;
			F.push_back(V);
		}
		F.push_back(Make("vehicle.zenvo_gt", "Zenvo GT", VehicleClass::SportsCar, 1480, 560, 3200, 7600,
			{3.2, 2.19, 1.63, 1.29, 1.03, 0.84, 0.69}, 3.6, 0.66, 0.6, 1.15, 98000));
		F.back().Layout = DriveLayout::RearWheel;
		F.back().TyreGrip = 1.1;
		F.back().WheelRadiusM = 0.34;
		F.back().FuelTankL = 64;
		F.push_back(Make("vehicle.zenvo_apex", "Zenvo Apex", VehicleClass::Supercar, 1390, 780, 4800, 8800,
			{3.13, 2.36, 1.86, 1.48, 1.2, 1.0, 0.84}, 3.7, 0.72, 0.6, 1.3, 310000));
		F.back().Layout = DriveLayout::AllWheel;
		F.back().TyreGrip = 1.2;
		F.back().WheelRadiusM = 0.35;
		F.back().FuelTankL = 80;
		F.push_back(Make("vehicle.greenline_cargo", "Greenline Cargo", VehicleClass::Van, 2350, 390, 1750, 4800,
			{4.71, 2.6, 1.6, 1.13, 0.86, 0.69}, 3.9, 1.85, 0.55, 0.9, 38000));
		F.back().FuelTankL = 80;
		F.back().FuelPerKWh = 0.3;
		F.back().LengthM = 5.9;
		F.back().Seats = 3;
		F.push_back(Make("vehicle.haven_hauler", "Haven Hauler", VehicleClass::Truck, 12000, 1900, 1300, 2500,
			{12.3, 8.4, 6.0, 4.3, 3.1, 2.3, 1.68, 1.25, 1.0, 0.78}, 3.1, 6.2, 0.55, 0.65, 145000));
		F.back().WheelRadiusM = 0.5;
		F.back().Layout = DriveLayout::RearWheel;
		F.back().IdleRpm = 600.0;
		F.back().MaxSpeedKmh = 90.0; // EU speed limiter for heavy goods vehicles
		F.back().AccessoryKW = 4.0;
		F.back().FuelPerKWh = 0.25;
		F.back().FuelTankL = 400;
		F.back().LengthM = 10.5;
		F.back().Seats = 2;
		F.back().ShiftTimeS = 0.6;
		F.push_back(Make("vehicle.greenline_citybus", "Greenline Citybus", VehicleClass::Bus, 13500, 1300, 1200, 2300,
			{3.36, 1.91, 1.42, 1.0, 0.72, 0.62}, 5.1, 7.0, 0.55, 0.6, 260000));
		F.back().WheelRadiusM = 0.48;
		F.back().Layout = DriveLayout::RearWheel;
		F.back().IdleRpm = 600.0;
		F.back().MaxSpeedKmh = 100.0;
		F.back().AccessoryKW = 8.0; // doors, kneeling, climate for 90 people
		F.back().FuelPerKWh = 0.25;
		F.back().FuelTankL = 300;
		F.back().LengthM = 12.0;
		F.back().Seats = 90;
		F.back().ShiftTimeS = 0.5;
		return F;
	}();
	return Fleet;
}

const VehicleSpec* FindVehicle(const std::string& Id)
{
	// Accepts the full id ("vehicle.zenvo_city") and the short form an editor user types ("zenvo_city").
	for (const VehicleSpec& S : StandardFleet())
		if (S.Id == Id || (S.Id.size() == Id.size() + 8 && S.Id.compare(0, 8, "vehicle.") == 0 && S.Id.compare(8, std::string::npos, Id) == 0)) return &S;
	return nullptr;
}

std::string ValidateSpec(const VehicleSpec& S)
{
	char Buf[160];
	if (S.Id.rfind("vehicle.", 0) != 0) return S.Id + ": id moet met 'vehicle.' beginnen";
	if (S.MassKg <= 0 || S.PeakTorqueNm <= 0 || S.WheelRadiusM <= 0 || S.FinalDrive <= 0) return S.Id + ": ongeldige basiswaarden";
	if (S.GearRatios.empty()) return S.Id + ": geen versnellingen";
	for (size_t I = 1; I < S.GearRatios.size(); ++I)
		if (!(S.GearRatios[I] < S.GearRatios[I - 1]))
		{
			std::snprintf(Buf, sizeof(Buf), "%s: versnelling %zu is niet hoger dan %zu", S.Id.c_str(), I + 1, I);
			return Buf;
		}
	if (!S.bElectric && !(S.IdleRpm < S.PeakTorqueRpm && S.PeakTorqueRpm < S.RedlineRpm)) return S.Id + ": toerentallen onlogisch";
	// Each upshift at the redline must land above the idle speed with margin.
	for (size_t I = 1; I < S.GearRatios.size(); ++I)
		if (S.RedlineRpm * S.GearRatios[I] / S.GearRatios[I - 1] < S.IdleRpm * 1.8)
			return S.Id + ": sprong tussen versnellingen te groot";
	return {};
}

double EngineTorqueNm(const VehicleSpec& S, double Rpm, double Throttle)
{
	Throttle = Clamp01(Throttle);
	if (S.bElectric)
	{
		if (Rpm >= S.RedlineRpm) return 0.0;
		const double Full = S.PeakTorqueNm * (std::min)(1.0, S.PeakTorqueRpm / (std::max)(Rpm, 1.0));
		return Full * Throttle;
	}
	if (Rpm >= S.RedlineRpm) return -0.12 * S.PeakTorqueNm; // limiter cuts fuel
	double Shape;
	const double Knee = S.RedlineRpm * 0.78;
	if (Rpm <= S.PeakTorqueRpm) Shape = Lerp(0.62, 1.0, SmoothStep(S.IdleRpm * 0.8, S.PeakTorqueRpm, Rpm));
	else if (Rpm <= Knee) Shape = 1.0;
	else Shape = Lerp(1.0, 0.78, (Rpm - Knee) / (S.RedlineRpm - Knee));
	const double Drag = -S.PeakTorqueNm * (0.04 + 0.1 * Rpm / S.RedlineRpm); // engine braking
	return Throttle > 0.0 ? Lerp(Drag, S.PeakTorqueNm * Shape, Throttle) : Drag;
}

GripInfo SurfaceGrip(const WeatherState& W, double SpeedMs)
{
	GripInfo G;
	const double Kmh = SpeedMs * 3.6;
	double Mu = 1.0 - 0.28 * Clamp01(W.SurfaceWetness);
	G.AquaplaningRisk = Clamp01(W.PuddleAmount) * SmoothStep(55.0, 105.0, Kmh);
	Mu *= 1.0 - 0.7 * G.AquaplaningRisk;
	Mu = Lerp(Mu, 0.3, Clamp01(W.SnowCover));
	Mu = Lerp(Mu, 0.1, Clamp01(W.IceRisk));
	G.Mu = Mu;
	if (W.IceRisk > 0.5) G.Surface = "ijzel";
	else if (W.SnowCover > 0.4) G.Surface = "sneeuw";
	else if (G.AquaplaningRisk > 0.3) G.Surface = "aquaplaning";
	else if (W.SurfaceWetness > 0.3) G.Surface = "nat";
	return G;
}

// ---------------------------------------------------------------------------------
double Drivetrain::WheelRpmToEngine(int32_t G) const
{
	const double WheelRpm = SpeedMs / Spec.WheelRadiusM * 60.0 / kTwoPi;
	const double Ratio = G < 0 ? Spec.ReverseRatio : (G == 0 ? 0.0 : Spec.GearRatios[size_t(G - 1)]);
	return std::fabs(WheelRpm * Ratio * Spec.FinalDrive);
}

char Drivetrain::GearLetter() const
{
	if (Gear < 0) return 'R';
	if (Gear == 0) return 'N';
	if (Spec.bElectric) return 'D';
	return char('0' + (std::min)(Gear, 9));
}

void Drivetrain::Tick(double Dt, const DriveInput& In, const GripInfo& Grip, double PowerFactor)
{
	const int32_t NumGears = int32_t(Spec.GearRatios.size());
	const double M = Spec.MassKg;
	SinceShift += Dt;

	// Gear selection.
	const bool bStopped = std::fabs(SpeedMs) < 0.3;
	if (bStopped && In.Brake > 0.1 && In.bReverseRequest && Gear >= 0)
	{
		Gear = -1;
		PendingGear = -1;
		ShiftTimer = 0.0;
	}
	else if (bStopped && In.Brake > 0.1 && !In.bReverseRequest && Gear < 0)
	{
		Gear = 1;
		PendingGear = 1;
	}
	if (ShiftTimer > 0.0)
	{
		ShiftTimer -= Dt;
		if (ShiftTimer <= 0.0)
		{
			Gear = PendingGear;
			ShiftTimer = 0.0;
		}
	}
	else if (Gear > 0 && NumGears > 1)
	{
		int32_t Want = Gear;
		if (Mode == GearMode::Manual)
			Want = Gear + In.ManualShift;
		else if (SinceShift > 0.9)
		{
			// Shift map: early upshifts at light throttle (economy), late ones when floored.
			// Hysteresis: an upshift must land well above the downshift line and vice versa.
			const double Thr = Clamp01(In.Throttle);
			const double Load = std::pow(Thr, 1.5);
			const double Up = Lerp(Spec.IdleRpm * 2.2, Spec.RedlineRpm * 0.93, Load);
			const double Down = Lerp(Spec.IdleRpm * 1.3, Spec.RedlineRpm * 0.45, Load);
			const double Cur = WheelRpmToEngine(Gear);
			if (Cur > Up && Gear < NumGears && WheelRpmToEngine(Gear + 1) > (std::max)(Spec.IdleRpm * 1.25, Down * 1.15))
				Want = Gear + 1;
			else if (Gear > 1 && Cur < Down && WheelRpmToEngine(Gear - 1) < (std::min)(Up * 0.9, Spec.RedlineRpm * 0.85))
				Want = Gear - 1;
			else if (Gear > 1 && Thr > 0.9 && Cur < Spec.RedlineRpm * 0.55 && WheelRpmToEngine(Gear - 1) < Spec.RedlineRpm * 0.82)
				Want = Gear - 1; // kick-down
		}
		Want = int32_t(Clamp(double(Want), 1.0, double(NumGears)));
		// A manual box still refuses a downshift that would over-rev the engine.
		if (Want < Gear && WheelRpmToEngine(Want) > Spec.RedlineRpm * 0.98) Want = Gear;
		if (Want != Gear)
		{
			PendingGear = Want;
			ShiftTimer = Spec.ShiftTimeS;
			SinceShift = 0.0;
			++ShiftCount;
			if (ShiftTimer <= 0.0) Gear = Want;
		}
	}

	// Engine speed: slipping clutch below the idle-matched speed.
	const double Thr = Clamp01(In.Throttle);
	const int32_t G = Gear;
	const double Coupled = WheelRpmToEngine(G == 0 ? 1 : G);
	double TargetRpm = Coupled;
	if (!Spec.bElectric)
	{
		const double Launch = Lerp(Spec.IdleRpm, (std::min)(Spec.PeakTorqueRpm, Spec.RedlineRpm * 0.5), Thr);
		if (Coupled < Launch) TargetRpm = Launch;
		TargetRpm = (std::max)(TargetRpm, Spec.IdleRpm);
		if (ShiftTimer > 0.0) TargetRpm = Lerp(Rpm, WheelRpmToEngine(PendingGear), 0.5);
	}
	Rpm = Spec.bElectric ? Coupled : Approach(Rpm, TargetRpm, Dt, 0.08);
	Rpm = (std::min)(Rpm, Spec.RedlineRpm * 1.02);

	// Forces along the direction of travel (positive = forward).
	const double Ratio = G < 0 ? -Spec.ReverseRatio : (G == 0 ? 0.0 : Spec.GearRatios[size_t(G - 1)]);
	// Governor: fuel is cut above the limited speed.
	const bool bGoverned = Spec.MaxSpeedKmh > 0.0 && SpeedMs * 3.6 >= Spec.MaxSpeedKmh;
	double Torque = EngineTorqueNm(Spec, Rpm, bGoverned ? 0.0 : Thr) * PowerFactor;
	if (ShiftTimer > 0.0) Torque = 0.0;
	if (Spec.bElectric && Thr <= 0.0) Torque = 0.0; // coasting; regen is part of the brake below
	double Drive = Torque * Ratio * Spec.FinalDrive * Spec.DrivetrainEfficiency / Spec.WheelRadiusM;
	// No engine braking while the clutch slips at walking pace.
	if (Thr <= 0.0 && std::fabs(SpeedMs) < 3.0) Drive = 0.0;
	// Load on the driven axle shifts with acceleration (centre of gravity ~0.22 of the wheelbase high).
	double Share = Spec.DrivenAxleShare;
	const double Transfer = 0.22 * AccelMs2 / kG;
	if (Spec.Layout == DriveLayout::AllWheel) Share = 1.0;
	else if (Spec.Layout == DriveLayout::RearWheel) Share = Clamp(Share + Transfer, 0.2, 0.9);
	else Share = Clamp(Share - Transfer, 0.2, 0.9);
	const double Mu = Grip.Mu * Spec.TyreGrip;
	const double TractionMax = Mu * M * kG * Share;
	WheelSlip = 0.0;
	if (std::fabs(Drive) > TractionMax)
	{
		WheelSlip = Clamp01((std::fabs(Drive) - TractionMax) / TractionMax);
		Drive = Drive > 0.0 ? TractionMax : -TractionMax; // traction control trims the torque
	}
	const double Dir = SpeedMs > 0.05 ? 1.0 : (SpeedMs < -0.05 ? -1.0 : 0.0);
	// Brakes with ABS: never more than ~95% of the available friction.
	const double BrakeDemand = Clamp01(In.Brake) * Spec.MaxBrakeDecelG * kG;
	const double BrakeLimit = Mu * kG * 0.95;
	double BrakeDecel = (std::min)(BrakeDemand, BrakeLimit);
	if (BrakeDemand > BrakeLimit) WheelSlip = (std::max)(WheelSlip, 0.25); // ABS pulsing
	if (Spec.bElectric && Thr <= 0.0 && Dir != 0.0) BrakeDecel = (std::max)(BrakeDecel, (std::min)(1.2, BrakeLimit));
	if (In.bHandbrake)
	{
		BrakeDecel = (std::max)(BrakeDecel, 0.45 * Mu * kG);
		if (std::fabs(SpeedMs) > 1.0) WheelSlip = 1.0;
	}
	// Rolling resistance grows with speed (tyre deformation); rotating parts add effective mass,
	// most of it in the low gears.
	const double Kmh = std::fabs(SpeedMs) * 3.6;
	const double Rolling = Spec.RollingResistance * (1.0 + 0.3 * (Kmh / 100.0) * (Kmh / 100.0)) * M * kG;
	const double Resist = 0.5 * kAirDensity * Spec.CdA * SpeedMs * SpeedMs + Rolling;
	const double Overall = std::fabs(Ratio) * Spec.FinalDrive;
	const double MEff = M * (1.04 + 0.0025 * Overall * Overall);
	double Accel = Drive / MEff;
	if (Dir != 0.0)
	{
		const double Oppose = BrakeDecel + Resist / MEff;
		const double NewV = SpeedMs + (Accel - Dir * Oppose) * Dt;
		if (Dir * NewV < 0.0 && Dir * Accel <= Oppose) Accel = -SpeedMs / Dt; // stop instead of reversing
		else Accel -= Dir * Oppose;
	}
	else if (std::fabs(Drive) <= BrakeDecel * M + Rolling)
		Accel = -SpeedMs / Dt; // held by brakes / rolling resistance
	AccelMs2 = Accel;
	SpeedMs += Accel * Dt;
	DistanceM += std::fabs(SpeedMs) * Dt;

	// Energy use: positive engine output plus idle.
	const double Omega = Rpm * kTwoPi / 60.0;
	PowerKW = (std::max)(0.0, Torque) * Omega / 1000.0;
	FuelUsed += (PowerKW + Spec.AccessoryKW) * Spec.FuelPerKWh * Dt / 3600.0;
}

// ---------------------------------------------------------------------------------
void VehicleLights::RequestIndicator(IndicatorState S)
{
	if (S == IndicatorState::Hazard)
	{
		ToggleHazards();
		return;
	}
	Indicator = (Indicator == S) ? IndicatorState::Off : S;
	PeakSteer = 0.0;
	BlinkPhase = 0.0;
}

void VehicleLights::ToggleHazards()
{
	bHazard = !bHazard;
	BlinkPhase = 0.0;
}

bool VehicleLights::LeftLampOn() const
{
	return bLampLit && (bHazard || Indicator == IndicatorState::Left);
}
bool VehicleLights::RightLampOn() const
{
	return bLampLit && (bHazard || Indicator == IndicatorState::Right);
}

void VehicleLights::Tick(double Dt, double Steer, double Brake, int32_t Gear, double DecelMs2, const LightInputs& Env,
	bool bFrontLightsBroken)
{
	// 90 flashes per minute, 50% duty; the lamp lights at once on activation.
	if (bHazard || Indicator != IndicatorState::Off)
	{
		const bool bWas = bLampLit;
		BlinkPhase += Dt * 1.5;
		bLampLit = std::fmod(BlinkPhase, 1.0) < 0.5;
		if (BlinkPhase <= Dt * 1.5) bLampLit = true;
		if (bLampLit != bWas) ++Ticks;
	}
	else
		bLampLit = false;
	// Self-cancelling: after a turn in the indicated direction the wheel returns to centre.
	if (Indicator != IndicatorState::Off && !bHazard)
	{
		const double Toward = Indicator == IndicatorState::Left ? -Steer : Steer;
		PeakSteer = (std::max)(PeakSteer, Toward);
		if (PeakSteer > 0.35 && std::fabs(Steer) < 0.08)
		{
			Indicator = IndicatorState::Off;
			PeakSteer = 0.0;
		}
	}
	// Automatic headlights with a hold time against flicker (e.g. under bridges).
	const bool bDark = Env.SunElevationDeg < 3.0 || Env.VisibilityM < 1000.0 || Env.PrecipitationMmH > 0.5 || Env.bInTunnel;
	if (Mode == HeadMode::On) bHead = true;
	else if (Mode == HeadMode::Off) bHead = false;
	else if (bDark)
	{
		bHead = true;
		HeadHold = 4.0;
	}
	else if ((HeadHold -= Dt) <= 0.0)
		bHead = false;
	bFog = Mode != HeadMode::Off && Env.VisibilityM < 150.0;
	if (bFrontLightsBroken) bHead = bFog = false;
	// Brake lights also for strong regenerative/engine braking (EU rule: > 1.3 m/s^2).
	bBrake = Brake > 0.05 || DecelMs2 > 1.3;
	bReverse = Gear < 0;
}

// ---------------------------------------------------------------------------------
double VehicleDamage::ApplyImpact(double DeltaVMs, double DirX, double DirY, double ThresholdMs)
{
	if (DeltaVMs <= ThresholdMs) return 0.0;
	const double Amount = Clamp01((DeltaVMs - ThresholdMs) / 17.0);
	DamageZone Z;
	if (std::fabs(DirX) >= std::fabs(DirY)) Z = DirX < 0.0 ? DamageZone::Front : DamageZone::Rear;
	else Z = DirY < 0.0 ? DamageZone::Right : DamageZone::Left;
	double& Zv = Zones[size_t(Z)];
	Zv = Clamp01(Zv + Amount);
	EngineDamage = Clamp01(EngineDamage + Amount * (Z == DamageZone::Front ? 0.75 : 0.12));
	return Amount;
}

double VehicleDamage::Condition() const
{
	double Sum = 0.0;
	for (double Z : Zones) Sum += Z;
	return Clamp01(1.0 - 0.55 * EngineDamage - 0.45 * Sum / 4.0 * 2.0);
}

DamageEffects VehicleDamage::Effects(const VehicleSpec& S) const
{
	DamageEffects E;
	double Worst = 0.0, Sum = 0.0;
	for (double Z : Zones)
	{
		Worst = (std::max)(Worst, Z);
		Sum += Z;
	}
	E.PowerFactor = 1.0 - 0.75 * EngineDamage;
	E.TopSpeedFactor = 1.0 - 0.3 * Worst;
	E.SteeringPull = 0.14 * (Zones[size_t(DamageZone::Right)] - Zones[size_t(DamageZone::Left)]);
	E.bHeadlightsBroken = Zones[size_t(DamageZone::Front)] > 0.55;
	E.bTaillightsBroken = Zones[size_t(DamageZone::Rear)] > 0.55;
	E.SmokeLevel = SmoothStep(0.35, 0.9, EngineDamage);
	E.bOnFire = EngineDamage >= 0.97;
	E.bDriveable = EngineDamage < 0.97;
	if (Sum > 0.0 || EngineDamage > 0.0)
	{
		const double Fraction = 0.07 * Sum + 0.22 * EngineDamage;
		E.RepairCostCents = 15000 + int64_t(double(S.PriceCents) * Fraction / 100.0) * 100; // whole VC
	}
	return E;
}

void VehicleDamage::Repair()
{
	for (double& Z : Zones) Z = 0.0;
	EngineDamage = 0.0;
}

void VehicleDamage::Restore(const double InZones[4], double InEngine)
{
	for (size_t I = 0; I < 4; ++I) Zones[I] = Clamp01(InZones[I]);
	EngineDamage = Clamp01(InEngine);
}

// ---------------------------------------------------------------------------------
VehicleAudioParams ComputeAudio(const VehicleSpec& S, const Drivetrain& D, double Throttle, double LateralAccelMs2,
	const GripInfo& Grip, double Wetness)
{
	VehicleAudioParams A;
	const double V = std::fabs(D.GetSpeedMs());
	if (S.bElectric)
	{
		A.ElectricWhine = Clamp01(D.GetRpm() / S.RedlineRpm);
		A.EngineRpmNorm = 0.0;
	}
	else
		A.EngineRpmNorm = Clamp01((D.GetRpm() - S.IdleRpm) / (S.RedlineRpm - S.IdleRpm));
	A.EngineLoad = D.IsShifting() ? 0.0 : Clamp01(Throttle);
	const double Cornering = std::fabs(LateralAccelMs2) / (std::max)(0.05, Grip.Mu * kG);
	A.TyreSqueal = Clamp01((std::max)(D.GetWheelSlip(), SmoothStep(0.72, 1.0, Cornering))) * SmoothStep(1.0, 4.0, V);
	// Wet tyres hiss instead of squeal.
	A.TyreSqueal *= 1.0 - 0.6 * Clamp01(Wetness);
	A.RoadHiss = Clamp01(Wetness) * SmoothStep(2.0, 22.0, V);
	A.WindNoise = SmoothStep(12.0, 60.0, V);
	A.bShiftThump = D.IsShifting();
	return A;
}

double MaxCorneringSpeedMs(double RadiusM, double Mu)
{
	return std::sqrt((std::max)(0.0, Mu * kG * RadiusM));
}

MirrorCamera ComputeMirror(const double Eye[3], const double MirrorCenter[3], const double MirrorNormal[3], double MirrorWidthM)
{
	MirrorCamera C;
	double N[3] = {MirrorNormal[0], MirrorNormal[1], MirrorNormal[2]};
	const double Len = std::sqrt(N[0] * N[0] + N[1] * N[1] + N[2] * N[2]);
	for (double& X : N) X /= (Len > 0.0 ? Len : 1.0);
	const double D = (Eye[0] - MirrorCenter[0]) * N[0] + (Eye[1] - MirrorCenter[1]) * N[1] + (Eye[2] - MirrorCenter[2]) * N[2];
	double Dist = 0.0;
	for (int I = 0; I < 3; ++I)
	{
		C.Pos[I] = Eye[I] - 2.0 * D * N[I];
		C.Dir[I] = MirrorCenter[I] - C.Pos[I];
		Dist += C.Dir[I] * C.Dir[I];
	}
	Dist = std::sqrt(Dist);
	for (double& X : C.Dir) X /= (Dist > 0.0 ? Dist : 1.0);
	C.FovDeg = RadToDeg(2.0 * std::atan(0.5 * MirrorWidthM / (std::max)(Dist, 0.05)));
	return C;
}

Dashboard BuildDashboard(const VehicleSpec& S, const Drivetrain& D, const VehicleLights& L, const VehicleDamage& Dmg,
	double FuelUsedTotal, double OdometerStartKm, bool bHandbrake)
{
	Dashboard B;
	B.SpeedKmh = int32_t(std::lround(std::fabs(D.GetSpeedMs()) * 3.6));
	B.Rpm = S.bElectric ? 0 : int32_t(std::lround(D.GetRpm() / 50.0) * 50);
	B.Gear = D.GearLetter();
	B.FuelFraction = Clamp01(1.0 - FuelUsedTotal / S.FuelTankL);
	B.OdometerKm = OdometerStartKm + D.GetDistanceM() / 1000.0;
	B.bLeft = L.LeftLampOn();
	B.bRight = L.RightLampOn();
	B.bHeadlights = L.HeadlightsOn();
	B.bHighBeam = L.HighBeamOn();
	B.bFog = L.FogLightsOn();
	B.bCheckEngine = Dmg.Engine() > 0.3;
	B.bLowFuel = B.FuelFraction < 0.12;
	B.bHandbrake = bHandbrake;
	B.bTractionControl = D.GetWheelSlip() > 0.05;
	B.bElectric = S.bElectric;
	// Range from the measured consumption, or a nominal 90 km/h cruise until enough is driven.
	double PerKm;
	if (D.GetDistanceM() > 2000.0) PerKm = D.GetFuelUsed() / (D.GetDistanceM() / 1000.0);
	else
	{
		const double V = (S.MaxSpeedKmh > 0.0 ? (std::min)(90.0, S.MaxSpeedKmh * 0.9) : 90.0) / 3.6;
		const double Kmh = V * 3.6;
		const double Rolling = S.RollingResistance * (1.0 + 0.3 * (Kmh / 100.0) * (Kmh / 100.0)) * S.MassKg * kG;
		const double P = (0.5 * kAirDensity * S.CdA * V * V * V + Rolling * V) / 1000.0 / S.DrivetrainEfficiency + S.AccessoryKW;
		PerKm = P * S.FuelPerKWh / (V * 3.6);
	}
	const double Left = (std::max)(0.0, S.FuelTankL - FuelUsedTotal);
	char Buf[32];
	std::snprintf(Buf, sizeof(Buf), "%d km", int(Left / (std::max)(PerKm, 1e-4)));
	B.Range = Buf;
	return B;
}
} // namespace genesis
