// Copyright Epic Games, Inc. All Rights Reserved.

#include "ShooterWeapon.h"
#include "ShooterGameMode.h"
#include "ShooterCharacter.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/DamageType.h"
#include "TP_FirstPersonCharacter.h"
#include "Engine/World.h"
#include "ShooterProjectile.h"
#include "ShooterWeaponHolder.h"
#include "Components/SceneComponent.h"
#include "TimerManager.h"
#include "Animation/AnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "ShooterNPC.h"
#include "GameFramework/Pawn.h"

AShooterWeapon::AShooterWeapon()
{
	PrimaryActorTick.bCanEverTick = false;

	// create the root
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	// create the first person mesh
	FirstPersonMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("First Person Mesh"));
	FirstPersonMesh->SetupAttachment(RootComponent);

	FirstPersonMesh->SetCollisionProfileName(FName("NoCollision"));
	FirstPersonMesh->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);
	FirstPersonMesh->bOnlyOwnerSee = true;

	// create the third person mesh
	ThirdPersonMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Third Person Mesh"));
	ThirdPersonMesh->SetupAttachment(RootComponent);

	ThirdPersonMesh->SetCollisionProfileName(FName("NoCollision"));
	ThirdPersonMesh->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::WorldSpaceRepresentation);
	ThirdPersonMesh->bOwnerNoSee = true;
}

void AShooterWeapon::BeginPlay()
{
	Super::BeginPlay();

	// subscribe to the owner's destroyed delegate
	GetOwner()->OnDestroyed.AddDynamic(this, &AShooterWeapon::OnOwnerDestroyed);

	// cast the weapon owner
	WeaponOwner = Cast<IShooterWeaponHolder>(GetOwner());
	PawnOwner = Cast<APawn>(GetOwner());
	// NPCs spawn one already-held weapon and do not call ActivateWeapon.
	bWeaponActive = IsValid(PawnOwner.Get()) && !PawnOwner->IsA<AShooterCharacter>();

	// fill the first ammo clip
	CurrentBullets = MagazineSize;
	Reserve = MagazineSize * 3;

	// attach the meshes to the owner
	WeaponOwner->AttachWeaponMeshes(this);
}

void AShooterWeapon::EndPlay(EEndPlayReason::Type EndPlayReason)
{
	ImpactPresentation.Clear(GetWorld());
	Super::EndPlay(EndPlayReason);

	// clear the refire timer
	GetWorld()->GetTimerManager().ClearTimer(RefireTimer);
}

void AShooterWeapon::OnOwnerDestroyed(AActor* DestroyedActor)
{
	// ensure this weapon is destroyed when the owner is destroyed
	Destroy();
}

void AShooterWeapon::ActivateWeapon(const FName& OwnerTag)
{
	bWeaponActive = true;
	// save the owner tag for perception noise detection
	NoiseOwnerTag = OwnerTag;

	// unhide this weapon
	SetActorHiddenInGame(false);

	// notify the owner
	WeaponOwner->OnWeaponActivated(this);
	// Initial inventory construction may activate two weapons before selecting a playable slot.
	if (const auto* Player = Cast<AShooterCharacter>(PawnOwner); Player && Player->CrossSlotIndex() > 0)
	{
		EmitCue(ECrossWeaponCue::Equip);
	}
}

void AShooterWeapon::DeactivateWeapon()
{
	bWeaponActive = false;
	// ensure we're no longer firing this weapon while deactivated
	StopFiring();

	// hide the weapon
	SetActorHiddenInGame(true);

	// notify the owner
	WeaponOwner->OnWeaponDeactivated(this);
}

ECrossWeaponState AShooterWeapon::CrossGetFireState(bool bActionAllowed, bool bEquipping, bool bReloading) const
{
	const UWorld* World = GetWorld();
	const AShooterGameMode* Mode = World ? World->GetAuthGameMode<AShooterGameMode>() : nullptr;
	return CrossWeaponFeedback::Classify(bActionAllowed && bWeaponActive && WeaponOwner && IsValid(PawnOwner.Get()) &&
		!IsActorBeingDestroyed() && Mode && Mode->CanFight() &&
		(!PawnOwner->IsA<AShooterCharacter>() || !Mode->IsPlantingObjective()), bEquipping, bReloading,
		CurrentBullets <= 0, World && World->GetTimeSeconds() < NextReadyAt);
}

void AShooterWeapon::EmitCue(ECrossWeaponCue Cue)
{
	if (UWorld* World = GetWorld())
	{
		LastCue.Record(Cue, World->GetTimeSeconds());
		CrossWeaponFeedback::Play(PawnOwner.Get(), Cue, Cue == ECrossWeaponCue::Shot && !bFullAuto);
	}
}

void AShooterWeapon::QueueNextShot()
{
	// Use the remaining interval, not a new full period. Repeated presses cannot postpone the pending shot.
	if (UWorld* World = GetWorld())
	{
		if (!World->GetTimerManager().IsTimerActive(RefireTimer))
		{
			const float Delay = FMath::Max(.001f, static_cast<float>(NextReadyAt - World->GetTimeSeconds()));
			World->GetTimerManager().SetTimer(RefireTimer, this, &AShooterWeapon::FireQueued, Delay, false);
		}
	}
}

void AShooterWeapon::FireQueued()
{
	// TimerManager still considers the callback active while it executes.
	// Release the old handle so this shot can schedule its successor without moving a pending shot.
	RefireTimer.Invalidate();
	Fire();
}

void AShooterWeapon::StartFiring()
{
	const bool bPlayer = Cast<AShooterCharacter>(PawnOwner) != nullptr;
	if (bPlayer && bIsFiring)
	{
		return; // A press edge is latched until released or explicitly cancelled, including dry fire.
	}

	const ECrossWeaponState State = CrossGetFireState();
	bIsFiring = State != ECrossWeaponState::Blocked;
	switch (State)
	{
	case ECrossWeaponState::Ready:
		Fire();
		break;
	case ECrossWeaponState::Cooldown:
		if (bFullAuto)
		{
			QueueNextShot();
		}
		else if (!bPlayer && !GetWorld()->GetTimerManager().IsTimerActive(RefireTimer))
		{
			// Template NPC uses the refire callback to submit a new semi-auto press.
			const float Delay = FMath::Max(.001f, static_cast<float>(NextReadyAt - GetWorld()->GetTimeSeconds()));
			GetWorld()->GetTimerManager().SetTimer(RefireTimer, this, &AShooterWeapon::FireCooldownExpired, Delay, false);
		}
		break;
	case ECrossWeaponState::Empty:
		if (bPlayer && GetWorld()->GetTimeSeconds() >= DryCueAllowedAt)
		{
			DryCueAllowedAt = GetWorld()->GetTimeSeconds() + .14;
			EmitCue(ECrossWeaponCue::Dry);
		}
		break;
	default:
		break;
	}
}

void AShooterWeapon::StopFiring()
{
	// lower the firing flag
	bIsFiring = false;

	// clear the refire timer
	GetWorld()->GetTimerManager().ClearTimer(RefireTimer);
}

void AShooterWeapon::Fire()
{
	if (!bIsFiring)
	{
		return;
	}
	const ECrossWeaponState State = CrossGetFireState();
	if (State != ECrossWeaponState::Ready)
	{
		if (bFullAuto && State == ECrossWeaponState::Cooldown)
		{
			QueueNextShot();
		}
		return;
	}

	/* Snapshot the same viewpoint that produced the holder's target BEFORE adding recoil.
	   Both Crossline character types sample their camera component, including crouch/head offsets. */
	const ATP_FirstPersonCharacter* Holder = Cast<ATP_FirstPersonCharacter>(PawnOwner);
	const UCameraComponent* View = Holder ? Holder->GetFirstPersonCameraComponent() : nullptr;
	const FVector Start = View ? View->GetComponentLocation() : PawnOwner->GetPawnViewLocation();
	const FVector Target = WeaponOwner->GetWeaponTargetLocation();

	NextReadyAt = GetWorld()->GetTimeSeconds() + FMath::Max(.01f, RefireRate);
	WeaponOwner->PlayFiringMontage(FiringMontage);
	WeaponOwner->AddWeaponRecoil(FiringRecoil);
	if (--CurrentBullets <= 0 && !Cast<AShooterCharacter>(PawnOwner))
	{
		CurrentBullets = MagazineSize;
	}
	WeaponOwner->UpdateWeaponHUD(CurrentBullets, MagazineSize);

	EmitCue(ECrossWeaponCue::Shot);

	// make noise so the AI perception system can hear us
	MakeNoise(ShotLoudness, PawnOwner, PawnOwner->GetActorLocation(), ShotNoiseRange, NoiseOwnerTag);
    if (PawnOwner->IsA<AShooterCharacter>())
    {
        if (auto* Mode=GetWorld()->GetAuthGameMode<AShooterGameMode>())
        {
            Mode->RecordPlayerGunshot();
            Mode->ReportPlayerNoise(PawnOwner->GetActorLocation());
        }
    }

	ResolveInstantHit(Start, Target);
	// Damage is synchronous now: a match callback may stop firing, end the round or remove the holder.
	if (!bIsFiring || IsActorBeingDestroyed() || !IsValid(PawnOwner.Get()) ||
		!GetWorld()->GetAuthGameMode<AShooterGameMode>() || !GetWorld()->GetAuthGameMode<AShooterGameMode>()->CanFight())
	{
		return;
	}

	if (bFullAuto)
	{
		// No timer and no repeated dry sound when a held trigger runs the magazine empty.
		if (CurrentBullets > 0)
		{
			QueueNextShot();
		}
	}
	else if (!Cast<AShooterCharacter>(PawnOwner))
	{
		const float Delay = FMath::Max(.001f, static_cast<float>(NextReadyAt - GetWorld()->GetTimeSeconds()));
		GetWorld()->GetTimerManager().SetTimer(RefireTimer, this, &AShooterWeapon::FireCooldownExpired, Delay, false);
	}
}

void AShooterWeapon::FireCooldownExpired()
{
	RefireTimer.Invalidate();
	if (bIsFiring && WeaponOwner && CrossGetFireState() != ECrossWeaponState::Blocked)
	{
		WeaponOwner->OnSemiWeaponRefire();
	}
}
void AShooterWeapon::ResolveInstantHit(const FVector& Start, const FVector& TargetLocation)
{
	UWorld* World = GetWorld();
	const bool bDiagnostics = FParse::Param(FCommandLine::Get(), TEXT("CrosslineImpactDiagnostics")) &&
		(!PawnOwner || PawnOwner->IsA<AShooterCharacter>());
	if (bDiagnostics)
		UE_LOG(LogTemp, Display, TEXT("CROSSLINE_IMPACT_TRACE begin weapon=%s owner=%s start=%s target=%s"),
			*GetName(), *GetNameSafe(PawnOwner.Get()), *Start.ToCompactString(), *TargetLocation.ToCompactString());
	const FVector Direction = (TargetLocation - Start).GetSafeNormal();
	if (!World || !PawnOwner || Start.ContainsNaN() || TargetLocation.ContainsNaN() || Direction.IsNearlyZero())
	{
		if (bDiagnostics) UE_LOG(LogTemp, Display, TEXT("CROSSLINE_IMPACT_TRACE reject bad_start_or_owner world=%d owner=%d safe_direction=%d"),
			World != nullptr, IsValid(PawnOwner.Get()), !Direction.IsNearlyZero());
		return;
	}
	// The holder may return the exact impact surface, so allow a tiny endpoint tolerance.
	// A second visibility check below still respects the first surface.
	const FVector End = TargetLocation + Direction * 2.0;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(CrosslineInstantHit), false, PawnOwner.Get());
	Params.AddIgnoredActor(this);
	FHitResult Solid, Visible;
	// GameTraceChannel1 is the project's Projectile response (Trigger ignores it; pawn capsules block it).
	// Visibility is also authoritative cover, including meshes authored to block only the camera aim trace.
	const bool bSolid = World->LineTraceSingleByChannel(Solid, Start, End, ECC_GameTraceChannel1, Params);
	const bool bVisible = World->LineTraceSingleByChannel(Visible, Start, End, ECC_Visibility, Params);
	const FHitResult* Hit = bVisible && (!bSolid || Visible.Time <= Solid.Time) ? &Visible : (bSolid ? &Solid : nullptr);
	if (bDiagnostics)
		UE_LOG(LogTemp, Display, TEXT("CROSSLINE_IMPACT_TRACE resolved solid=%d visibility=%d actor=%s component=%s block=%d penetrating=%d impact=%s normal=%s"),
			bSolid, bVisible, *GetNameSafe(Hit ? Hit->GetActor() : nullptr), *GetNameSafe(Hit ? Hit->GetComponent() : nullptr),
			Hit && Hit->bBlockingHit, Hit && Hit->bStartPenetrating,
			*(Hit ? Hit->ImpactPoint : FVector::ZeroVector).ToCompactString(), *(Hit ? Hit->ImpactNormal : FVector::ZeroVector).ToCompactString());
	if (!Hit)
	{
		return;
	}

	ACharacter* Victim = Cast<ACharacter>(Hit->GetActor());
	const AShooterProjectile* Tuning = ProjectileClass ? ProjectileClass.GetDefaultObject() : GetDefault<AShooterProjectile>();
	const bool bOpposingSide = Victim && (PawnOwner->IsA<AShooterCharacter>() != Victim->IsA<AShooterCharacter>());
	if (Victim && bOpposingSide && Victim->CanBeDamaged())
	{
		float AppliedDamage=Tuning->GetInstantHitDamage();
        auto* Opponent=PawnOwner->IsA<AShooterCharacter>() ? Cast<AShooterNPC>(Victim) : nullptr;
        const float Before=Opponent ? FMath::Max(0.f,Opponent->CurrentHP) : 0.f;
		UGameplayStatics::ApplyPointDamage(Victim, AppliedDamage, Direction, *Hit,
			PawnOwner->GetController(), this, Tuning->GetInstantHitDamageType());
        if (Opponent && Before>0.f)
            if (auto* Mode=World->GetAuthGameMode<AShooterGameMode>())
                Mode->RecordPlayerGunHit(Before-FMath::Max(0.f,Opponent->CurrentHP),Opponent->CurrentHP<=0.f);
	}
	else if (!Victim && Hit->GetComponent() && Hit->GetComponent()->IsSimulatingPhysics())
	{
		Hit->GetComponent()->AddImpulseAtLocation(Direction * Tuning->GetInstantHitImpulse(), Hit->ImpactPoint, Hit->BoneName);
	}

	if (!Victim && IsValid(PawnOwner.Get()))
	{
		ImpactPresentation.OnSceneryImpact(*PawnOwner, *Hit, Start);
	}
	else if (bDiagnostics)
	{
		UE_LOG(LogTemp, Display, TEXT("CROSSLINE_IMPACT_TRACE no_scenery victim=%s owner_valid=%d"),
			*GetNameSafe(Victim), IsValid(PawnOwner.Get()));
	}
}
const TSubclassOf<UAnimInstance>& AShooterWeapon::GetFirstPersonAnimInstanceClass() const
{
	return FirstPersonAnimInstanceClass;
}

const TSubclassOf<UAnimInstance>& AShooterWeapon::GetThirdPersonAnimInstanceClass() const
{
	return ThirdPersonAnimInstanceClass;
}

void AShooterWeapon::CrossNoteReloadStarted()
{
	if (CrossCanReload() && CrossGetFireState() != ECrossWeaponState::Blocked)
	{
		StopFiring();
		EmitCue(ECrossWeaponCue::ReloadStart);
	}
}

void AShooterWeapon::CrossFinishReload()
{
	if (CrossGetFireState() == ECrossWeaponState::Blocked || !CrossCanReload())
	{
		return;
	}
	const int32 Refill = FMath::Min(Reserve, MagazineSize - CurrentBullets);
	CurrentBullets += Refill;
	Reserve -= Refill;
	WeaponOwner->UpdateWeaponHUD(CurrentBullets, MagazineSize);
	EmitCue(ECrossWeaponCue::ReloadComplete);
}
