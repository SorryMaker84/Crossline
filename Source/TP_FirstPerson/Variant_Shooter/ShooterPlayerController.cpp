// Copyright Epic Games, Inc. All Rights Reserved.

#include "Variant_Shooter/ShooterPlayerController.h"
#include "ShooterGameMode.h"
#include "CrosslineGadget.h"
#include "Components/InputComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/PlayerStart.h"
#include "ShooterCharacter.h"
#include "ShooterBulletCounterUI.h"
#include "TP_FirstPerson.h"
#include "Widgets/Input/SVirtualJoystick.h"

#include "Engine/World.h"
#include "InputKeyEventArgs.h"

bool AShooterPlayerController::InputKey(const FInputKeyEventArgs& P)
{
    // UI transitions flush pressed keys. Do not let a held confirm manufacture another press.
    if (P.Key == EKeys::Escape && P.Event == IE_Repeat)
    {
        if (const auto* World = GetWorld())
        {
            if (World->GetAuthGameMode<AShooterGameMode>()) return true;
        }
    }
    if (P.Key == EKeys::Enter && P.Event == IE_Repeat)
    {
        if (const auto* World = GetWorld())
            if (const auto* Mode = World->GetAuthGameMode<AShooterGameMode>(); Mode && Mode->BlocksRepeatedConfirm())
                return true;
    }
    // A repeat after a focus/UI flush must not create another sprint press.
    if (P.Key == EKeys::V && P.Event == IE_Repeat) return true;
    return Super::InputKey(P);
}

void AShooterPlayerController::FlushPressedKeys()
{
    Super::FlushPressedKeys();
    if (auto* ControlledShooter = GetPawn<AShooterCharacter>()) ControlledShooter->GetCrossSprint()->StopSprint();
}

void AShooterPlayerController::BeginPlay()
{
	Super::BeginPlay();
}

void AShooterPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    UnregisterSprintInput();
    Super::EndPlay(EndPlayReason);
}

void AShooterPlayerController::RegisterSprintInput(UEnhancedInputLocalPlayerSubsystem& Subsystem)
{
    auto* Enhanced = Cast<UEnhancedInputComponent>(InputComponent);
    if (!ensureMsgf(Enhanced, TEXT("Crossline requires EnhancedInputComponent"))) return;

    if (!SprintContext)
    {
        SprintContext = NewObject<UInputMappingContext>(this, TEXT("IMC_CrosslineSprint"), RF_Transient);
        SprintAction = NewObject<UInputAction>(this, TEXT("IA_CrosslineSprint"), RF_Transient);
        SprintAction->ValueType = EInputActionValueType::Boolean;
        SprintContext->MapKey(SprintAction, EKeys::V);
    }

    // Started expresses intent once. Triggered would restart a held key after exhaustion.
    SprintInput = Enhanced;
    SprintSubsystem = &Subsystem;
    SprintBindings.Add(Enhanced->BindAction(SprintAction, ETriggerEvent::Started, this, &ThisClass::CrossSprintDown).GetHandle());
    SprintBindings.Add(Enhanced->BindAction(SprintAction, ETriggerEvent::Completed, this, &ThisClass::CrossSprintUp).GetHandle());
    SprintBindings.Add(Enhanced->BindAction(SprintAction, ETriggerEvent::Canceled, this, &ThisClass::CrossSprintUp).GetHandle());
    // Apply all queued contexts together before the first frame accepts input.
    FModifyContextOptions Options;
    Options.bForceImmediately = true;
    Subsystem.AddMappingContext(SprintContext, 1, Options);
}

void AShooterPlayerController::UnregisterSprintInput()
{
    if (SprintBindings.IsEmpty()) return;
    CrossSprintUp();
    if (auto* Enhanced = SprintInput.Get())
        for (uint32 Handle : SprintBindings) Enhanced->RemoveBindingByHandle(Handle);
    if (auto* Subsystem = SprintSubsystem.Get()) Subsystem->RemoveMappingContext(SprintContext);
    SprintBindings.Reset();
    SprintInput.Reset();
    SprintSubsystem.Reset();
}

void AShooterPlayerController::SetupInputComponent()
{
    UnregisterSprintInput();
	Super::SetupInputComponent();

	// only add IMCs for local player controllers
	if (IsLocalPlayerController())
	{
		// add the input mapping contexts
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
		{
			for (UInputMappingContext* CurrentContext : DefaultMappingContexts)
			{
				Subsystem->AddMappingContext(CurrentContext, 0);
			}

			// only add these IMCs if we're not using mobile touch input
			if (!ShouldUseTouchControls())
			{
				for (UInputMappingContext* CurrentContext : MobileExcludedMappingContexts)
				{
					Subsystem->AddMappingContext(CurrentContext, 0);
				}
			}
            RegisterSprintInput(*Subsystem);
		}

		if (ShouldUseTouchControls())
		{
			// spawn the mobile controls widget
			MobileControlsWidget = CreateWidget<UUserWidget>(this, MobileControlsWidgetClass);

			if (MobileControlsWidget)
			{
				// add the controls to the player screen
				MobileControlsWidget->AddToPlayerScreen(0);

			} else {

				UE_LOG(LogTP_FirstPerson, Error, TEXT("Could not spawn mobile controls widget."));

			}
		}
        InputComponent->BindKey(EKeys::Enter,IE_Pressed,this,&AShooterPlayerController::CrossEnter).bExecuteWhenPaused=true;
        InputComponent->BindKey(EKeys::H,IE_Pressed,this,&AShooterPlayerController::CrossHoldRecap);
        InputComponent->BindKey(FInputChord(EModifierKey::Control,EKeys::Q),IE_Pressed,this,&AShooterPlayerController::CrossMenuQuit);
        InputComponent->BindKey(EKeys::M,IE_Pressed,this,&AShooterPlayerController::CrossChangeArena);
        InputComponent->BindKey(EKeys::I,IE_Pressed,this,&AShooterPlayerController::CrossOpenMenuLookSettings);
        InputComponent->BindKey(EKeys::Escape,IE_Pressed,this,&AShooterPlayerController::CrossEscape).bExecuteWhenPaused=true;
        InputComponent->BindKey(EKeys::L,IE_Pressed,this,&AShooterPlayerController::CrossDimFlash242).bExecuteWhenPaused=true;
        InputComponent->BindKey(EKeys::Home,IE_Pressed,this,&AShooterPlayerController::CrossLookReset).bExecuteWhenPaused=true;
        InputComponent->BindKey(EKeys::Left,IE_Pressed,this,&AShooterPlayerController::CrossLookDecrease).bExecuteWhenPaused=true;
        InputComponent->BindKey(EKeys::Right,IE_Pressed,this,&AShooterPlayerController::CrossLookIncrease).bExecuteWhenPaused=true;
        InputComponent->BindKey(EKeys::Delete,IE_Pressed,this,&AShooterPlayerController::CrossOpenAbandon).bExecuteWhenPaused=true;
        InputComponent->BindKey(EKeys::Y,IE_Pressed,this,&AShooterPlayerController::CrossConfirmAbandon).bExecuteWhenPaused=true;
        InputComponent->BindKey(EKeys::One,IE_Pressed,this,&AShooterPlayerController::CrossOne);
        InputComponent->BindKey(EKeys::Two,IE_Pressed,this,&AShooterPlayerController::CrossTwo);
        InputComponent->BindKey(EKeys::NumPadOne,IE_Pressed,this,&AShooterPlayerController::CrossBuyPadOne);
        InputComponent->BindKey(EKeys::NumPadTwo,IE_Pressed,this,&AShooterPlayerController::CrossBuyPadTwo);
        InputComponent->BindKey(EKeys::Seven,IE_Pressed,this,&AShooterPlayerController::CrossBuyArmor);
        InputComponent->BindKey(EKeys::NumPadSeven,IE_Pressed,this,&AShooterPlayerController::CrossBuyArmor);
        InputComponent->BindKey(EKeys::Three,IE_Pressed,this,&AShooterPlayerController::CrossThree);
        InputComponent->BindKey(EKeys::Four,IE_Pressed,this,&AShooterPlayerController::CrossFour);
        InputComponent->BindKey(EKeys::Five,IE_Pressed,this,&AShooterPlayerController::CrossFive);
        InputComponent->BindKey(EKeys::Six,IE_Pressed,this,&AShooterPlayerController::CrossSix);
        InputComponent->BindKey(EKeys::Eight,IE_Pressed,this,&AShooterPlayerController::CrossEight);
        InputComponent->BindKey(EKeys::R,IE_Pressed,this,&AShooterPlayerController::CrossReloadKey).bExecuteWhenPaused=true;
        InputComponent->BindKey(EKeys::LeftShift,IE_Pressed,this,&AShooterPlayerController::CrossWalkDown);
        InputComponent->BindKey(EKeys::LeftShift,IE_Released,this,&AShooterPlayerController::CrossWalkUp);
        InputComponent->BindKey(EKeys::LeftControl,IE_Pressed,this,&AShooterPlayerController::CrossCrouchDown);
        InputComponent->BindKey(EKeys::LeftControl,IE_Released,this,&AShooterPlayerController::CrossCrouchUp);
        InputComponent->BindKey(EKeys::Tab,IE_Pressed,this,&AShooterPlayerController::CrossScoreboardDown);
        InputComponent->BindKey(EKeys::Tab,IE_Released,this,&AShooterPlayerController::CrossScoreboardUp);
        InputComponent->BindKey(EKeys::E,IE_Pressed,this,&AShooterPlayerController::CrossObjectiveDown);
        InputComponent->BindKey(EKeys::E,IE_Released,this,&AShooterPlayerController::CrossObjectiveUp);
	}
}

void AShooterPlayerController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	// is this a shooter character?
	if (AShooterCharacter* ShooterCharacter = Cast<AShooterCharacter>(InPawn))
	{
		// add the player tag
		ShooterCharacter->Tags.Add(PlayerPawnTag);

		// set the team
		ShooterCharacter->SetTeam(TeamByte);

		// subscribe to the pawn's delegates
		ShooterCharacter->OnBulletCountUpdated.AddDynamic(this, &AShooterPlayerController::OnBulletCountUpdated);
		ShooterCharacter->OnDamaged.AddDynamic(this, &AShooterPlayerController::OnPawnDamaged);

		// force update the life bar
		ShooterCharacter->OnDamaged.Broadcast(1.0f);
	}
}

void AShooterPlayerController::OnBulletCountUpdated(int32 MagazineSize, int32 Bullets)
{
	// update the UI
	if (BulletCounterUI)
	{
		BulletCounterUI->BP_UpdateBulletCounter(MagazineSize, Bullets);
	}
}

void AShooterPlayerController::OnPawnDamaged(float LifePercent)
{
	if (IsValid(BulletCounterUI))
	{
		BulletCounterUI->BP_Damaged(LifePercent);
	}
}

bool AShooterPlayerController::ShouldUseTouchControls() const
{
	// are we on a mobile platform? Should we force touch?
	return SVirtualJoystick::ShouldDisplayTouchInterface() || bForceTouchControls;
}

void AShooterPlayerController::SetTeam(uint8 Team)
{
	TeamByte = Team;

	// if we already have a pawn, set its team
	if (AShooterCharacter* ShooterCharacter = Cast<AShooterCharacter>(GetPawn()))
	{
		ShooterCharacter->SetTeam(Team);
	}
}

void AShooterPlayerController::CrossDimFlash242(){if(auto* M=GetWorld()->GetAuthGameMode<AShooterGameMode>())M->ToggleDimFlash242();}
void AShooterPlayerController::CrossMenuQuit(){if(auto* M=GetWorld()->GetAuthGameMode<AShooterGameMode>())M->RequestMenuQuit();}
void AShooterPlayerController::CrossEnter(){if(auto* M=GetWorld()->GetAuthGameMode<AShooterGameMode>())M->Confirm();}
void AShooterPlayerController::CrossHoldRecap(){if(auto* M=GetWorld()->GetAuthGameMode<AShooterGameMode>())M->HoldRecap();}
void AShooterPlayerController::CrossChangeArena(){if(auto* M=GetWorld()->GetAuthGameMode<AShooterGameMode>())M->ChangeArena();}
void AShooterPlayerController::CrossOpenMenuLookSettings(){if(auto* M=GetWorld()->GetAuthGameMode<AShooterGameMode>())M->OpenMenuLookSettings();}
void AShooterPlayerController::CrossEscape(){if(auto* M=GetWorld()->GetAuthGameMode<AShooterGameMode>())M->Escape();}
void AShooterPlayerController::CrossLookReset(){if(auto* M=GetWorld()->GetAuthGameMode<AShooterGameMode>())M->ResetCrossLookFromUI();}
void AShooterPlayerController::CrossLookDecrease(){if(auto* M=GetWorld()->GetAuthGameMode<AShooterGameMode>())M->AdjustPausedLook(-1);}
void AShooterPlayerController::CrossLookIncrease(){if(auto* M=GetWorld()->GetAuthGameMode<AShooterGameMode>())M->AdjustPausedLook(1);}
void AShooterPlayerController::CrossOpenAbandon(){if(auto* M=GetWorld()->GetAuthGameMode<AShooterGameMode>())M->OpenAbandonConfirmation();}
void AShooterPlayerController::CrossConfirmAbandon(){if(auto* M=GetWorld()->GetAuthGameMode<AShooterGameMode>())M->ConfirmAbandonFromKey();}
void AShooterPlayerController::CrossOne(){CrossKey(1);}
void AShooterPlayerController::CrossTwo(){CrossKey(2);}
void AShooterPlayerController::CrossBuyPadOne(){if(auto* M=GetWorld()->GetAuthGameMode<AShooterGameMode>(); M && M->IsBuyInputActive())M->BuyRifle();}
void AShooterPlayerController::CrossBuyPadTwo(){if(auto* M=GetWorld()->GetAuthGameMode<AShooterGameMode>(); M && M->IsBuyInputActive())M->BuyPistol();}
void AShooterPlayerController::CrossBuyArmor()
{
    if(auto* Mode=GetWorld()->GetAuthGameMode<AShooterGameMode>())Mode->BuyArmor();
}
void AShooterPlayerController::CrossThree(){CrossKey(3);}
void AShooterPlayerController::CrossFour(){if(auto* P=Cast<AShooterCharacter>(GetPawn()))P->CrossSelectUtility(ECrossUtilityKind::Flash);}
void AShooterPlayerController::CrossFive(){if(auto* P=Cast<AShooterCharacter>(GetPawn()))P->CrossSelectUtility(ECrossUtilityKind::Pulse);}
void AShooterPlayerController::CrossSix(){if(auto* P=Cast<AShooterCharacter>(GetPawn()))P->CrossSelectUtility(ECrossUtilityKind::Fire);}
void AShooterPlayerController::CrossEight(){if(auto* P=Cast<AShooterCharacter>(GetPawn()))P->CrossSelectUtility(ECrossUtilityKind::Mist);}
void AShooterPlayerController::CrossKey(int32 Slot)
{
    if(auto* M=GetWorld()->GetAuthGameMode<AShooterGameMode>())
    {
        if(M->CanFight()){if(auto* P=Cast<AShooterCharacter>(GetPawn()))P->CrossSelect(Slot);}
        else if(Slot==1)M->BuyRifle(); else if(Slot==2)M->BuyPistol();
    }
}
void AShooterPlayerController::CrossReloadKey()
{
    // One pressed binding: a repeat never retries a failed disk write.
    if(auto* M=GetWorld()->GetAuthGameMode<AShooterGameMode>(); M && !M->CanFight())
    {
        M->RetryCrossLookFromUI();
        return;
    }
    if(auto* P=Cast<AShooterCharacter>(GetPawn()))P->CrossReload();
}
void AShooterPlayerController::CrossWalkDown(){if(auto* P=Cast<AShooterCharacter>(GetPawn()))P->CrossWalk(true);}
void AShooterPlayerController::CrossWalkUp(){if(auto* P=Cast<AShooterCharacter>(GetPawn()))P->CrossWalk(false);}
void AShooterPlayerController::CrossSprintDown()
{
    if (auto* ControlledShooter = GetPawn<AShooterCharacter>()) ControlledShooter->CrossSprintHeld(true);
}
void AShooterPlayerController::CrossSprintUp()
{
    if (auto* ControlledShooter = GetPawn<AShooterCharacter>()) ControlledShooter->CrossSprintHeld(false);
}
void AShooterPlayerController::CrossCrouchDown(){if(auto* P=Cast<AShooterCharacter>(GetPawn()))P->CrossCrouch(true);}
void AShooterPlayerController::CrossCrouchUp(){if(auto* P=Cast<AShooterCharacter>(GetPawn()))P->CrossCrouch(false);}
void AShooterPlayerController::CrossObjectiveDown(){if(auto* M=GetWorld()->GetAuthGameMode<AShooterGameMode>())M->SetObjectiveHeld(true);}
void AShooterPlayerController::CrossObjectiveUp(){if(auto* M=GetWorld()->GetAuthGameMode<AShooterGameMode>())M->SetObjectiveHeld(false);}
void AShooterPlayerController::CrossScoreboardDown()
{
    if (auto* Mode = GetWorld()->GetAuthGameMode<AShooterGameMode>()) Mode->SetScoreboardHeld(true);
}
void AShooterPlayerController::CrossScoreboardUp()
{
    if (auto* Mode = GetWorld()->GetAuthGameMode<AShooterGameMode>()) Mode->SetScoreboardHeld(false);
}
