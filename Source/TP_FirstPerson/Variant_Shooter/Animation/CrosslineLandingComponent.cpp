#include "CrosslineLandingComponent.h"
#include "ShooterCharacter.h"
#include "ShooterGameMode.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWave.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    bool CanHearLanding(const AShooterCharacter* Player)
    {
        if (!Player || !Player->IsLocallyControlled() || !Player->IsPlayerControlled() ||
            Player->IsDead() || !Player->CrossHasGameplayInput()) return false;
        const auto* Mode = Player->GetWorld()->GetAuthGameMode<AShooterGameMode>();
        return Mode && Mode->CanFight();
    }
}

UCrosslineLandingComponent::UCrosslineLandingComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
    static ConstructorHelpers::FObjectFinder<USoundWave> Audio(
        TEXT("/Game/Crossline/Art/Audio/SW_PlayerStep.SW_PlayerStep"));
    Step = Audio.Object;
}

void UCrosslineLandingComponent::BeginPlay()
{
    Super::BeginPlay();
    auto* Player = GetOwner<AShooterCharacter>();
    if (!Player) return;
    Player->MovementModeChangedDelegate.AddUniqueDynamic(this, &UCrosslineLandingComponent::MovementChanged);
    Player->LandedDelegate.AddUniqueDynamic(this, &UCrosslineLandingComponent::Touchdown);
}

void UCrosslineLandingComponent::MovementChanged(ACharacter* Character, EMovementMode Previous, uint8 PreviousCustom)
{
    const auto* Player = Cast<AShooterCharacter>(Character);
    AirStart = Player && Player->GetCharacterMovement()->IsFalling() && CanHearLanding(Player)
        ? GetWorld()->GetTimeSeconds() : -1.;
}

void UCrosslineLandingComponent::Touchdown(const FHitResult& Hit)
{
    const auto* Player = GetOwner<AShooterCharacter>();
    // ACharacter::Landed fires before CharacterMovement clears the pre-impact vertical velocity.
    const double Start = AirStart;
    AirStart = -1.;
    if (!Player || Start < 0. || !Hit.bBlockingHit) return;
    const float DownSpeed = float(-Player->GetCharacterMovement()->Velocity.Z);
    const double AirSeconds = GetWorld()->GetTimeSeconds() - Start;
    // Suppress stair edges, spawn settling, and contacts after leaving live play.
    if (!CanHearLanding(Player) || AirSeconds < .16 || DownSpeed < 150.f || !Step) return;
    if (LastSound.IsValid()) LastSound->Stop();
    const float Gain = FMath::GetMappedRangeValueClamped(FVector2f(150.f, 520.f), FVector2f(.26f, .68f), DownSpeed);
    LastSound = UGameplayStatics::SpawnSound2D(this, Step, Gain, .78f);
}

void UCrosslineLandingComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (auto* Player = GetOwner<AShooterCharacter>())
    {
        Player->MovementModeChangedDelegate.RemoveDynamic(this, &UCrosslineLandingComponent::MovementChanged);
        Player->LandedDelegate.RemoveDynamic(this, &UCrosslineLandingComponent::Touchdown);
    }
    if (LastSound.IsValid()) LastSound->Stop();
    Super::EndPlay(EndPlayReason);
}
