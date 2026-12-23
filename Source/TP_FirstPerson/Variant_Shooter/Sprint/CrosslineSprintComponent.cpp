#include "CrosslineSprintComponent.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "CrosslineSprintAbility.h"
#include "CrosslineSprintSettings.h"
#include "CrosslineSprintStamina.h"
#include "ShooterCharacter.h"
#include "ShooterGameMode.h"
#include "ShooterWeapon.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "TimerManager.h"

namespace
{
    constexpr float SprintUpdateSeconds = .05f;
    constexpr float RecoveryLockFraction = .05f;
}

void UCrosslineSprintComponent::InitializeForPawn()
{
    auto* Pawn = Cast<AShooterCharacter>(GetOwner());
    if (!Pawn || !Pawn->HasAuthority() || Pawn->GetNetMode() != NM_Standalone) return;

    Character = Pawn;
    InitAbilityActorInfo(Pawn, Pawn);
    if (SprintHandle.IsValid()) return;

    InitStats(UCrosslineSprintAttributeSet::StaticClass(), nullptr);
    SetNumericAttributeBase(UCrosslineSprintAttributeSet::GetStaminaAttribute(), GetDefault<UCrosslineSprintSettings>()->MaxStamina);
    SprintHandle = GiveAbility(FGameplayAbilitySpec(UCrosslineSprintAbility::StaticClass(), 1));
    LastUpdateTime = GetWorld()->GetTimeSeconds();
    LastLocation = Pawn->GetActorLocation();
}

bool UCrosslineSprintComponent::AcceptsSprintInput() const
{
    const auto* Pawn = Character.Get();
    if (!Pawn || !Pawn->IsLocallyControlled() || Pawn->IsDead() || !Pawn->CrossHasGameplayInput() || Pawn->CrossIsReloading()) return false;
    const auto* Weapon = Pawn->CrossGun();
    if (Weapon && (Weapon->IsTriggerHeld() || Weapon->CrossGetFireState() == ECrossWeaponState::Cooldown)) return false;
    const auto* Mode = GetWorld()->GetAuthGameMode<AShooterGameMode>();
    return Mode && Mode->CanFight() && !Mode->IsPlantingObjective();
}

bool UCrosslineSprintComponent::HasRunningMovement() const
{
    const auto* Pawn = Character.Get();
    const auto* Movement = Pawn ? Pawn->GetCharacterMovement() : nullptr;
    return Movement && Movement->IsMovingOnGround() && !Movement->IsCrouching() && !Movement->bWantsToCrouch &&
        !Pawn->CrossIsWalking() && Movement->GetCurrentAcceleration().SizeSquared2D() > 1. &&
        Movement->Velocity.SizeSquared2D() > 1.;
}

bool UCrosslineSprintComponent::CanBeginSprint() const
{
    return bSprintHeld && AcceptsSprintInput() && HasRunningMovement() &&
        GetNumericAttribute(UCrosslineSprintAttributeSet::GetStaminaAttribute()) > 0.f;
}

void UCrosslineSprintComponent::SetSprintHeld(bool bHeld)
{
    if (!bHeld)
    {
        StopSprint();
        return;
    }
    // Drop a press during the lockout instead of queuing it for the first free frame.
    if (bSprintHeld || !SprintHandle.IsValid() || IsExhausted() || !AcceptsSprintInput()) return;
    bSprintHeld = true;
    UpdateSprint();
}

void UCrosslineSprintComponent::StopSprint()
{
    if (!SprintHandle.IsValid() || (!bSprintHeld && !IsSprinting())) return;
    SettleElapsedTime();
    bSprintHeld = false;
    if (IsSprinting()) CancelAbilityHandle(SprintHandle);
    ScheduleNextUpdate();
}

bool UCrosslineSprintComponent::IsSprinting() const
{
    return HasMatchingGameplayTag(CrosslineSprintTags::Sprinting);
}

bool UCrosslineSprintComponent::IsExhausted() const
{
    return HasMatchingGameplayTag(CrosslineSprintTags::Exhausted);
}

void UCrosslineSprintComponent::BeginExhaustion()
{
    bSprintHeld = false;
    LastUpdateTime = GetWorld()->GetTimeSeconds();
    if (IsExhausted()) return;
    const auto* Settings = GetDefault<UCrosslineSprintSettings>();
    if (Settings->MaxStamina <= 0.f || Settings->RecoveryPerSecond <= 0.f) return;

    const auto Spec = MakeOutgoingSpec(UCrosslineExhaustionEffect::StaticClass(), 1.f, MakeEffectContext());
    if (!Spec.IsValid()) return;
    // Recover from zero to the first 5% while the tag blocks new attempts. World time freezes on pause.
    Spec.Data->SetDuration(Settings->MaxStamina * RecoveryLockFraction / Settings->RecoveryPerSecond, true);
    Spec.Data->DynamicGrantedTags.AddTag(CrosslineSprintTags::Exhausted);
    ExhaustionHandle = ApplyGameplayEffectSpecToSelf(*Spec.Data.Get());
}

float UCrosslineSprintComponent::GetStaminaFraction() const
{
    if (!SprintHandle.IsValid()) return 0.f;
    const float Max = GetDefault<UCrosslineSprintSettings>()->MaxStamina;
    return Max > 0.f ? FMath::Clamp(GetNumericAttribute(UCrosslineSprintAttributeSet::GetStaminaAttribute()) / Max, 0.f, 1.f) : 0.f;
}

float UCrosslineSprintComponent::GetSprintSpeed() const
{
    return GetDefault<UCrosslineSprintSettings>()->SprintSpeed;
}

void UCrosslineSprintComponent::SettleElapsedTime()
{
    const auto* Pawn = Character.Get();
    if (!Pawn) return;
    const double Now = GetWorld()->GetTimeSeconds();
    const float Elapsed = static_cast<float>(FMath::Max(0., Now - LastUpdateTime));
    const FVector Location = Pawn->GetActorLocation();
    const bool bTraveled = FVector::DistSquaredXY(Location, LastLocation) > UE_SMALL_NUMBER;
    LastLocation = Location;
    LastUpdateTime = Now;

    const auto* Settings = GetDefault<UCrosslineSprintSettings>();
    const float Stamina = GetNumericAttribute(UCrosslineSprintAttributeSet::GetStaminaAttribute());
    // A held direction against a wall can leave acceleration nonzero without moving the capsule.
    if (IsSprinting())
    {
        if (bTraveled)
        {
            UCrosslineSprintStaminaEffect::ApplyDelta(*this, -FMath::Min(Stamina, Elapsed * Settings->DrainPerSecond));
        }
    }
    else
    {
        UCrosslineSprintStaminaEffect::ApplyDelta(*this, FMath::Min(Settings->MaxStamina - Stamina, Elapsed * Settings->RecoveryPerSecond));
    }
}

void UCrosslineSprintComponent::UpdateSprint()
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Crossline_SprintUpdate);
    SettleElapsedTime();
    // Keep the held-input guard for the inactive state (e.g. walking with V held).
    if (bSprintHeld && (!AcceptsSprintInput() || GetNumericAttribute(UCrosslineSprintAttributeSet::GetStaminaAttribute()) <= 0.f))
    {
        bSprintHeld = false;
    }
    const bool bWantsToRun = bSprintHeld && HasRunningMovement();
    if (!bWantsToRun && IsSprinting()) CancelAbilityHandle(SprintHandle);
    else if (bWantsToRun && !IsSprinting()) TryActivateAbility(SprintHandle, false);
    ScheduleNextUpdate();
}

void UCrosslineSprintComponent::ScheduleNextUpdate()
{
    auto* World = GetWorld();
    if (!World) return;
    auto& Timers = World->GetTimerManager();
    const auto* Settings = GetDefault<UCrosslineSprintSettings>();
    const bool bRecovering = Settings->RecoveryPerSecond > 0.f &&
        GetNumericAttribute(UCrosslineSprintAttributeSet::GetStaminaAttribute()) < Settings->MaxStamina;
    if (Character.IsValid() && (bSprintHeld || bRecovering))
    {
        // One sample per wakeup; the world-time interval also accounts for frames longer than this period.
        Timers.SetTimer(UpdateTimer, this, &UCrosslineSprintComponent::UpdateSprint, SprintUpdateSeconds, false);
    }
    else
    {
        Timers.ClearTimer(UpdateTimer);
    }
}

void UCrosslineSprintComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    bSprintHeld = false;
    if (auto* World = GetWorld()) World->GetTimerManager().ClearTimer(UpdateTimer);
    if (SprintHandle.IsValid()) CancelAbilityHandle(SprintHandle);
    if (ExhaustionHandle.IsValid() && GetActiveGameplayEffect(ExhaustionHandle))
        RemoveActiveGameplayEffect(ExhaustionHandle);
    Super::EndPlay(EndPlayReason);
}
