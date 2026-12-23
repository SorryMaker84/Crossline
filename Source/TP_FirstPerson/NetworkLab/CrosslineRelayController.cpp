#include "NetworkLab/CrosslineRelay.h"

#include "Engine/NetDriver.h"
#include "Engine/World.h"
#include "HAL/PlatformTime.h"
#include "InputCoreTypes.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace CrosslineRelay
{
    static const TCHAR* Verdict(ERelayDecision Result)
    {
        switch (Result)
        {
            case ERelayDecision::Accepted: return TEXT("accepted");
            case ERelayDecision::TooFar: return TEXT("outside");
            case ERelayDecision::Outdated: return TEXT("stale");
            case ERelayDecision::Busy: return TEXT("busy");
            default: return TEXT("inactive");
        }
    }
}

void ACrosslineRelayController::ServerReady_Implementation()
{
    auto* Member = GetPlayerState<ACrosslineRelayPlayer>();
    auto* Rules = GetWorld()->GetAuthGameMode<ACrosslineRelayMode>();
    if (!Member || !Rules || Member->bReady || !GetPawn()) return;
    Member->bReady = true;
    UE_LOG(LogTemp, Display, TEXT("RELAY_JOIN lane=%u"), Member->Lane);
    Rules->TryStart();
}

void ACrosslineRelayController::RequestGate(uint32 Revision)
{
    if (bPending || GetWorld()->GetTimeSeconds() - RequestAt < .3) return;
    bPending = true;
    PendingRevision = Revision;
    RequestAt = GetWorld()->GetTimeSeconds();
    UE_LOG(LogTemp, Display, TEXT("RELAY_PREDICT revision=%u"), Revision);
    // Optimistic highlight only. Do not mutate the replicated scoreboard here.
    RequestWallTime = FPlatformTime::Seconds();
    ServerClaim(Revision);
}

void ACrosslineRelayController::ServerClaim_Implementation(uint32 Revision)
{
    const double Now = GetWorld()->GetTimeSeconds();
    auto* Rules = GetWorld()->GetAuthGameMode<ACrosslineRelayMode>();
    ERelayDecision Result = ERelayDecision::Busy;
    if (Rules && Now - PreviousServerRequest >= .2)
    {
        PreviousServerRequest = Now;
        Result = Rules->Claim(*this, Revision);
    }
    const auto* Member = GetPlayerState<ACrosslineRelayPlayer>();
    UE_LOG(LogTemp, Display, TEXT("RELAY_JUDGE lane=%u revision=%u result=%s y=%.0f"),
        Member ? uint32(Member->Lane) : 0u, Revision, CrosslineRelay::Verdict(Result),
        GetPawn() ? GetPawn()->GetActorLocation().Y : 0.);
    ClientDecision(Revision, Result);
}

void ACrosslineRelayController::ClientDecision_Implementation(uint32 Revision, ERelayDecision Decision)
{
    if (!bPending || PendingRevision != Revision) return;
    bPending = false;
    LastDecision = Decision;
    DecisionAt = GetWorld()->GetTimeSeconds();
    // Incoming packets can run before the next world-time update. Measure RTT independently.
    TripMs = float((FPlatformTime::Seconds() - RequestWallTime) * 1000.);
    UE_LOG(LogTemp, Display, TEXT("RELAY_RECEIPT revision=%u result=%s rollback=%d ms=%.1f"),
        Revision, CrosslineRelay::Verdict(Decision), Decision != ERelayDecision::Accepted, TripMs);
}

void ACrosslineRelayController::PlayerTick(float DeltaSeconds)
{
    Super::PlayerTick(DeltaSeconds);
    auto* Runner = Cast<ACrosslineRelayRunner>(GetPawn());
    auto* Local = GetPlayerState<ACrosslineRelayPlayer>();
    auto* Match = GetWorld()->GetGameState<ACrosslineRelayState>();
    if (!IsLocalController() || !Runner || !Local || !Match || !Local->Lane ||
        Runner->GetPlayerState() != Local || Local->Reserve == CrosslineRelay::HiddenReserve) return;

    if (!bSentReady)
    {
        bSentReady = true;
        int32 Lag = -1;
#if DO_ENABLE_NET_TEST
        if (const UNetDriver* Driver = GetWorld()->GetNetDriver()) Lag = Driver->PacketSimulationSettings.PktLag;
#endif
        UE_LOG(LogTemp, Display, TEXT("RELAY_LOCAL lane=%u lag=%d role=%d"), Local->Lane, Lag, int32(Runner->GetLocalRole()));
        ServerReady();
    }
    auto* Move = CastChecked<UCrosslineRelayMovement>(Runner->GetCharacterMovement());
    Move->bSprintHeld = false;
    if (Match->Board.Phase != ERelayPhase::Racing) return;
    FVector Direction = FVector::ZeroVector;
    bool bSprint = false;
    if (FParse::Param(FCommandLine::Get(), TEXT("CrosslineRelayRival")))
    {
        // The optional pacer is a second, ordinary remote client. No server access.
        const FVector Gap = Match->Board.Gate() - Runner->GetActorLocation();
        if (Gap.SizeSquared2D() > FMath::Square(98.)) Direction = Gap.GetSafeNormal2D();
        else RequestGate(Match->Board.Revision);
    }
    else
    {
        Direction.X = int32(IsInputKeyDown(EKeys::W)) - int32(IsInputKeyDown(EKeys::S));
        Direction.Y = int32(IsInputKeyDown(EKeys::D)) - int32(IsInputKeyDown(EKeys::A));
        bSprint = IsInputKeyDown(EKeys::V) || IsInputKeyDown(EKeys::LeftShift);
        if (WasInputKeyJustPressed(EKeys::E)) RequestGate(Match->Board.Revision);
    }
    Move->bSprintHeld = bSprint;
    Runner->AddMovementInput(Direction.GetSafeNormal2D());
}
