// STATUS: not compiled (see header).
#include "GenesisVehicleSystemsComponent.h"

#include "GenesisTypes.h"
#include "GenesisWorldSubsystem.h"
#include "ChaosWheeledVehicleMovementComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "WheeledVehiclePawn.h"

UGenesisVehicleSystemsComponent::UGenesisVehicleSystemsComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics; // after input, before Chaos steps
}

USceneCaptureComponent2D* UGenesisVehicleSystemsComponent::MakeMirror(const TCHAR* Name, UTextureRenderTarget2D* Target)
{
	if (!Target || !GetOwner()) return nullptr;
	USceneCaptureComponent2D* C = NewObject<USceneCaptureComponent2D>(GetOwner(), Name);
	C->SetupAttachment(GetOwner()->GetRootComponent());
	C->TextureTarget = Target;
	C->bCaptureEveryFrame = false; // captured at MirrorUpdateHz
	C->bCaptureOnMovement = false;
	C->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
	C->ShowFlags.SetMotionBlur(false);
	C->RegisterComponent();
	return C;
}

void UGenesisVehicleSystemsComponent::BeginPlay()
{
	Super::BeginPlay();
	const genesis::VehicleSpec* Found = genesis::FindVehicle(GenesisConv::ToStd(SpecId.ToString()));
	if (!Found)
	{
		UE_LOG(LogTemp, Warning, TEXT("Unknown vehicle spec %s, using %s"), *SpecId.ToString(), UTF8_TO_TCHAR(genesis::StandardFleet().front().Id.c_str()));
		Found = &genesis::StandardFleet().front(); // never null: the built-in fleet is not empty (tested)
	}
	Spec = *Found;
	Engine = MakeUnique<genesis::Drivetrain>(Spec);
	// One source of truth: Chaos gets the gearbox, torque curve and mass of the GenesisCore spec,
	// so its gear and rpm match the dashboard model.
	if (AWheeledVehiclePawn* Pawn = Cast<AWheeledVehiclePawn>(GetOwner()))
	{
		if (UChaosWheeledVehicleMovementComponent* Chaos = Cast<UChaosWheeledVehicleMovementComponent>(Pawn->GetVehicleMovementComponent()))
		{
			Chaos->Mass = float(Spec.MassKg);
			Chaos->TransmissionSetup.bUseAutomaticGears = true;
			Chaos->TransmissionSetup.ForwardGearRatios.Reset();
			for (double R : Spec.GearRatios) Chaos->TransmissionSetup.ForwardGearRatios.Add(float(R));
			Chaos->TransmissionSetup.ReverseGearRatios = {float(Spec.ReverseRatio)};
			Chaos->TransmissionSetup.FinalRatio = float(Spec.FinalDrive);
			Chaos->TransmissionSetup.GearChangeTime = float(Spec.ShiftTimeS);
			Chaos->EngineSetup.MaxTorque = float(Spec.PeakTorqueNm);
			Chaos->EngineSetup.MaxRPM = float(Spec.RedlineRpm);
			Chaos->EngineSetup.EngineIdleRPM = float(Spec.IdleRpm);
			FRichCurve* Curve = Chaos->EngineSetup.TorqueCurve.GetRichCurve();
			Curve->Reset();
			for (double Rpm = 0.0; Rpm <= Spec.RedlineRpm + 1.0; Rpm += Spec.RedlineRpm / 16.0)
				Curve->AddKey(float(Rpm), float(genesis::EngineTorqueNm(Spec, FMath::Max(Rpm, Spec.IdleRpm), 1.0) / Spec.PeakTorqueNm));
			Chaos->RecreatePhysicsState(); // the vehicle simulation reads its setup when the physics state is created
		}
	}
	LeftCapture = MakeMirror(TEXT("MirrorLeft"), LeftMirrorTarget);
	RightCapture = MakeMirror(TEXT("MirrorRight"), RightMirrorTarget);
	RearCapture = MakeMirror(TEXT("MirrorRear"), RearMirrorTarget);
	// Indicator lamps at the four corners (amber), sized from the spec's length.
	const double HalfL = Spec.LengthM * 50.0;
	const FVector Corners[4] = {{HalfL, -80.0, 70.0}, {-HalfL, -80.0, 85.0}, {HalfL, 80.0, 70.0}, {-HalfL, 80.0, 85.0}};
	for (int32 I = 0; I < 4; ++I)
	{
		UPointLightComponent* L = NewObject<UPointLightComponent>(GetOwner());
		L->SetupAttachment(GetOwner()->GetRootComponent());
		L->SetRelativeLocation(Corners[I]);
		L->SetLightColor(FLinearColor(1.f, 0.55f, 0.05f));
		L->SetIntensityUnits(ELightUnits::Candelas);
		L->SetIntensity(60.f);
		L->SetAttenuationRadius(400.f);
		L->SetCastShadows(false);
		L->SetVisibility(false);
		L->RegisterComponent();
		IndicatorLamps.Add(L);
	}
}

void UGenesisVehicleSystemsComponent::SetInputs(float Throttle, float Brake, float Steer, bool bHandbrake)
{
	Input.Throttle = FMath::Clamp(Throttle, 0.f, 1.f);
	Input.Brake = FMath::Clamp(Brake, 0.f, 1.f);
	Input.Steer = FMath::Clamp(Steer, -1.f, 1.f);
	Input.bHandbrake = bHandbrake;
}

void UGenesisVehicleSystemsComponent::IndicatorLeft() { Lights.RequestIndicator(genesis::IndicatorState::Left); }
void UGenesisVehicleSystemsComponent::IndicatorRight() { Lights.RequestIndicator(genesis::IndicatorState::Right); }
void UGenesisVehicleSystemsComponent::ToggleHazards() { Lights.ToggleHazards(); }
void UGenesisVehicleSystemsComponent::ToggleHighBeam() { Lights.bHighBeam = !Lights.bHighBeam; }

void UGenesisVehicleSystemsComponent::CycleHeadlightMode()
{
	using M = genesis::VehicleLights::HeadMode;
	Lights.Mode = Lights.Mode == M::Auto ? M::On : (Lights.Mode == M::On ? M::Off : M::Auto);
}

void UGenesisVehicleSystemsComponent::ApplyImpact(double DeltaVMs, double DirForward, double DirRight)
{
	// GenesisCore damage zones use X forward, Y left: Unreal's Y points right.
	Damage.ApplyImpact(DeltaVMs, DirForward, -DirRight);
}

void UGenesisVehicleSystemsComponent::Repair()
{
	Damage.Repair();
}

void UGenesisVehicleSystemsComponent::ApplyToChaos(const genesis::GripInfo& Grip, const genesis::DamageEffects& Fx)
{
	AWheeledVehiclePawn* Pawn = Cast<AWheeledVehiclePawn>(GetOwner());
	UChaosWheeledVehicleMovementComponent* Chaos = Pawn ? Cast<UChaosWheeledVehicleMovementComponent>(Pawn->GetVehicleMovementComponent()) : nullptr;
	if (!Chaos) return;
	// Tyre friction: road surface (rain, aquaplaning, snow, ice) times the tyre compound.
	const float Friction = float(Grip.Mu * Spec.TyreGrip);
	for (int32 W = 0; W < Chaos->WheelSetups.Num(); ++W) Chaos->SetWheelFrictionMultiplier(W, Friction);
	// Engine output from the GenesisCore torque curve, reduced by engine damage.
	Chaos->SetMaxEngineTorque(float(Spec.PeakTorqueNm * Fx.PowerFactor));
	// Governor (trucks, buses) and damage top-speed limit; steering pull from bent suspension.
	const double TopKmh = (Spec.MaxSpeedKmh > 0.0 ? Spec.MaxSpeedKmh : 1e9) * Fx.TopSpeedFactor;
	const double SpeedKmh = FMath::Abs(Chaos->GetForwardSpeed()) * 0.036;
	Chaos->SetThrottleInput(SpeedKmh > TopKmh ? 0.f : float(Input.Throttle));
	Chaos->SetSteeringInput(FMath::Clamp(float(Input.Steer + Fx.SteeringPull * 0.08), -1.f, 1.f));
}

void UGenesisVehicleSystemsComponent::ApplyToMaterials()
{
	AWheeledVehiclePawn* Pawn = Cast<AWheeledVehiclePawn>(GetOwner());
	if (!Pawn || !Pawn->GetMesh()) return;
	USkeletalMeshComponent* Mesh = Pawn->GetMesh();
	Mesh->SetScalarParameterValueOnMaterials(TEXT("Headlights"), Lights.HeadlightsOn() ? (Lights.HighBeamOn() ? 2.f : 1.f) : 0.f);
	Mesh->SetScalarParameterValueOnMaterials(TEXT("BrakeLights"), Lights.BrakeLightsOn() ? 1.f : 0.f);
	Mesh->SetScalarParameterValueOnMaterials(TEXT("ReverseLights"), Lights.ReverseLightsOn() ? 1.f : 0.f);
	Mesh->SetScalarParameterValueOnMaterials(TEXT("FogLights"), Lights.FogLightsOn() ? 1.f : 0.f);
	Mesh->SetScalarParameterValueOnMaterials(TEXT("IndicatorLeft"), Lights.LeftLampOn() ? 1.f : 0.f);
	Mesh->SetScalarParameterValueOnMaterials(TEXT("IndicatorRight"), Lights.RightLampOn() ? 1.f : 0.f);
	const genesis::DamageEffects Fx = Damage.Effects(Spec);
	Mesh->SetScalarParameterValueOnMaterials(TEXT("Damage"), float(1.0 - Damage.Condition()));
	Mesh->SetScalarParameterValueOnMaterials(TEXT("Smoke"), float(Fx.SmokeLevel));
	for (int32 I = 0; I < IndicatorLamps.Num(); ++I) IndicatorLamps[I]->SetVisibility(I < 2 ? Lights.LeftLampOn() : Lights.RightLampOn());
}

void UGenesisVehicleSystemsComponent::UpdateMirrors(float DeltaTime)
{
	if (MirrorUpdateHz <= 0.f) return;
	MirrorTimer -= DeltaTime;
	if (MirrorTimer > 0.f) return;
	MirrorTimer = 1.f / MirrorUpdateHz;
	const double Eye[3] = {-0.15, -0.38, 1.18}; // driver eye, metres, vehicle space (left-hand drive)
	struct FM { USceneCaptureComponent2D* Capture; FVector Pos; double Width; };
	const FM Mirrors[3] = {{LeftCapture, LeftMirror, 0.18}, {RightCapture, RightMirror, 0.18}, {RearCapture, RearMirror, 0.26}};
	for (const FM& M : Mirrors)
	{
		if (!M.Capture) continue;
		const double C[3] = {M.Pos.X / 100.0, M.Pos.Y / 100.0, M.Pos.Z / 100.0};
		// A mirror is adjusted so the driver sees straight back: its normal halves the angle between
		// the direction to the eye and the rearward direction.
		FVector ToEye = (FVector(Eye[0], Eye[1], Eye[2]) - FVector(C[0], C[1], C[2])).GetSafeNormal();
		const FVector N3 = (ToEye + FVector(-1.0, 0.0, 0.0)).GetSafeNormal();
		const double N[3] = {N3.X, N3.Y, N3.Z};
		const genesis::MirrorCamera Cam = genesis::ComputeMirror(Eye, C, N, M.Width);
		M.Capture->SetRelativeLocation(FVector(Cam.Pos[0], Cam.Pos[1], Cam.Pos[2]) * 100.0);
		M.Capture->SetRelativeRotation(FVector(Cam.Dir[0], Cam.Dir[1], Cam.Dir[2]).Rotation());
		M.Capture->FOVAngle = float(Cam.FovDeg);
		M.Capture->CaptureScene(); // the mirror material flips U (a mirror image is reversed)
	}
}

void UGenesisVehicleSystemsComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	AWheeledVehiclePawn* Pawn = Cast<AWheeledVehiclePawn>(GetOwner());
	UChaosWheeledVehicleMovementComponent* Chaos = Pawn ? Cast<UChaosWheeledVehicleMovementComponent>(Pawn->GetVehicleMovementComponent()) : nullptr;
	const UGenesisWorldSubsystem* WorldSys = GetWorld()->GetSubsystem<UGenesisWorldSubsystem>();
	if (!Engine || !Chaos || !WorldSys || DeltaTime <= 0.f) return;

	const double SpeedMs = Chaos->GetForwardSpeed() / 100.0;
	const genesis::WeatherState& Weather = WorldSys->GetWeather().GetState();
	const genesis::GripInfo Grip = genesis::SurfaceGrip(Weather, FMath::Abs(SpeedMs));
	const genesis::DamageEffects Fx = Damage.Effects(Spec);

	// The gearbox and engine follow the real (Chaos) speed: rpm, gear, fuel and shift timing.
	Engine->SetSpeedMs(FMath::Abs(SpeedMs));
	Engine->Tick(DeltaTime, Input, Grip, Fx.PowerFactor);
	ApplyToChaos(Grip, Fx);

	const double Decel = FMath::Max(0.0, (PrevSpeedMs - SpeedMs) / DeltaTime);
	PrevSpeedMs = SpeedMs;
	genesis::LightInputs Env;
	Env.SunElevationDeg = WorldSys->GetClock().GetSun().ElevationDeg;
	Env.VisibilityM = Weather.VisibilityM;
	Env.PrecipitationMmH = Weather.PrecipitationMmH;
	Lights.Tick(DeltaTime, Input.Steer, Input.Brake, Engine->GetGear(), Decel, Env, Damage.Zone(genesis::DamageZone::Front) > 0.8);
	ApplyToMaterials();

	const double YawRate = Pawn->GetMesh() ? Pawn->GetMesh()->GetPhysicsAngularVelocityInRadians().Z : 0.0;
	Audio = genesis::ComputeAudio(Spec, *Engine, Input.Throttle, SpeedMs * YawRate, Grip, Weather.SurfaceWetness);

	const genesis::Dashboard D = genesis::BuildDashboard(Spec, *Engine, Lights, Damage, Engine->GetFuelUsed(), OdometerStartKm, Input.bHandbrake);
	Dash.SpeedKmh = D.SpeedKmh;
	Dash.Rpm = D.Rpm;
	Dash.Gear = FString::Printf(TEXT("%c"), D.Gear);
	Dash.Fuel = float(D.FuelFraction);
	Dash.OdometerKm = float(D.OdometerKm);
	Dash.Range = GenesisConv::ToF(D.Range);
	Dash.bLeft = D.bLeft;
	Dash.bRight = D.bRight;
	Dash.bHeadlights = D.bHeadlights;
	Dash.bHighBeam = D.bHighBeam;
	Dash.bFog = D.bFog;
	Dash.bCheckEngine = D.bCheckEngine;
	Dash.bLowFuel = D.bLowFuel;
	Dash.bElectric = D.bElectric;
	Dash.Surface = UTF8_TO_TCHAR(Grip.Surface);

	UpdateMirrors(DeltaTime);
}
