#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemComponent.h"
#include "CrosslineSprintComponent.generated.h"

class AShooterCharacter;

/** Pawn-owned ability system for the local player's sprint and stamina. */
UCLASS()
class TP_FIRSTPERSON_API UCrosslineSprintComponent : public UAbilitySystemComponent
{
    GENERATED_BODY()

public:
    void InitializeForPawn();
    void SetSprintHeld(bool bHeld);
    void StopSprint();
    bool IsSprinting() const;
    bool IsExhausted() const;
    float GetStaminaFraction() const;
    float GetSprintSpeed() const;

protected:
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
    friend class UCrosslineSprintAbility;

    bool AcceptsSprintInput() const;
    bool CanBeginSprint() const;
    bool HasRunningMovement() const;
    void UpdateSprint();
    void SettleElapsedTime();
    void BeginExhaustion();
    void ScheduleNextUpdate();

    TWeakObjectPtr<AShooterCharacter> Character;
    FGameplayAbilitySpecHandle SprintHandle;
    FActiveGameplayEffectHandle ExhaustionHandle;
    FTimerHandle UpdateTimer;
    FVector LastLocation = FVector::ZeroVector;
    double LastUpdateTime = 0.;
    bool bSprintHeld = false;
};
