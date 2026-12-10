#include "GenesisVehiclePawn.h"

#include "ChaosWheeledVehicleMovementComponent.h"
#include "GenesisCharacter.h"
#include "GenesisInputSubsystem.h"
#include "GenesisWorldSubsystem.h"
#include "Camera/CameraComponent.h"
#include "Components/AudioComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "EnhancedInputComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputActionValue.h"
#include "Sound/SoundBase.h"

AGenesisVehiclePawn::AGenesisVehiclePawn(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryActorTick.bCanEverTick = true;

	ChaseArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("ChaseArm"));
	ChaseArm->SetupAttachment(GetMesh());
	ChaseArm->TargetArmLength = 650.f;
	ChaseArm->SocketOffset = FVector(0.f, 0.f, 120.f);
	ChaseArm->SetRelativeRotation(FRotator(-10.f, 0.f, 0.f));
	ChaseArm->bInheritPitch = false;
	ChaseArm->bInheritRoll = false;
	ChaseArm->bEnableCameraLag = true;
	ChaseArm->bEnableCameraRotationLag = true;
	ChaseArm->CameraLagSpeed = 8.f;
	ChaseArm->CameraRotationLagSpeed = 6.f;

	ChaseCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("ChaseCamera"));
	ChaseCamera->SetupAttachment(ChaseArm, USpringArmComponent::SocketName);
	ChaseCamera->FieldOfView = 80.f;

	InteriorCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("InteriorCamera"));
	InteriorCamera->SetupAttachment(GetMesh());
	InteriorCamera->SetRelativeLocation(DriverEyeOffset);
	InteriorCamera->FieldOfView = 75.f;
	InteriorCamera->SetAutoActivate(false);

	auto MakeHeadlight = [this](const TCHAR* Name, float Side) {
		USpotLightComponent* L = CreateDefaultSubobject<USpotLightComponent>(Name);
		L->SetupAttachment(GetMesh());
		L->SetRelativeLocation(FVector(220.f, Side * 70.f, 70.f));
		L->SetRelativeRotation(FRotator(-4.f, 0.f, 0.f));
		// Constructor: assign properties directly (setters expect a registered component).
		L->IntensityUnits = ELightUnits::Candelas;
		L->Intensity = 25000.f;
		L->AttenuationRadius = 6000.f;
		L->InnerConeAngle = 12.f;
		L->OuterConeAngle = 34.f;
		L->LightColor = FColor(255, 245, 230);
		L->SetVisibility(false);
		return L;
	};
	HeadlightLeft = MakeHeadlight(TEXT("HeadlightLeft"), -1.f);
	HeadlightRight = MakeHeadlight(TEXT("HeadlightRight"), 1.f);

	auto MakeBrakeLight = [this](const TCHAR* Name, float Side) {
		UPointLightComponent* L = CreateDefaultSubobject<UPointLightComponent>(Name);
		L->SetupAttachment(GetMesh());
		L->SetRelativeLocation(FVector(-225.f, Side * 65.f, 85.f));
		L->IntensityUnits = ELightUnits::Candelas;
		L->Intensity = 30.f;
		L->AttenuationRadius = 300.f;
		L->LightColor = FColor(255, 6, 3);
		L->CastShadows = false;
		L->SetVisibility(false);
		return L;
	};
	BrakeLightLeft = MakeBrakeLight(TEXT("BrakeLightLeft"), -1.f);
	BrakeLightRight = MakeBrakeLight(TEXT("BrakeLightRight"), 1.f);

	EngineAudio = CreateDefaultSubobject<UAudioComponent>(TEXT("EngineAudio"));
	EngineAudio->SetupAttachment(GetMesh());
	EngineAudio->bAutoActivate = false;
}

UChaosWheeledVehicleMovementComponent* AGenesisVehiclePawn::GetChaos() const
{
	return Cast<UChaosWheeledVehicleMovementComponent>(GetVehicleMovementComponent());
}

void AGenesisVehiclePawn::BeginPlay()
{
	Super::BeginPlay();
	InteriorCamera->SetRelativeLocation(DriverEyeOffset);
	if (UChaosWheeledVehicleMovementComponent* Chaos = GetChaos())
	{
		BaseMaxTorque = Chaos->EngineSetup.MaxTorque;
	}
	GetMesh()->SetNotifyRigidBodyCollision(true);
	GetMesh()->OnComponentHit.AddDynamic(this, &AGenesisVehiclePawn::OnVehicleHit);
	if (EngineSound)
	{
		EngineAudio->SetSound(EngineSound);
		EngineAudio->Play();
	}
}

void AGenesisVehiclePawn::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	const UGenesisInputSubsystem* Actions = GetGameInstance() ? GetGameInstance()->GetSubsystem<UGenesisInputSubsystem>() : nullptr;
	if (!Input || !Actions) return;

	Input->BindAction(Actions->Throttle, ETriggerEvent::Triggered, this, &AGenesisVehiclePawn::OnThrottle);
	Input->BindAction(Actions->Throttle, ETriggerEvent::Completed, this, &AGenesisVehiclePawn::OnThrottle);
	Input->BindAction(Actions->Brake, ETriggerEvent::Triggered, this, &AGenesisVehiclePawn::OnBrake);
	Input->BindAction(Actions->Brake, ETriggerEvent::Completed, this, &AGenesisVehiclePawn::OnBrake);
	Input->BindAction(Actions->Steer, ETriggerEvent::Triggered, this, &AGenesisVehiclePawn::OnSteer);
	Input->BindAction(Actions->Steer, ETriggerEvent::Completed, this, &AGenesisVehiclePawn::OnSteer);
	Input->BindAction(Actions->Handbrake, ETriggerEvent::Started, this, &AGenesisVehiclePawn::OnHandbrakeStarted);
	Input->BindAction(Actions->Handbrake, ETriggerEvent::Completed, this, &AGenesisVehiclePawn::OnHandbrakeCompleted);
	Input->BindAction(Actions->Look, ETriggerEvent::Triggered, this, &AGenesisVehiclePawn::OnLook);
	Input->BindAction(Actions->ToggleView, ETriggerEvent::Started, this, &AGenesisVehiclePawn::OnToggleView);
	Input->BindAction(Actions->EnterExit, ETriggerEvent::Started, this, &AGenesisVehiclePawn::OnEnterExit);
	Input->BindAction(Actions->Headlights, ETriggerEvent::Started, this, &AGenesisVehiclePawn::OnHeadlights);
}

void AGenesisVehiclePawn::OnThrottle(const FInputActionValue& Value)
{
	ThrottleInput = Condition > 0.f ? Value.Get<float>() : 0.f;
	if (UChaosWheeledVehicleMovementComponent* Chaos = GetChaos()) Chaos->SetThrottleInput(ThrottleInput);
}

void AGenesisVehiclePawn::OnBrake(const FInputActionValue& Value)
{
	BrakeInput = Value.Get<float>();
	if (UChaosWheeledVehicleMovementComponent* Chaos = GetChaos()) Chaos->SetBrakeInput(BrakeInput);
}

void AGenesisVehiclePawn::OnSteer(const FInputActionValue& Value)
{
	if (UChaosWheeledVehicleMovementComponent* Chaos = GetChaos()) Chaos->SetSteeringInput(Value.Get<float>());
}

void AGenesisVehiclePawn::OnHandbrakeStarted()
{
	if (UChaosWheeledVehicleMovementComponent* Chaos = GetChaos()) Chaos->SetHandbrakeInput(true);
}

void AGenesisVehiclePawn::OnHandbrakeCompleted()
{
	if (UChaosWheeledVehicleMovementComponent* Chaos = GetChaos()) Chaos->SetHandbrakeInput(false);
}

void AGenesisVehiclePawn::OnLook(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	LookYaw = FMath::Clamp(LookYaw + Axis.X, -150.f, 150.f);
	LookPitch = FMath::Clamp(LookPitch + Axis.Y, -40.f, 30.f);
	LookIdle = 0.f;
}

void AGenesisVehiclePawn::OnToggleView()
{
	bInteriorView = !bInteriorView;
	InteriorCamera->SetActive(bInteriorView);
	ChaseCamera->SetActive(!bInteriorView);
}

void AGenesisVehiclePawn::OnHeadlights()
{
	LightMode = LightMode == EGenesisLightMode::Auto ? EGenesisLightMode::On : LightMode == EGenesisLightMode::On ? EGenesisLightMode::Off : EGenesisLightMode::Auto;
}

bool AGenesisVehiclePawn::EnterVehicle(AGenesisCharacter* Character)
{
	if (!Character || HasDriver()) return false;
	AController* C = Character->GetController();
	if (!C) return false;
	Driver = Character;
	Character->GetCharacterMovement()->DisableMovement();
	Character->SetActorEnableCollision(false);
	Character->SetActorHiddenInGame(true);
	Character->AttachToActor(this, FAttachmentTransformRules::KeepWorldTransform);
	bInteriorView = Character->IsFirstPerson();
	InteriorCamera->SetActive(bInteriorView);
	ChaseCamera->SetActive(!bInteriorView);
	C->Possess(this);
	if (UChaosWheeledVehicleMovementComponent* Chaos = GetChaos()) Chaos->SetHandbrakeInput(false);
	return true;
}

bool AGenesisVehiclePawn::ExitVehicle()
{
	AGenesisCharacter* Character = Driver.Get();
	if (!Character || GetSpeedKmh() > MaxExitSpeedKmh) return false;
	AController* C = GetController();

	if (UChaosWheeledVehicleMovementComponent* Chaos = GetChaos())
	{
		Chaos->SetThrottleInput(0.f);
		Chaos->SetBrakeInput(0.f);
		Chaos->SetHandbrakeInput(true);
	}
	Character->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	Character->SetActorEnableCollision(true);
	const FRotator Facing(0.f, GetActorRotation().Yaw, 0.f);
	// Driver side first (left in right-hand traffic), then the other side, then the roof.
	const FVector Candidates[] = {GetActorLocation() - GetActorRightVector() * ExitSideDistance + FVector(0, 0, 60),
		GetActorLocation() + GetActorRightVector() * ExitSideDistance + FVector(0, 0, 60), GetActorLocation() + FVector(0, 0, 260)};
	bool bPlaced = false;
	for (const FVector& Candidate : Candidates)
	{
		if (Character->TeleportTo(Candidate, Facing))
		{
			bPlaced = true;
			break;
		}
	}
	if (!bPlaced)
	{
		Character->SetActorEnableCollision(false);
		Character->AttachToActor(this, FAttachmentTransformRules::KeepWorldTransform);
		return false; // boxed in: stay seated
	}
	Character->SetActorHiddenInGame(false);
	Character->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	Character->SetFirstPerson(bInteriorView);
	Driver = nullptr;
	if (C) C->Possess(Character);
	return true;
}

float AGenesisVehiclePawn::GetSpeedKmh() const
{
	const UChaosWheeledVehicleMovementComponent* Chaos = GetChaos();
	return Chaos ? FMath::Abs(Chaos->GetForwardSpeed()) * 0.036f : 0.f;
}

int32 AGenesisVehiclePawn::GetGear() const
{
	const UChaosWheeledVehicleMovementComponent* Chaos = GetChaos();
	return Chaos ? Chaos->GetCurrentGear() : 0;
}

float AGenesisVehiclePawn::GetEngineRpm() const
{
	const UChaosWheeledVehicleMovementComponent* Chaos = GetChaos();
	return Chaos ? Chaos->GetEngineRotationSpeed() : 0.f;
}

void AGenesisVehiclePawn::ApplyGrip()
{
	const UGenesisWorldSubsystem* WorldSys = GetWorld()->GetSubsystem<UGenesisWorldSubsystem>();
	UChaosWheeledVehicleMovementComponent* Chaos = GetChaos();
	if (!WorldSys || !Chaos) return;
	const float Grip = WorldSys->GetRoadGrip();
	if (FMath::Abs(Grip - LastGrip) < 0.01f) return; // only when the weather changed noticeably
	LastGrip = Grip;
	for (int32 W = 0; W < Chaos->WheelSetups.Num(); ++W)
	{
		Chaos->SetWheelFrictionMultiplier(W, Grip);
	}
}

void AGenesisVehiclePawn::ApplyLights()
{
	bool bHead = LightMode == EGenesisLightMode::On;
	if (LightMode == EGenesisLightMode::Auto)
	{
		const UGenesisWorldSubsystem* WorldSys = GetWorld()->GetSubsystem<UGenesisWorldSubsystem>();
		bHead = HasDriver() && WorldSys && WorldSys->ShouldUseHeadlights();
	}
	const bool bBrake = HasDriver() && BrakeInput > 0.1f;
	HeadlightLeft->SetVisibility(bHead);
	HeadlightRight->SetVisibility(bHead);
	BrakeLightLeft->SetVisibility(bBrake);
	BrakeLightRight->SetVisibility(bBrake);
	// Emissive lamp materials read these parameters.
	GetMesh()->SetScalarParameterValueOnMaterials(TEXT("Headlights"), bHead ? 1.f : 0.f);
	GetMesh()->SetScalarParameterValueOnMaterials(TEXT("BrakeLights"), bBrake ? 1.f : 0.f);
}

void AGenesisVehiclePawn::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	ApplyGrip();
	ApplyLights();

	// Free look returns to straight ahead after a moment without mouse input.
	LookIdle += DeltaSeconds;
	if (LookIdle > 1.5f)
	{
		LookYaw = FMath::FInterpTo(LookYaw, 0.f, DeltaSeconds, 3.f);
		LookPitch = FMath::FInterpTo(LookPitch, 0.f, DeltaSeconds, 3.f);
	}
	ChaseArm->SetRelativeRotation(FRotator(-10.f + LookPitch, LookYaw, 0.f));
	InteriorCamera->SetRelativeRotation(FRotator(LookPitch, LookYaw, 0.f));

	if (EngineAudio->IsPlaying())
	{
		EngineAudio->SetFloatParameter(TEXT("RPM"), GetEngineRpm());
		EngineAudio->SetFloatParameter(TEXT("Throttle"), ThrottleInput);
		EngineAudio->SetFloatParameter(TEXT("Speed"), GetSpeedKmh());
	}
}

void AGenesisVehiclePawn::OnVehicleHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit)
{
	const float Mass = FMath::Max(1.f, GetMesh()->GetMass());
	const float DeltaV = float(NormalImpulse.Size()) / Mass; // cm/s
	if (DeltaV < DamageThreshold) return;
	Condition = FMath::Max(0.f, Condition - (DeltaV - DamageThreshold) * DamagePerCmPerSecond * 0.01f);
	if (UChaosWheeledVehicleMovementComponent* Chaos = GetChaos())
	{
		// A damaged engine loses power; a wrecked one stops.
		Chaos->SetMaxEngineTorque(BaseMaxTorque * FMath::Lerp(0.f, 1.f, FMath::Sqrt(Condition)));
		if (Condition <= 0.f) Chaos->SetThrottleInput(0.f);
	}
	GetMesh()->SetScalarParameterValueOnMaterials(TEXT("Damage"), 1.f - Condition);
}
