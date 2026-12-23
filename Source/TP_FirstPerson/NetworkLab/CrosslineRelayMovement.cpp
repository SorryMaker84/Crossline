#include "NetworkLab/CrosslineRelay.h"

#include "Components/CapsuleComponent.h"
#include "Engine/World.h"

namespace CrosslineRelay
{
    class FSavedRelayMove final : public FSavedMove_Character
    {
    public:
        bool bSprint = false;

        virtual void Clear() override
        {
            FSavedMove_Character::Clear();
            bSprint = false;
        }

        virtual void SetMoveFor(ACharacter* Runner, float Delta, const FVector& Accel,
            FNetworkPredictionData_Client_Character& Data) override
        {
            FSavedMove_Character::SetMoveFor(Runner, Delta, Accel, Data);
            bSprint = CastChecked<UCrosslineRelayMovement>(Runner->GetCharacterMovement())->bSprintHeld;
        }

        virtual uint8 GetCompressedFlags() const override
        {
            return FSavedMove_Character::GetCompressedFlags() | (bSprint ? FLAG_Custom_0 : 0);
        }

        virtual bool CanCombineWith(const FSavedMovePtr& Next, ACharacter* Runner, float Delta) const override
        {
            if (bSprint != ((Next->GetCompressedFlags() & FLAG_Custom_0) != 0)) return false;
            return FSavedMove_Character::CanCombineWith(Next, Runner, Delta);
        }

        virtual void PrepMoveFor(ACharacter* Runner) override
        {
            FSavedMove_Character::PrepMoveFor(Runner);
            CastChecked<UCrosslineRelayMovement>(Runner->GetCharacterMovement())->bSprintHeld = bSprint;
        }
    };

    class FRelayPrediction final : public FNetworkPredictionData_Client_Character
    {
    public:
        explicit FRelayPrediction(const UCharacterMovementComponent& Move)
            : FNetworkPredictionData_Client_Character(Move) {}
        virtual FSavedMovePtr AllocateNewMove() override { return MakeShared<FSavedRelayMove>(); }
    };
}

FNetworkPredictionData_Client* UCrosslineRelayMovement::GetPredictionData_Client() const
{
    if (!ClientPredictionData)
        const_cast<UCrosslineRelayMovement*>(this)->ClientPredictionData = new CrosslineRelay::FRelayPrediction(*this);
    return ClientPredictionData;
}

void UCrosslineRelayMovement::UpdateFromCompressedFlags(uint8 Flags)
{
    Super::UpdateFromCompressedFlags(Flags);
    bSprintHeld = (Flags & FSavedMove_Character::FLAG_Custom_0) != 0;
}

bool UCrosslineRelayMovement::CanSprint() const
{
    auto* Member = CharacterOwner ? CharacterOwner->GetPlayerState<ACrosslineRelayPlayer>() : nullptr;
    if (!Member) return false;
    if (CharacterOwner->GetLocalRole() == ROLE_SimulatedProxy) return Member->bSprinting;
    // A client predicts using the last received budget. Only authority drains it.
    return bSprintHeld && !Member->bExhausted && Member->Reserve > 0 && Member->Reserve <= 100;
}

float UCrosslineRelayMovement::GetMaxSpeed() const
{
    if (MovementMode != MOVE_Flying) return Super::GetMaxSpeed();
    const auto* Match = GetWorld() ? GetWorld()->GetGameState<ACrosslineRelayState>() : nullptr;
    if (!Match || Match->Board.Phase != ERelayPhase::Racing) return 0.f;
    return CanSprint() ? 720.f : 425.f;
}

ACrosslineRelayRunner::ACrosslineRelayRunner(const FObjectInitializer& Initializer)
    : Super(Initializer.SetDefaultSubobjectClass<UCrosslineRelayMovement>(ACharacter::CharacterMovementComponentName))
{
    PrimaryActorTick.bCanEverTick = true;
    GetCapsuleComponent()->InitCapsuleSize(43.f, 80.f);
    auto* Move = GetCharacterMovement();
    Move->DefaultLandMovementMode = MOVE_Flying;
    Move->SetPlaneConstraintNormal(FVector::UpVector);
    Move->SetPlaneConstraintOrigin(FVector(0., 0., 100.));
    Move->SetPlaneConstraintEnabled(true);
    Move->MaxAcceleration = 4600.f;
    Move->BrakingDecelerationFlying = 6800.f;
    Move->bUseControllerDesiredRotation = false;
}

void ACrosslineRelayRunner::ResetRunner(const FVector& Position)
{
    if (!HasAuthority()) return;
    ReserveExact = 100.f;
    if (auto* Member = GetPlayerState<ACrosslineRelayPlayer>())
    {
        Member->Reserve = 100;
        Member->bExhausted = Member->bSprinting = false;
        Member->ForceNetUpdate();
    }
    GetCharacterMovement()->StopMovementImmediately();
    SetActorLocation(Position, false, nullptr, ETeleportType::TeleportPhysics);
    ForceNetUpdate();
}

void ACrosslineRelayRunner::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!HasAuthority()) return;
    auto* Member = GetPlayerState<ACrosslineRelayPlayer>();
    auto* Match = GetWorld()->GetGameState<ACrosslineRelayState>();
    if (!Member || !Match) return;
    auto* Move = CastChecked<UCrosslineRelayMovement>(GetCharacterMovement());
    const bool bRunning = Match->Board.Phase == ERelayPhase::Racing && Move->CanSprint()
        && GetVelocity().SizeSquared2D() > FMath::Square(50.) && !Move->GetCurrentAcceleration().IsNearlyZero();
    ReserveExact = FMath::Clamp(ReserveExact + (bRunning ? -34.f : 24.f) * DeltaSeconds, 0.f, 100.f);
    if (ReserveExact <= 0.f) Member->bExhausted = true;
    else if (ReserveExact >= 25.f) Member->bExhausted = false;
    Member->Reserve = uint8(FMath::CeilToInt(ReserveExact));
    Member->bSprinting = bRunning && !Member->bExhausted;
}
