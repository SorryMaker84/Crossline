#include "CrosslineSprintStamina.h"
#include "AbilitySystemComponent.h"
#include "NativeGameplayTags.h"

UE_DEFINE_GAMEPLAY_TAG_STATIC(StaminaDeltaTag, "Data.Movement.StaminaDelta");

UCrosslineExhaustionEffect::UCrosslineExhaustionEffect()
{
    DurationPolicy = EGameplayEffectDurationType::HasDuration;
}

UCrosslineSprintStaminaEffect::UCrosslineSprintStaminaEffect()
{
    DurationPolicy = EGameplayEffectDurationType::Instant;
    FSetByCallerFloat Amount;
    Amount.DataTag = StaminaDeltaTag;
    FGameplayModifierInfo& Modifier = Modifiers.AddDefaulted_GetRef();
    Modifier.Attribute = UCrosslineSprintAttributeSet::GetStaminaAttribute();
    Modifier.ModifierOp = EGameplayModOp::Additive;
    Modifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(Amount);
}

void UCrosslineSprintStaminaEffect::ApplyDelta(UAbilitySystemComponent& AbilitySystem, float Delta)
{
    if (Delta == 0.f) return;
    const FGameplayEffectSpecHandle Spec = AbilitySystem.MakeOutgoingSpec(StaticClass(), 1.f, AbilitySystem.MakeEffectContext());
    if (Spec.IsValid())
    {
        Spec.Data->SetSetByCallerMagnitude(StaminaDeltaTag, Delta);
        AbilitySystem.ApplyGameplayEffectSpecToSelf(*Spec.Data.Get());
    }
}
