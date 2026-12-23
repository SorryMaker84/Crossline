#pragma once
#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "CrosslineMovementComponent.generated.h"

/** Offline player ground response only. The engine still handles sweeps, floors, slopes, steps and jumping. */
UCLASS()
class UCrosslineMovementComponent : public UCharacterMovementComponent
{
    GENERATED_BODY()
public:
    UCrosslineMovementComponent();
    void SetSlowWalk(bool bEnabled){bSlowWalk=bEnabled;}
    bool IsSlowWalking()const{return bSlowWalk && IsMovingOnGround() && !IsCrouching();}
    virtual float GetMaxSpeed() const override;
protected:
    virtual void CalcVelocity(float DeltaTime,float Friction,bool bFluid,float BrakingDeceleration) override;
private:
    bool bSlowWalk=false;
};
