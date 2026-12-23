// Copyright Epic Games, Inc. All Rights Reserved.

#include "ShooterCharacter.h"
#include "CrosslineGripMesh.h"
#include "CrosslineMovementComponent.h"
#include "CrosslineMovementCore.h"
#include "GameFramework/Controller.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "ShooterWeapon.h"
#include "EnhancedInputComponent.h"
#include "Components/InputComponent.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundWave.h"
#include "UObject/ConstructorHelpers.h"
#include "Components/PawnNoiseEmitterComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "Camera/CameraComponent.h"
#include "TimerManager.h"
#include "ShooterGameMode.h"
#include "Animation/CrosslineLandingComponent.h"

AShooterCharacter::AShooterCharacter(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer
    .SetDefaultSubobjectClass<UCrosslineMovementComponent>(ACharacter::CharacterMovementComponentName)
    .SetDefaultSubobjectClass<UCrosslineGripMesh>(TEXT("First Person Mesh")))
{
    PrimaryActorTick.bCanEverTick=true;
    CrossSprint = CreateDefaultSubobject<UCrosslineSprintComponent>(TEXT("CrosslineSprint"));
    CreateDefaultSubobject<UCrosslineLandingComponent>(TEXT("CrosslineLanding"));
    FootfallAudio = CreateDefaultSubobject<UAudioComponent>(TEXT("FootfallAudio"));
    FootfallAudio->SetupAttachment(GetRootComponent());
    FootfallAudio->bAutoActivate = false;
    FootfallAudio->bAllowSpatialization = false;
    static ConstructorHelpers::FObjectFinder<USoundWave> Step(TEXT("/Game/Crossline/Art/Audio/SW_PlayerStep.SW_PlayerStep"));
    FootfallAudio->SetSound(Step.Object);
	// create the noise emitter component
	PawnNoiseEmitter = CreateDefaultSubobject<UPawnNoiseEmitterComponent>(TEXT("Pawn Noise Emitter"));

	// configure movement
	GetCharacterMovement()->RotationRate = FRotator(0.0f, 600.0f, 0.0f);
    GetCharacterMovement()->AirControl=CrosslineLocomotion::AirSteer;
}

void AShooterCharacter::BeginPlay()
{
	Super::BeginPlay();

	// reset HP to max
	CurrentHP = MaxHP;
    CrossSprint->InitializeForPawn();

	// update the HUD
	OnDamaged.Broadcast(1.0f);
}

void AShooterCharacter::EndPlay(EEndPlayReason::Type EndPlayReason)
{
    CrossSprint->StopSprint();
	Super::EndPlay(EndPlayReason);

	GetWorldTimerManager().ClearTimer(CrossReloadTimer);
}

void AShooterCharacter::PossessedBy(AController* NewController)
{
    Super::PossessedBy(NewController);
    if (HasActorBegunPlay()) CrossSprint->InitializeForPawn();
}

void AShooterCharacter::UnPossessed()
{
    CrossSetGameplayInput(false);
    Super::UnPossessed();
}

UAbilitySystemComponent* AShooterCharacter::GetAbilitySystemComponent() const
{
    return CrossSprint;
}

void AShooterCharacter::CrossSprintHeld(bool bHeld)
{
    CrossSprint->SetSprintHeld(bHeld && bCrossInputActive && !IsDead());
}

void AShooterCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	// base class handles move, aim and jump inputs
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	// Set up action bindings
	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent))
	{
		// Firing
		EnhancedInputComponent->BindAction(FireAction, ETriggerEvent::Started, this, &AShooterCharacter::DoStartFiring);
		EnhancedInputComponent->BindAction(FireAction, ETriggerEvent::Completed, this, &AShooterCharacter::DoStopFiring);

		// Switch weapon
		EnhancedInputComponent->BindAction(FireAction, ETriggerEvent::Canceled, this, &AShooterCharacter::DoStopFiring);
	}

}

float AShooterCharacter::TakeDamage(float Damage, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	// ignore if already dead
	if (!CanBeDamaged() || !CrossAllowed() || CurrentHP <= 0.0f)
	{
		return 0.0f;
	}

	if (auto* Mode=GetWorld()->GetAuthGameMode<AShooterGameMode>())
	{
        Damage=Mode->DamageAfterPlayerArmor(this,Damage);
        const AActor* Source=EventInstigator?EventInstigator->GetPawn():nullptr;
        Mode->RecordIncoming(this,FMath::Min(CurrentHP,Damage),Source?Source:DamageCauser);
	}
	// Reduce HP
	CurrentHP -= Damage;

	// Have we depleted HP?
	if (CurrentHP <= 0.0f)
	{
		Die();
	}

	// update the HUD
	OnDamaged.Broadcast(FMath::Max(0.0f, CurrentHP / MaxHP));

	return Damage;
}

void AShooterCharacter::CrossSetGameplayInput(bool bEnabled)
{
    if(!bEnabled)
    {
        FootfallCadence.Reset();
        FootfallAudio->Stop();
        CrossUtilityNoticeUntil=-1.;
        CrossSprint->StopSprint();
    }
    if(bCrossInputActive==bEnabled) return;
    bCrossInputActive=bEnabled;
    if(bEnabled)
    {
        CrossMouseCaptureUntil=GetWorld()->GetTimeSeconds()+CrosslineLocomotion::CaptureSeconds;
        return;
    }
    // Overlay transitions can swallow Released events; clear held actions explicitly.
    CrossWalk(false);
    CrossCrouch(false);
    StopJumping();
    ConsumeMovementInputVector();
    DoStopFiring();
}

void AShooterCharacter::CrossWalk(bool bDown)
{
    if(auto* Movement=Cast<UCrosslineMovementComponent>(GetCharacterMovement()))
        Movement->SetSlowWalk(bDown&&bCrossInputActive&&!IsDead());
}

bool AShooterCharacter::CrossIsWalking()const
{
    const auto* Movement=Cast<UCrosslineMovementComponent>(GetCharacterMovement());
    return Movement&&Movement->IsSlowWalking();
}

void AShooterCharacter::UpdateFootfalls(float Delta)
{
    const auto* Movement = GetCharacterMovement();
    const bool bMoving = bCrossInputActive && IsPlayerControlled() && IsLocallyControlled() && !IsDead() &&
        Movement->IsMovingOnGround() && Movement->Velocity.SizeSquared2D() > 9.;
    const ECrossFootfall Gait = (bIsCrouched || CrossIsWalking()) ? ECrossFootfall::Quiet :
        (CrossSprint->IsSprinting() ? ECrossFootfall::Sprint : ECrossFootfall::Run);
    if (!FootfallCadence.Advance(GetActorLocation(), Delta, Movement->GetMaxSpeed(), bMoving, Gait)) return;
    auto* Mode = GetWorld()->GetAuthGameMode<AShooterGameMode>();
    if (!Mode || !Mode->CanFight()) return;
    const float Gain = Gait == ECrossFootfall::Quiet ? .10f : Gait == ECrossFootfall::Sprint ? .83f : .63f;
    FootfallAudio->SetVolumeMultiplier(Gain);
    FootfallAudio->SetPitchMultiplier(bLeftFootfall ? .96f : 1.04f);
    bLeftFootfall = !bLeftFootfall;
    FootfallAudio->Play();
    const FVector Feet = Movement->GetActorFeetLocation();
    if (Gait == ECrossFootfall::Sprint) Mode->ReportPlayerNoise(Feet, 690.f);
}

void AShooterCharacter::CrossCrouch(bool bDown)
{
    bCrossCrouchRequested=bDown&&bCrossInputActive&&!IsDead();
    if(bCrossCrouchRequested)Crouch();else UnCrouch();
}

void AShooterCharacter::SetCrossLookSensitivity(float Scale)
{
    CrossLookScale=CrosslineLocomotion::SanitizeLook(Scale);
}

void AShooterCharacter::DoAim(float Yaw,float Pitch)
{
    if(!bCrossInputActive||IsDead()||!FMath::IsFinite(Yaw)||!FMath::IsFinite(Pitch))return;
    if(GetWorld()->GetTimeSeconds()<CrossMouseCaptureUntil) return;
    // Mouse deltas are already integrated by the input device, not rates.
    Super::DoAim(Yaw*CrossLookScale,Pitch*CrossLookScale);
}

void AShooterCharacter::DoMove(float Right,float Forward)
{
    if(!bCrossInputActive||IsDead()||!GetController()||!FMath::IsFinite(Right)||!FMath::IsFinite(Forward))return;
    const FVector2D Input(Forward,Right);
    const double Length=Input.Size();
    if(Length<=UE_SMALL_NUMBER)return;
    const FRotator Aim(0.,GetControlRotation().Yaw,0.);
    const FVector Wish=Aim.RotateVector(FVector(Input.X/Length,Input.Y/Length,0.));
    AddMovementInput(Wish,FMath::Min(static_cast<float>(Length),1.f));
}

void AShooterCharacter::DoJumpStart()
{
    if(!bCrossInputActive||IsDead()||bCrossCrouchRequested||bIsCrouched)return;
    Super::DoJumpStart();
}

void AShooterCharacter::DoJumpEnd()
{
	// only route inputs if the character is not dead
	if (!IsDead())
	{
		Super::DoJumpEnd();
	}
}

void AShooterCharacter::DoStartFiring() { CrossUse(); }

void AShooterCharacter::DoStopFiring()
{
	// stop firing the current weapon
	if (CurrentWeapon && !IsDead())
	{
		CurrentWeapon->StopFiring();
	}
}

void AShooterCharacter::DoSwitchWeapon()
{
    // The Blueprint entry point must use the same inventory transaction as number-key input.
    // After choosing a knife or gadget CurrentWeapon legitimately is null.
    if(CrossSlot!=0){if(!IsDead())CrossSelect(CrossSlot==1?2:1);return;}
	// ensure we have at least two weapons two switch between
	if (OwnedWeapons.Num() > 1 && !IsDead())
	{
		// deactivate the old weapon
		CurrentWeapon->DeactivateWeapon();

		// find the index of the current weapon in the owned list
		int32 WeaponIndex = OwnedWeapons.Find(CurrentWeapon);

		// is this the last weapon?
		if (WeaponIndex == OwnedWeapons.Num() - 1)
		{
			// loop back to the beginning of the array
			WeaponIndex = 0;
		}
		else {
			// select the next weapon index
			++WeaponIndex;
		}

		// set the new weapon as current
		CurrentWeapon = OwnedWeapons[WeaponIndex];

		// activate the new weapon
		CurrentWeapon->ActivateWeapon(PlayerTag);
	}
}

void AShooterCharacter::AttachWeaponMeshes(AShooterWeapon* Weapon)
{
	const FAttachmentTransformRules AttachmentRule(EAttachmentRule::SnapToTarget, false);

	// attach the weapon actor
	Weapon->AttachToActor(this, AttachmentRule);

	// attach the weapon meshes
	Weapon->GetFirstPersonMesh()->AttachToComponent(GetFirstPersonMesh(), AttachmentRule, FirstPersonWeaponSocket);
	Weapon->GetThirdPersonMesh()->AttachToComponent(GetMesh(), AttachmentRule, ThirdPersonWeaponSocket);
	
}

void AShooterCharacter::PlayFiringMontage(UAnimMontage* Montage)
{
    CrossShotAt=GetWorld()->GetTimeSeconds();
    if(Montage)
        if(auto* Anim=GetFirstPersonMesh()->GetAnimInstance()) Anim->Montage_Play(Montage,1.f);
}

void AShooterCharacter::AddWeaponRecoil(float Recoil)
{
	// apply the recoil as pitch input
	AddControllerPitchInput(Recoil);
}

void AShooterCharacter::UpdateWeaponHUD(int32 CurrentAmmo, int32 MagazineSize)
{
	OnBulletCountUpdated.Broadcast(MagazineSize, CurrentAmmo);
}

FVector AShooterCharacter::GetWeaponTargetLocation()
{
	// trace ahead from the camera viewpoint
	FHitResult OutHit;

	const FVector Start = GetFirstPersonCameraComponent()->GetComponentLocation();
	const FVector End = Start + (GetFirstPersonCameraComponent()->GetForwardVector() * MaxAimDistance);

	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(this);

	GetWorld()->LineTraceSingleByChannel(OutHit, Start, End, ECC_Visibility, QueryParams);

	// return either the impact point or the trace end
	return OutHit.bBlockingHit ? OutHit.ImpactPoint : OutHit.TraceEnd;
}

void AShooterCharacter::AddWeaponClass(const TSubclassOf<AShooterWeapon>& WeaponClass)
{
	// do we already own this weapon?
	AShooterWeapon* OwnedWeapon = FindWeaponOfType(WeaponClass);

	if (!OwnedWeapon)
	{
		// spawn the new weapon
		FActorSpawnParameters SpawnParams;
		SpawnParams.Owner = this;
		SpawnParams.Instigator = this;
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		SpawnParams.TransformScaleMethod = ESpawnActorScaleMethod::MultiplyWithRoot;

		AShooterWeapon* AddedWeapon = GetWorld()->SpawnActor<AShooterWeapon>(WeaponClass, GetActorTransform(), SpawnParams);

		if (AddedWeapon)
		{
			// add the weapon to the owned list
			OwnedWeapons.Add(AddedWeapon);

			// if we have an existing weapon, deactivate it
			if (CurrentWeapon)
			{
				CurrentWeapon->DeactivateWeapon();
			}

			// switch to the new weapon
			CurrentWeapon = AddedWeapon;
			CurrentWeapon->ActivateWeapon(PlayerTag);
		}
	}
}

void AShooterCharacter::OnWeaponActivated(AShooterWeapon* Weapon)
{
	// update the bullet counter
	OnBulletCountUpdated.Broadcast(Weapon->GetMagazineSize(), Weapon->GetBulletCount());

	// set the character mesh AnimInstances
	GetFirstPersonMesh()->SetAnimInstanceClass(Weapon->GetFirstPersonAnimInstanceClass());
	GetMesh()->SetAnimInstanceClass(Weapon->GetThirdPersonAnimInstanceClass());
}

void AShooterCharacter::OnWeaponDeactivated(AShooterWeapon* Weapon)
{
	// unused
}

void AShooterCharacter::OnSemiWeaponRefire()
{
	// unused
}

AShooterWeapon* AShooterCharacter::FindWeaponOfType(TSubclassOf<AShooterWeapon> WeaponClass) const
{
	// check each owned weapon
	for (AShooterWeapon* Weapon : OwnedWeapons)
	{
		if (Weapon->IsA(WeaponClass))
		{
			return Weapon;
		}
	}

	// weapon not found
	return nullptr;

}

void AShooterCharacter::CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult)
{
    if (bCrossOutViewLocked)
    {
        OutResult=CrossOutView;
        return;
    }
    Super::CalcCamera(DeltaTime,OutResult);
}

void AShooterCharacter::Die()
{
    ClearRifleView();
    // Invalidate cosmetic pose proposals before notifying knockout listeners.
    if(auto* ViewRig=Cast<UCrosslineGripMesh>(GetFirstPersonMesh()))ViewRig->EndMount();
    // Keep the last local gameplay viewpoint before the Blueprint switches to
    // its spring-arm/ragdoll camera. No camera motion, roaming, or new sight line.
    if(!bCrossOutViewLocked && GetController() && GetController()->IsLocalPlayerController())
    {
        Super::CalcCamera(0.f,CrossOutView);
        bCrossOutViewLocked=true;
    }
    CrossSetGameplayInput(false);
	// deactivate the weapon
	if (IsValid(CurrentWeapon))
	{
		CurrentWeapon->DeactivateWeapon();
	}

	// grant the death tag to the character
	Tags.Add(DeathTag);
		
	// stop character movement
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();

	// disable collision
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	// disable controls
	DisableInput(nullptr);

	// reset the bullet counter UI
	OnBulletCountUpdated.Broadcast(0, 0);

	// call the BP handler
	BP_OnDeath();
    if(bCrossOutViewLocked)
    {
        // The body may still ragdoll for the world, but it and owned foreground
        // equipment must not cross the owner's fixed view after the handoff.
        GetMesh()->SetOwnerNoSee(true);
        GetFirstPersonMesh()->SetHiddenInGame(true,true);
        for (AShooterWeapon* Item : OwnedWeapons)
        {
            if(!IsValid(Item)) continue;
            if(auto* First=Item->GetFirstPersonMesh()) First->SetHiddenInGame(true);
            if(auto* Third=Item->GetThirdPersonMesh()) Third->SetOwnerNoSee(true);
        }
    }

	GetWorldTimerManager().ClearTimer(CrossReloadTimer);
}

bool AShooterCharacter::IsDead() const
{
	// the character is dead if their current HP drops to zero
	return CurrentHP <= 0.0f;
}

void AShooterCharacter::SetTeam(uint8 Team)
{
	TeamByte = Team;
}
