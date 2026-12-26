// Vehicle systems of METROPOLIS that do not depend on Unreal: drivetrain and gearbox,
// weather-dependent tyre grip, lights and indicators, collision damage per zone,
// tyre and engine audio parameters, mirror geometry and the dashboard read-out.
//
// In the game, Chaos Vehicles does the rigid-body physics. This module supplies what
// Chaos does not model (grip from the weather, lights, indicators, damage effects,
// dashboard, sound parameters) and a longitudinal drivetrain model that is used for
// the tests below, for AI vehicles and to derive the Chaos gear ratios and torque curve.
#pragma once

#include "Genesis/Common.h"
#include "Genesis/Weather.h"
#include <string>
#include <vector>

namespace genesis
{
enum class VehicleClass : uint8_t { Sedan, SportsCar, Supercar, Electric, Van, Truck, Bus, Count };
enum class DriveLayout : uint8_t { FrontWheel, RearWheel, AllWheel };
const char* VehicleClassName(VehicleClass C);

struct VehicleSpec
{
	std::string Id;          // economy / save id, e.g. "vehicle.zenvo_city"
	std::string Name;        // display name (fictional brands only)
	VehicleClass Class = VehicleClass::Sedan;
	double MassKg = 1450.0;
	double PeakTorqueNm = 320.0;
	double PeakTorqueRpm = 2500.0;
	double IdleRpm = 800.0;
	double RedlineRpm = 6500.0;
	std::vector<double> GearRatios = {3.6, 2.1, 1.4, 1.05, 0.84, 0.68}; // forward gears
	double ReverseRatio = 3.4;
	double FinalDrive = 3.7;
	double DrivetrainEfficiency = 0.9;
	double WheelRadiusM = 0.33;
	double CdA = 0.68;                 // drag coefficient x frontal area (m^2)
	double RollingResistance = 0.012;
	double DrivenAxleShare = 0.6;      // static fraction of weight on the driven axle (AWD: ignored)
	DriveLayout Layout = DriveLayout::FrontWheel;
	double TyreGrip = 1.0;             // tyre compound factor (performance tyres > 1)
	double MaxSpeedKmh = 0.0;          // electronic governor (trucks, buses); 0 = none
	double AccessoryKW = 1.5;          // alternator, climate control, pumps
	double MaxBrakeDecelG = 1.0;       // brake system limit on a perfect surface
	double ShiftTimeS = 0.25;
	bool bElectric = false;            // single speed, no idle, regen braking
	double FuelTankL = 55.0;           // battery kWh when electric
	double FuelPerKWh = 0.34;          // litres per kWh of engine output, part-load average (EV: battery kWh per kWh)
	int32_t Seats = 5;
	double LengthM = 4.6;
	int64_t PriceCents = 0;
};

// The built-in fleet (fictional makes and models).
const std::vector<VehicleSpec>& StandardFleet();
const VehicleSpec* FindVehicle(const std::string& Id); // "vehicle.zenvo_city" or "zenvo_city"; nullptr if unknown
std::string ValidateSpec(const VehicleSpec& S);

// Engine torque (Nm) at the given rpm and throttle 0..1.
double EngineTorqueNm(const VehicleSpec& S, double Rpm, double Throttle);

// ---------------------------------------------------------------------------------
// Tyre grip from the weather. 1.0 = dry asphalt with good tyres.
struct GripInfo
{
	double Mu = 1.0;             // friction coefficient
	double AquaplaningRisk = 0.0; // 0..1, grows with standing water and speed
	const char* Surface = "droog";
};
GripInfo SurfaceGrip(const WeatherState& W, double SpeedMs);

// ---------------------------------------------------------------------------------
struct DriveInput
{
	double Throttle = 0.0; // 0..1
	double Brake = 0.0;    // 0..1
	double Steer = 0.0;    // -1 (left) .. 1 (right)
	bool bHandbrake = false;
	bool bReverseRequest = false; // hold brake at standstill + this to engage reverse
	int32_t ManualShift = 0;      // +1 / -1 for a manual shift request this tick
};

enum class GearMode : uint8_t { Automatic, Manual };

// Longitudinal drivetrain + gearbox. Gear: -1 reverse, 0 neutral, 1..N forward.
class Drivetrain
{
public:
	explicit Drivetrain(const VehicleSpec& InSpec) : Spec(InSpec) {}
	void Tick(double Dt, const DriveInput& In, const GripInfo& Grip, double PowerFactor = 1.0);

	double GetSpeedMs() const { return SpeedMs; }
	void SetSpeedMs(double V) { SpeedMs = V; }
	double GetRpm() const { return Rpm; }
	int32_t GetGear() const { return Gear; }
	char GearLetter() const; // 'R', 'N', '1'..'9' (EV: 'D')
	double GetAccelMs2() const { return AccelMs2; }
	double GetWheelSlip() const { return WheelSlip; } // 0..1 (spin or lock)
	bool IsShifting() const { return ShiftTimer > 0.0; }
	int32_t GetShiftCount() const { return ShiftCount; }
	double GetDistanceM() const { return DistanceM; }
	double GetFuelUsed() const { return FuelUsed; }
	double GetEnginePowerKW() const { return PowerKW; }
	GearMode Mode = GearMode::Automatic;

private:
	double WheelRpmToEngine(int32_t G) const;
	const VehicleSpec& Spec;
	double SpeedMs = 0.0;
	double Rpm = 800.0;
	int32_t Gear = 1;
	double ShiftTimer = 0.0;
	int32_t PendingGear = 1;
	double AccelMs2 = 0.0;
	double WheelSlip = 0.0;
	int32_t ShiftCount = 0;
	double DistanceM = 0.0;
	double FuelUsed = 0.0;
	double PowerKW = 0.0;
	double SinceShift = 10.0;
};

// ---------------------------------------------------------------------------------
// Lights and indicators.
enum class IndicatorState : uint8_t { Off, Left, Right, Hazard };

struct LightInputs
{
	double SunElevationDeg = 30.0;
	double VisibilityM = 30000.0;
	double PrecipitationMmH = 0.0;
	bool bInTunnel = false;
};

class VehicleLights
{
public:
	enum class HeadMode : uint8_t { Auto, On, Off };
	HeadMode Mode = HeadMode::Auto;
	bool bHighBeam = false;

	// Indicator stalk: requesting the active side again cancels it.
	void RequestIndicator(IndicatorState S);
	void ToggleHazards();
	// Steer is -1..1; Dt in s. Brake 0..1, Gear as Drivetrain, decel in m/s^2 (positive).
	void Tick(double Dt, double Steer, double Brake, int32_t Gear, double DecelMs2, const LightInputs& Env,
		bool bFrontLightsBroken);

	IndicatorState GetIndicator() const { return bHazard ? IndicatorState::Hazard : Indicator; }
	bool LeftLampOn() const;  // blinking output (also for the dashboard tell-tale)
	bool RightLampOn() const;
	bool HeadlightsOn() const { return bHead; }
	bool HighBeamOn() const { return bHead && bHighBeam; }
	bool BrakeLightsOn() const { return bBrake; }
	bool ReverseLightsOn() const { return bReverse; }
	bool FogLightsOn() const { return bFog; }
	int32_t TickCount() const { return Ticks; } // relay clicks since start (for the audio)

private:
	IndicatorState Indicator = IndicatorState::Off;
	bool bHazard = false;
	double BlinkPhase = 0.0;
	bool bLampLit = false;
	double PeakSteer = 0.0; // for self-cancelling
	bool bHead = false, bBrake = false, bReverse = false, bFog = false;
	double HeadHold = 0.0;
	int32_t Ticks = 0;
};

// ---------------------------------------------------------------------------------
// Damage per zone. Impacts are given in vehicle space (+X forward, +Y right).
enum class DamageZone : uint8_t { Front, Rear, Left, Right, Count };

struct DamageEffects
{
	double PowerFactor = 1.0;    // engine output multiplier
	double SteeringPull = 0.0;   // -1..1 constant steering offset from bent suspension
	double TopSpeedFactor = 1.0;
	bool bHeadlightsBroken = false;
	bool bTaillightsBroken = false;
	double SmokeLevel = 0.0;     // 0..1 (engine)
	bool bOnFire = false;
	bool bDriveable = true;
	int64_t RepairCostCents = 0;
};

class VehicleDamage
{
public:
	// DeltaV: speed change of the impact in m/s; Direction: unit impact normal pointing INTO the car.
	// Returns damage dealt (0..1 of a zone).
	double ApplyImpact(double DeltaVMs, double DirX, double DirY, double ThresholdMs = 2.5);
	double Zone(DamageZone Z) const { return Zones[size_t(Z)]; }
	double Engine() const { return EngineDamage; }
	double Condition() const; // 1 new .. 0 wreck
	DamageEffects Effects(const VehicleSpec& S) const;
	void Repair();
	void Restore(const double InZones[4], double InEngine);

private:
	double Zones[size_t(DamageZone::Count)] = {0, 0, 0, 0};
	double EngineDamage = 0.0;
};

// ---------------------------------------------------------------------------------
// Audio parameters (fed to MetaSounds).
struct VehicleAudioParams
{
	double EngineRpmNorm = 0.0;  // 0..1 idle..redline
	double EngineLoad = 0.0;     // 0..1
	double TyreSqueal = 0.0;     // 0..1 from slip and cornering
	double RoadHiss = 0.0;       // 0..1 wet-road noise
	double WindNoise = 0.0;      // 0..1
	double ElectricWhine = 0.0;  // 0..1 (EV only)
	bool bShiftThump = false;
};
VehicleAudioParams ComputeAudio(const VehicleSpec& S, const Drivetrain& D, double Throttle, double LateralAccelMs2,
	const GripInfo& Grip, double Wetness);

// Lateral grip demand: v^2 / R against Mu * g.
double MaxCorneringSpeedMs(double RadiusM, double Mu);

// ---------------------------------------------------------------------------------
// Mirrors: virtual camera for a planar mirror (vehicle space, metres).
struct MirrorCamera
{
	double Pos[3] = {0, 0, 0};  // virtual eye (the real eye reflected in the mirror plane)
	double Dir[3] = {0, 0, 0};  // view direction through the mirror centre
	double FovDeg = 20.0;
};
MirrorCamera ComputeMirror(const double Eye[3], const double MirrorCenter[3], const double MirrorNormal[3],
	double MirrorWidthM);

// ---------------------------------------------------------------------------------
struct Dashboard
{
	int32_t SpeedKmh = 0;
	int32_t Rpm = 0;
	char Gear = 'N';
	double FuelFraction = 1.0;  // or battery state of charge
	double OdometerKm = 0.0;
	bool bLeft = false, bRight = false, bHeadlights = false, bHighBeam = false, bFog = false;
	bool bCheckEngine = false, bLowFuel = false, bHandbrake = false, bTractionControl = false;
	bool bElectric = false;
	std::string Range;          // e.g. "312 km"
};
Dashboard BuildDashboard(const VehicleSpec& S, const Drivetrain& D, const VehicleLights& L,
	const VehicleDamage& Dmg, double FuelUsedTotal, double OdometerStartKm, bool bHandbrake);
} // namespace genesis
