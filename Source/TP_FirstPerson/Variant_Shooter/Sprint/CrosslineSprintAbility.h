#pragma once

#include "Abilities/GameplayAbility.h"
#include "NativeGameplayTags.h"
#include "CrosslineSprintAbility.generated.h"

namespace CrosslineSprintTags
{
    UE_DECLARE_GAMEPLAY_TAG_EXTERN(Sprinting);
    UE_DECLARE_GAMEPLAY_TAG_EXTERN(Exhausted);
}

UCLASS()
class UCrosslineSprintAbility : public UGameplayAbility
{
    GENERATED_BODY()

public:
    UCrosslineSprintAbility();
    virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle,
        const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags = nullptr,
        const FGameplayTagContainer* TargetTags = nullptr, FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;

protected:
    virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
        const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

private:
    UFUNCTION()
    void OnStaminaThreshold(bool bEmpty, float CurrentStamina);
};
