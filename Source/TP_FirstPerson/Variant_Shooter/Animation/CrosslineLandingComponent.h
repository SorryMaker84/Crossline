#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/EngineTypes.h"
#include "CrosslineLandingComponent.generated.h"

class ACharacter;
class UAnimInstance;
class UAudioComponent;
class USoundWave;
enum class EVisibilityBasedAnimTickOption : uint8;

/** Local touchdown feedback. Collision and locomotion remain owned by CharacterMovement. */
UCLASS()
class UCrosslineLandingComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UCrosslineLandingComponent();

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
    UFUNCTION()
    void MovementChanged(ACharacter* Character, EMovementMode Previous, uint8 PreviousCustom);

    UFUNCTION()
    void Touchdown(const FHitResult& Hit);

    UPROPERTY()
    TObjectPtr<USoundWave> Step;

    TWeakObjectPtr<UAudioComponent> LastSound;
    double AirStart = -1.;

};
