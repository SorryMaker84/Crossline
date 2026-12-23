#include "Framework/CrosslineMatchState.h"
#include "ShooterGameMode.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

float ACrosslineGameState::GetSecondsLeft() const
{
    const UWorld* World = GetWorld();
    return World ? static_cast<float>(PublicMatch.Left(World->GetTimeSeconds())) : 0.f;
}

ACrosslinePlayerState* AShooterGameMode::LocalAccount() const
{
    const UWorld* World = GetWorld();
    const APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
    return PC ? PC->GetPlayerState<ACrosslinePlayerState>() : nullptr;
}

// Input and Slate can query before login and during teardown. Return immutable menu defaults.
const FCrossMatch& AShooterGameMode::Match() const
{
    const auto* GS = GetGameState<ACrosslineGameState>();
    static const FCrossMatch Menu;
    return IsValid(GS) ? GS->GetMatch() : Menu;
}

const FCrossWallet& AShooterGameMode::Wallet() const
{
    const auto* PS = LocalAccount();
    static const FCrossWallet Empty;
    return IsValid(PS) ? PS->GetWallet() : Empty;
}

FCrossRound AShooterGameMode::RoundSnapshot() const
{
    return FCrossRound(Match(), Wallet());
}

bool AShooterGameMode::CommitRound(const FCrossRound& Change)
{
    check(IsInGameThread());
    auto* GS = GetGameState<ACrosslineGameState>();
    auto* PS = LocalAccount();
    if (!ensureMsgf(IsValid(GS) && IsValid(PS), TEXT("Crossline requires both state actors before changing the round")))
        return false;

    GS->PublicMatch = Change;
    PS->Account = Change;
    GS->OnRoundUpdated.Broadcast();
    return true;
}
