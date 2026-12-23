#include "CrosslineSprintAbility.h"
#include "CrosslineSprintComponent.h"
#include "CrosslineSprintStamina.h"
#include "Abilities/Tasks/AbilityTask_WaitAttributeChangeThreshold.h"

namespace CrosslineSprintTags
{
    UE_DEFINE_GAMEPLAY_TAG(Sprinting, "State.Movement.Sprinting");
    UE_DEFINE_GAMEPLAY_TAG(Exhausted, "State.Movement.Exhausted");
}

UCrosslineSprintAbility::UCrosslineSprintAbility()
{
    InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
    NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;
    ActivationOwnedTags.AddTag(CrosslineSprintTags::Sprinting);
    ActivationBlockedTags.AddTag(CrosslineSprintTags::Exhausted);
}

bool UCrosslineSprintAbility::CanActivateAbility(const FGameplayAbilitySpecHandle Handle,
    const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags,
    const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
    const auto* Sprint = ActorInfo ? Cast<UCrosslineSprintComponent>(ActorInfo->AbilitySystemComponent.Get()) : nullptr;
    return Sprint && Sprint->CanBeginSprint() &&
        Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags);
}

void UCrosslineSprintAbility::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
    const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
    const FGameplayEventData* TriggerEventData)
{
    if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
    {
        EndAbility(Handle, ActorInfo, ActivationInfo, false, true);
        return;
    }

    // React even when a different effect spends the last point between movement samples.
    auto* Watch = UAbilityTask_WaitAttributeChangeThreshold::WaitForAttributeChangeThreshold(
        this, UCrosslineSprintAttributeSet::GetStaminaAttribute(),
        EWaitAttributeChangeComparison::LessThanOrEqualTo, 0.f, true);
    Watch->OnChange.AddDynamic(this, &UCrosslineSprintAbility::OnStaminaThreshold);
    Watch->ReadyForActivation();
}

void UCrosslineSprintAbility::OnStaminaThreshold(bool bEmpty, float CurrentStamina)
{
    // The task also emits an initial value on activation.
    if (!bEmpty || !IsActive()) return;
    if (auto* Sprint = Cast<UCrosslineSprintComponent>(GetAbilitySystemComponentFromActorInfo()))
        Sprint->BeginExhaustion();
    EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), false, false);
}
