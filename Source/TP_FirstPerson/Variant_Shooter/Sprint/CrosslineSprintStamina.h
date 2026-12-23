#pragma once

#include "AttributeSet.h"
#include "GameplayEffect.h"
#include "CrosslineSprintStamina.generated.h"

UCLASS()
class UCrosslineSprintAttributeSet : public UAttributeSet
{
    GENERATED_BODY()

public:
    GAMEPLAYATTRIBUTE_PROPERTY_GETTER(UCrosslineSprintAttributeSet, Stamina)

private:
    UPROPERTY(BlueprintReadOnly, Category="Sprint", meta=(AllowPrivateAccess="true"))
    FGameplayAttributeData Stamina;
};

/** One signed additive modifier serves both consumption and recovery. */
UCLASS()
class UCrosslineSprintStaminaEffect : public UGameplayEffect
{
    GENERATED_BODY()

public:
    UCrosslineSprintStaminaEffect();
    static void ApplyDelta(UAbilitySystemComponent& AbilitySystem, float Delta);
};

/** Short lockout on depletion only. The effect owns its tag, independent of the sprint ability. */
UCLASS()
class UCrosslineExhaustionEffect : public UGameplayEffect
{
    GENERATED_BODY()

public:
    UCrosslineExhaustionEffect();
};
