#include "GenesisCharacter.h"

#include "GenesisInputSubsystem.h"
#include "GenesisInteractable.h"
#include "GenesisSettings.h"
#include "GenesisVehiclePawn.h"
#include "GenesisGameSubsystem.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "EngineUtils.h"
#include "EnhancedInputComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputActionValue.h"
#include "Kismet/GameplayStatics.h"

AGenesisCharacter::AGenesisCharacter()
{
	PrimaryActorTick.bCanEverTick = true;
	GetCapsuleComponent()->InitCapsuleSize(38.f, 92.f);
	BaseEyeHeight = 72.f;
	CrouchedEyeHeight = 40.f;

	bUseControllerRotationYaw = false;
	bUseControllerRotationPitch = false;
	bUseControllerRotationRoll = false;

	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->bOrientRotationToMovement = true;
	Move->RotationRate = FRotator(0.f, 540.f, 0.f);
	Move->MaxWalkSpeed = WalkSpeed;
	Move->MaxWalkSpeedCrouched = 150.f;
	Move->MaxSwimSpeed = 300.f;
	Move->JumpZVelocity = 460.f;
	Move->AirControl = 0.25f;
	Move->MaxStepHeight = 45.f; // standard stairs (max riser 18 cm) and kerbs
	Move->SetWalkableFloorAngle(46.f);
	Move->GetNavAgentPropertiesRef().bCanCrouch = true;
	Move->GetNavAgentPropertiesRef().bCanSwim = true;
	Move->bCanWalkOffLedgesWhenCrouching = false;

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 320.f;
	CameraBoom->SocketOffset = FVector(0.f, 45.f, 60.f);
	CameraBoom->bUsePawnControlRotation = true;
	CameraBoom->bEnableCameraLag = true;
	CameraBoom->CameraLagSpeed = 12.f;

	ThirdPersonCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("ThirdPersonCamera"));
	ThirdPersonCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	ThirdPersonCamera->bUsePawnControlRotation = false;

	FirstPersonCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FirstPersonCamera"));
	FirstPersonCamera->SetupAttachment(GetCapsuleComponent());
	FirstPersonCamera->SetRelativeLocation(FVector(12.f, 0.f, BaseEyeHeight));
	FirstPersonCamera->bUsePawnControlRotation = true;
	FirstPersonCamera->SetAutoActivate(false);

	TorsoMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("TorsoMesh"));
	TorsoMesh->SetupAttachment(GetMesh());
	LegsMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("LegsMesh"));
	LegsMesh->SetupAttachment(GetMesh());
	FeetMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("FeetMesh"));
	FeetMesh->SetupAttachment(GetMesh());
}

void AGenesisCharacter::BeginPlay()
{
	Super::BeginPlay();
	for (USkeletalMeshComponent* Part : {TorsoMesh.Get(), LegsMesh.Get(), FeetMesh.Get()})
	{
		Part->SetLeaderPoseComponent(GetMesh());
	}
	if (Inventory.Num() == 0)
	{
		AddItem(TEXT("item.smartphone"));
		AddItem(TEXT("item.wallet"));
	}
	SetFirstPerson(false);
}

void AGenesisCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	const UGenesisInputSubsystem* Actions = GetGameInstance() ? GetGameInstance()->GetSubsystem<UGenesisInputSubsystem>() : nullptr;
	if (!Input || !Actions) return;

	Input->BindAction(Actions->Move, ETriggerEvent::Triggered, this, &AGenesisCharacter::OnMove);
	Input->BindAction(Actions->Look, ETriggerEvent::Triggered, this, &AGenesisCharacter::OnLook);
	Input->BindAction(Actions->Jump, ETriggerEvent::Started, this, &AGenesisCharacter::OnJumpStarted);
	Input->BindAction(Actions->Jump, ETriggerEvent::Completed, this, &AGenesisCharacter::OnJumpCompleted);
	Input->BindAction(Actions->Sprint, ETriggerEvent::Started, this, &AGenesisCharacter::OnSprintStarted);
	Input->BindAction(Actions->Sprint, ETriggerEvent::Completed, this, &AGenesisCharacter::OnSprintCompleted);
	Input->BindAction(Actions->Crouch, ETriggerEvent::Started, this, &AGenesisCharacter::OnCrouchToggled);
	Input->BindAction(Actions->Interact, ETriggerEvent::Started, this, &AGenesisCharacter::OnInteract);
	Input->BindAction(Actions->ToggleView, ETriggerEvent::Started, this, &AGenesisCharacter::OnToggleView);
	Input->BindAction(Actions->EnterExit, ETriggerEvent::Started, this, &AGenesisCharacter::OnEnterExit);
}

void AGenesisCharacter::OnMove(const FInputActionValue& Value)
{
	if (bMantling || !Controller) return;
	const FVector2D Axis = Value.Get<FVector2D>();
	const FRotator Control = Controller->GetControlRotation();
	if (GetCharacterMovement()->IsSwimming())
	{
		// Swimming follows the full view direction so the player can dive and surface.
		const FRotationMatrix M(Control);
		AddMovementInput(M.GetUnitAxis(EAxis::X), Axis.Y);
		AddMovementInput(M.GetUnitAxis(EAxis::Y), Axis.X);
		return;
	}
	const FRotationMatrix Yaw(FRotator(0.f, Control.Yaw, 0.f));
	AddMovementInput(Yaw.GetUnitAxis(EAxis::X), Axis.Y);
	AddMovementInput(Yaw.GetUnitAxis(EAxis::Y), Axis.X);
}

void AGenesisCharacter::OnLook(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	AddControllerYawInput(Axis.X);
	AddControllerPitchInput(Axis.Y);
}

void AGenesisCharacter::OnJumpStarted()
{
	if (bMantling) return;
	if (bIsCrouched)
	{
		UnCrouch();
		return;
	}
	if (TryMantle()) return;
	Jump();
}

void AGenesisCharacter::OnJumpCompleted()
{
	StopJumping();
}

void AGenesisCharacter::OnCrouchToggled()
{
	if (bIsCrouched) UnCrouch();
	else Crouch();
}

bool AGenesisCharacter::TryMantle()
{
	UWorld* World = GetWorld();
	UCapsuleComponent* Capsule = GetCapsuleComponent();
	const float HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
	const float Radius = Capsule->GetScaledCapsuleRadius();
	const FVector Feet = GetActorLocation() - FVector(0.f, 0.f, HalfHeight);
	const FVector Forward = GetActorForwardVector().GetSafeNormal2D();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(GenesisMantle), false, this);

	// 1. A wall in front of the chest.
	FHitResult Wall;
	const FVector Chest = GetActorLocation() + FVector(0.f, 0.f, 20.f);
	if (!World->LineTraceSingleByChannel(Wall, Chest, Chest + Forward * (Radius + 45.f), ECC_Visibility, Params)) return false;
	if (FMath::Abs(Wall.ImpactNormal.Z) > 0.3f) return false; // not a vertical surface

	// 2. A walkable top surface within reach.
	FHitResult Top;
	const FVector Over = Wall.ImpactPoint + Forward * (Radius + 10.f);
	const FVector TraceStart = FVector(Over.X, Over.Y, Feet.Z + MaxMantleHeight + 10.f);
	const FVector TraceEnd = FVector(Over.X, Over.Y, Feet.Z + 40.f);
	if (!World->LineTraceSingleByChannel(Top, TraceStart, TraceEnd, ECC_Visibility, Params)) return false;
	if (Top.ImpactNormal.Z < 0.7f || Top.bStartPenetrating) return false;

	// 3. Room for the capsule on top.
	const FVector Target = Top.ImpactPoint + FVector(0.f, 0.f, HalfHeight + 2.f);
	const FCollisionShape Shape = FCollisionShape::MakeCapsule(Radius, HalfHeight);
	if (World->OverlapBlockingTestByChannel(Target, FQuat::Identity, ECC_Pawn, Shape, Params)) return false;

	bMantling = true;
	MantleStart = GetActorLocation();
	MantleTarget = Target;
	MantleAlpha = 0.f;
	GetCharacterMovement()->SetMovementMode(MOVE_Flying);
	GetCharacterMovement()->StopMovementImmediately();
	return true;
}

void AGenesisCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (bMantling)
	{
		// Up first, then forward over the edge (0.5 s).
		MantleAlpha = FMath::Min(1.f, MantleAlpha + DeltaSeconds / 0.5f);
		const float Up = FMath::Min(1.f, MantleAlpha / 0.6f);
		const float Fwd = FMath::Clamp((MantleAlpha - 0.4f) / 0.6f, 0.f, 1.f);
		const FVector P(FMath::Lerp(MantleStart.X, MantleTarget.X, Fwd), FMath::Lerp(MantleStart.Y, MantleTarget.Y, Fwd),
			FMath::Lerp(MantleStart.Z, MantleTarget.Z, FMath::InterpEaseOut(0.f, 1.f, Up, 2.f)));
		SetActorLocation(P, false);
		if (MantleAlpha >= 1.f)
		{
			bMantling = false;
			GetCharacterMovement()->SetMovementMode(MOVE_Walking);
		}
	}

	if (GetCharacterMovement()->IsFalling())
	{
		LowestFallSpeed = FMath::Min(LowestFallSpeed, float(GetVelocity().Z));
	}
	UpdateStamina(DeltaSeconds);
	UpdateFocus();
}

void AGenesisCharacter::UpdateStamina(float DeltaSeconds)
{
	UCharacterMovementComponent* Move = GetCharacterMovement();
	const bool bMoving = GetVelocity().SizeSquared2D() > 100.f;
	const bool bRunning = bWantsSprint && bMoving && !bIsCrouched && Stamina > 0.f && Move->IsMovingOnGround();
	Move->MaxWalkSpeed = bRunning ? RunSpeed : WalkSpeed;
	Move->MaxSwimSpeed = (bWantsSprint && Stamina > 0.f) ? 420.f : 260.f;
	const bool bDraining = bRunning || (Move->IsSwimming() && bWantsSprint && bMoving);
	if (bDraining)
	{
		Stamina = FMath::Max(0.f, Stamina - StaminaDrainPerSecond * DeltaSeconds);
		StaminaCooldown = 1.0f;
	}
	else if (StaminaCooldown > 0.f)
	{
		StaminaCooldown -= DeltaSeconds;
	}
	else
	{
		Stamina = FMath::Min(MaxStamina, Stamina + StaminaRegenPerSecond * DeltaSeconds);
	}
}

void AGenesisCharacter::UpdateFocus()
{
	FocusedActor = nullptr;
	FocusText = FText::GetEmpty();
	APlayerController* PC = Cast<APlayerController>(Controller);
	if (!PC) return;
	FVector ViewLoc;
	FRotator ViewRot;
	PC->GetPlayerViewPoint(ViewLoc, ViewRot);
	// Start the trace at the character so the third-person camera cannot select objects behind the player.
	const float Skip = bFirstPerson ? 0.f : float(FVector::Dist(ViewLoc, GetActorLocation()));
	const FVector Start = ViewLoc + ViewRot.Vector() * Skip;
	const FVector End = Start + ViewRot.Vector() * InteractDistance;
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(GenesisFocus), false, this);
	if (GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params))
	{
		AActor* A = Hit.GetActor();
		if (A && A->GetClass()->ImplementsInterface(UGenesisInteractable::StaticClass()))
		{
			FocusedActor = A;
			FocusText = IGenesisInteractable::Execute_GetInteractionText(A);
		}
	}
	if (!FocusedActor.IsValid())
	{
		for (TActorIterator<AGenesisVehiclePawn> It(GetWorld()); It; ++It)
		{
			if (!It->HasDriver() && FVector::Dist(It->GetActorLocation(), GetActorLocation()) < VehicleEnterDistance)
			{
				FocusText = FText::FromString(FString::Printf(TEXT("[F] Instappen: %s"), *It->GetVehicleName().ToString()));
				break;
			}
		}
	}
}

void AGenesisCharacter::OnInteract()
{
	if (AActor* A = FocusedActor.Get())
	{
		IGenesisInteractable::Execute_Interact(A, this);
	}
}

void AGenesisCharacter::OnEnterExit()
{
	AGenesisVehiclePawn* Best = nullptr;
	double BestDist = VehicleEnterDistance;
	for (TActorIterator<AGenesisVehiclePawn> It(GetWorld()); It; ++It)
	{
		const double D = FVector::Dist(It->GetActorLocation(), GetActorLocation());
		if (!It->HasDriver() && D < BestDist)
		{
			Best = *It;
			BestDist = D;
		}
	}
	if (Best) Best->EnterVehicle(this);
}

void AGenesisCharacter::SetFirstPerson(bool bEnable)
{
	bFirstPerson = bEnable;
	FirstPersonCamera->SetActive(bEnable);
	ThirdPersonCamera->SetActive(!bEnable);
	bUseControllerRotationYaw = bEnable;
	GetCharacterMovement()->bOrientRotationToMovement = !bEnable;
	// The body stays visible in first person (true first person); only the head is hidden to avoid clipping.
	if (GetMesh()->GetSkeletalMeshAsset())
	{
		if (bEnable) GetMesh()->HideBoneByName(TEXT("head"), PBO_None);
		else GetMesh()->UnHideBoneByName(TEXT("head"));
	}
}

void AGenesisCharacter::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);
	const float Speed = -LowestFallSpeed;
	LowestFallSpeed = 0.f;
	if (Speed > SafeFallSpeed)
	{
		const float Damage = (Speed - SafeFallSpeed) * 0.12f;
		UGameplayStatics::ApplyDamage(this, Damage, Controller, this, nullptr);
	}
}

float AGenesisCharacter::TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	const float Applied = Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);
	Health = FMath::Max(0.f, Health - Applied);
	if (Health <= 0.f) Respawn();
	return Applied;
}

void AGenesisCharacter::Respawn()
{
	// Phase 1: back to the first player start (hospital spawn points come with the hospital interior).
	for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
	{
		TeleportTo(It->GetActorLocation(), It->GetActorRotation());
		break;
	}
	Health = MaxHealth;
	Stamina = MaxStamina;
	if (UGenesisGameSubsystem* Game = GetGameInstance()->GetSubsystem<UGenesisGameSubsystem>())
	{
		Game->Spend(FMath::Min<int64>(25000, Game->GetWallet().GetBalance()), TEXT("Ziekenhuiskosten"));
	}
}

void AGenesisCharacter::AddItem(FName ItemId, int32 Count)
{
	if (Count > 0) Inventory.FindOrAdd(ItemId) += Count;
}

bool AGenesisCharacter::RemoveItem(FName ItemId, int32 Count)
{
	int32* Have = Inventory.Find(ItemId);
	if (!Have || *Have < Count) return false;
	*Have -= Count;
	if (*Have == 0) Inventory.Remove(ItemId);
	return true;
}

int32 AGenesisCharacter::GetItemCount(FName ItemId) const
{
	const int32* Have = Inventory.Find(ItemId);
	return Have ? *Have : 0;
}

bool AGenesisCharacter::EquipOutfit(FName Slot, FName ItemId)
{
	USkeletalMeshComponent* Target = Slot == TEXT("torso") ? TorsoMesh.Get() : Slot == TEXT("legs") ? LegsMesh.Get() : Slot == TEXT("feet") ? FeetMesh.Get() : nullptr;
	if (!Target) return false;
	const TSoftObjectPtr<USkeletalMesh>* Entry = UGenesisSettings::Get()->OutfitCatalogue.Find(ItemId);
	if (!Entry) return false;
	USkeletalMesh* Mesh = Entry->LoadSynchronous();
	if (!Mesh) return false;
	Target->SetSkeletalMesh(Mesh);
	Target->SetLeaderPoseComponent(GetMesh());
	Outfit.Add(Slot, ItemId);
	return true;
}
