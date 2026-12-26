#include "GenesisInputSubsystem.h"

#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"

namespace
{
UInputAction* MakeAction(UObject* Outer, const TCHAR* Name, EInputActionValueType Type)
{
	UInputAction* A = NewObject<UInputAction>(Outer, Name);
	A->ValueType = Type;
	return A;
}

void MapAxis2DKey(UInputMappingContext* Ctx, UInputAction* A, FKey Key, bool bSwizzle, bool bNegate)
{
	FEnhancedActionKeyMapping& M = Ctx->MapKey(A, Key);
	if (bSwizzle) M.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(Ctx));
	if (bNegate) M.Modifiers.Add(NewObject<UInputModifierNegate>(Ctx));
}
} // namespace

void UGenesisInputSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	Look = MakeAction(this, TEXT("IA_Look"), EInputActionValueType::Axis2D);
	ToggleView = MakeAction(this, TEXT("IA_ToggleView"), EInputActionValueType::Boolean);
	EnterExit = MakeAction(this, TEXT("IA_EnterExit"), EInputActionValueType::Boolean);
	Menu = MakeAction(this, TEXT("IA_Menu"), EInputActionValueType::Boolean);
	QuickSave = MakeAction(this, TEXT("IA_QuickSave"), EInputActionValueType::Boolean);
	Move = MakeAction(this, TEXT("IA_Move"), EInputActionValueType::Axis2D);
	Jump = MakeAction(this, TEXT("IA_Jump"), EInputActionValueType::Boolean);
	Sprint = MakeAction(this, TEXT("IA_Sprint"), EInputActionValueType::Boolean);
	Crouch = MakeAction(this, TEXT("IA_Crouch"), EInputActionValueType::Boolean);
	Interact = MakeAction(this, TEXT("IA_Interact"), EInputActionValueType::Boolean);
	Throttle = MakeAction(this, TEXT("IA_Throttle"), EInputActionValueType::Axis1D);
	Brake = MakeAction(this, TEXT("IA_Brake"), EInputActionValueType::Axis1D);
	Steer = MakeAction(this, TEXT("IA_Steer"), EInputActionValueType::Axis1D);
	Handbrake = MakeAction(this, TEXT("IA_Handbrake"), EInputActionValueType::Boolean);
	Headlights = MakeAction(this, TEXT("IA_Headlights"), EInputActionValueType::Boolean);
	HighBeam = MakeAction(this, TEXT("IA_HighBeam"), EInputActionValueType::Boolean);
	IndicatorLeft = MakeAction(this, TEXT("IA_IndicatorLeft"), EInputActionValueType::Boolean);
	IndicatorRight = MakeAction(this, TEXT("IA_IndicatorRight"), EInputActionValueType::Boolean);
	Hazards = MakeAction(this, TEXT("IA_Hazards"), EInputActionValueType::Boolean);
	Phone = MakeAction(this, TEXT("IA_Phone"), EInputActionValueType::Boolean);

	// Menu and save must keep working while the game is paused by the menu.
	Menu->bTriggerWhenPaused = true;
	QuickSave->bTriggerWhenPaused = true;

	CommonContext = NewObject<UInputMappingContext>(this, TEXT("IMC_Common"));
	{
		FEnhancedActionKeyMapping& Mouse = CommonContext->MapKey(Look, EKeys::Mouse2D);
		UInputModifierNegate* InvertY = NewObject<UInputModifierNegate>(CommonContext);
		InvertY->bX = false;
		InvertY->bY = true;
		InvertY->bZ = false;
		Mouse.Modifiers.Add(InvertY);
		CommonContext->MapKey(Look, EKeys::Gamepad_Right2D);
		CommonContext->MapKey(ToggleView, EKeys::V);
		CommonContext->MapKey(ToggleView, EKeys::Gamepad_RightThumbstick);
		CommonContext->MapKey(EnterExit, EKeys::F);
		CommonContext->MapKey(EnterExit, EKeys::Gamepad_FaceButton_Top);
		CommonContext->MapKey(Menu, EKeys::Escape);
		CommonContext->MapKey(Menu, EKeys::Gamepad_Special_Right);
		CommonContext->MapKey(QuickSave, EKeys::F5);
		CommonContext->MapKey(Phone, EKeys::Tab);
		CommonContext->MapKey(Phone, EKeys::Gamepad_DPad_Up);
	}

	OnFootContext = NewObject<UInputMappingContext>(this, TEXT("IMC_OnFoot"));
	MapAxis2DKey(OnFootContext, Move, EKeys::W, true, false);
	MapAxis2DKey(OnFootContext, Move, EKeys::S, true, true);
	MapAxis2DKey(OnFootContext, Move, EKeys::D, false, false);
	MapAxis2DKey(OnFootContext, Move, EKeys::A, false, true);
	OnFootContext->MapKey(Move, EKeys::Gamepad_Left2D);
	OnFootContext->MapKey(Jump, EKeys::SpaceBar);
	OnFootContext->MapKey(Jump, EKeys::Gamepad_FaceButton_Bottom);
	OnFootContext->MapKey(Sprint, EKeys::LeftShift);
	OnFootContext->MapKey(Sprint, EKeys::Gamepad_LeftThumbstick);
	OnFootContext->MapKey(Crouch, EKeys::C);
	OnFootContext->MapKey(Crouch, EKeys::Gamepad_FaceButton_Right);
	OnFootContext->MapKey(Interact, EKeys::E);
	OnFootContext->MapKey(Interact, EKeys::Gamepad_FaceButton_Left);

	DrivingContext = NewObject<UInputMappingContext>(this, TEXT("IMC_Driving"));
	DrivingContext->MapKey(Throttle, EKeys::W);
	DrivingContext->MapKey(Throttle, EKeys::Gamepad_RightTriggerAxis);
	DrivingContext->MapKey(Brake, EKeys::S);
	DrivingContext->MapKey(Brake, EKeys::Gamepad_LeftTriggerAxis);
	DrivingContext->MapKey(Steer, EKeys::D);
	{
		FEnhancedActionKeyMapping& Left = DrivingContext->MapKey(Steer, EKeys::A);
		Left.Modifiers.Add(NewObject<UInputModifierNegate>(DrivingContext));
	}
	DrivingContext->MapKey(Steer, EKeys::Gamepad_LeftX);
	DrivingContext->MapKey(Handbrake, EKeys::SpaceBar);
	DrivingContext->MapKey(Handbrake, EKeys::Gamepad_FaceButton_Right);
	DrivingContext->MapKey(Headlights, EKeys::L);
	DrivingContext->MapKey(HighBeam, EKeys::H);
	DrivingContext->MapKey(IndicatorLeft, EKeys::Q);
	DrivingContext->MapKey(IndicatorLeft, EKeys::Gamepad_DPad_Left);
	DrivingContext->MapKey(IndicatorRight, EKeys::E);
	DrivingContext->MapKey(IndicatorRight, EKeys::Gamepad_DPad_Right);
	DrivingContext->MapKey(Hazards, EKeys::X);
	DrivingContext->MapKey(Hazards, EKeys::Gamepad_DPad_Down);
}

void UGenesisInputSubsystem::ActivateContexts(APlayerController* PC, bool bDriving) const
{
	if (!PC || !PC->GetLocalPlayer()) return;
	UEnhancedInputLocalPlayerSubsystem* Sub = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer());
	if (!Sub) return;
	Sub->ClearAllMappings();
	Sub->AddMappingContext(CommonContext, 0);
	Sub->AddMappingContext(bDriving ? DrivingContext : OnFootContext, 1);
}
