#include "CrosslineMovementComponent.h"
#include "CrosslineMovementCore.h"
#include "ShooterCharacter.h"

using namespace CrosslineLocomotion;

UCrosslineMovementComponent::UCrosslineMovementComponent()
{
    MaxWalkSpeed=RunSpeed;
    MaxWalkSpeedCrouched=CrouchSpeed;
    MaxAcceleration=GroundAccel;
    AirControl=AirSteer;
    JumpZVelocity=JumpSpeed;
    BrakingDecelerationFalling=LandingBrake;
    GetNavAgentPropertiesRef().bCanCrouch=true;
    // Use regular Unreal walking substeps rather than overriding collision movement.
    MaxSimulationTimeStep=.025f;
    MaxSimulationIterations=8;
}

float UCrosslineMovementComponent::GetMaxSpeed()const
{
    const float Default=Super::GetMaxSpeed();
    if (IsSlowWalking()) return StandingSpeed(Default, true);
    if (IsMovingOnGround() && !IsCrouching() && !bWantsToCrouch)
    {
        const auto* Player = Cast<AShooterCharacter>(CharacterOwner);
        const auto* Sprint = Player ? Player->GetCrossSprint() : nullptr;
        if (Sprint && Sprint->IsSprinting()) return Sprint->GetSprintSpeed();
    }
    return Default;
}

void UCrosslineMovementComponent::CalcVelocity(float DeltaTime,float Friction,bool bFluid,float BrakingDeceleration)
{
    // Keep UE's velocity rules for nav-driven, falling, root-motion, and other movements.
    if(MovementMode!=MOVE_Walking || !CharacterOwner || bFluid || !HasValidData() ||
        HasAnimRootMotion() || CurrentRootMotion.HasActiveRootMotionSources() || bHasRequestedVelocity || bForceMaxAccel)
    {
        Super::CalcVelocity(DeltaTime,Friction,bFluid,BrakingDeceleration);
        return;
    }
    const double Speed=GetMaxSpeed()*FMath::Clamp(GetAnalogInputModifier(),0.f,1.f);
    const FVector Wish=Acceleration.GetSafeNormal2D()*Speed;
    const Vec Next=StepGround({Velocity.X,Velocity.Y},{Wish.X,Wish.Y},DeltaTime);
    Velocity.X=Next.X; Velocity.Y=Next.Y;
}
