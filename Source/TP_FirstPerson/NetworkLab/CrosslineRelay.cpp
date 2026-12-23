#include "NetworkLab/CrosslineRelay.h"

#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/NetDriver.h"
#include "Engine/World.h"
#include "GameFramework/PlayerStart.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "Misc/Paths.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

namespace CrosslineRelay
{
    static FVector Start(uint8 Lane) { return FVector(Lane == 1 ? 95. : -95., 0., 100.); }
}

ACrosslineRelayState::ACrosslineRelayState()
{
    SetNetUpdateFrequency(10.f);
    ServerWorldTimeSecondsUpdateFrequency = 1.f;
    // Fixed geometry is built locally on all three machines. Do not replicate scenery.
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Origin"));
    auto Border = [this](const TCHAR* Name, const FVector& Center, const FVector& Extent)
    {
        UBoxComponent* Box = CreateDefaultSubobject<UBoxComponent>(Name);
        Box->SetupAttachment(RootComponent);
        Box->InitBoxExtent(Extent);
        Box->SetRelativeLocation(Center);
        Box->SetCollisionProfileName(TEXT("BlockAll"));
    };
    constexpr float X = CrosslineRelay::HalfWidth;
    constexpr float Y = CrosslineRelay::HalfLength;
    Border(TEXT("North"), FVector(X + 30., 0., 100.), FVector(30., Y, 300.));
    Border(TEXT("South"), FVector(-X - 30., 0., 100.), FVector(30., Y, 300.));
    Border(TEXT("East"), FVector(0., Y + 30., 100.), FVector(X, 30., 300.));
    Border(TEXT("West"), FVector(0., -Y - 30., 100.), FVector(X, 30., 300.));
}

void ACrosslineRelayState::BeginPlay()
{
    Super::BeginPlay();
}

void ACrosslineRelayState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ACrosslineRelayState, Board);
}

void ACrosslineRelayState::OnRep_Board()
{
    UE_LOG(LogTemp, Display, TEXT("RELAY_BOARD phase=%d revision=%u score=%d-%d left=%.2f"),
        int32(Board.Phase), Board.Revision, Board.Mint, Board.Amber, Board.Deadline - GetServerWorldTimeSeconds());
}

ACrosslineRelayPlayer::ACrosslineRelayPlayer()
{
    SetNetUpdateFrequency(15.f);
}

void ACrosslineRelayPlayer::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ACrosslineRelayPlayer, Lane);
    DOREPLIFETIME(ACrosslineRelayPlayer, bSprinting);
    DOREPLIFETIME_CONDITION(ACrosslineRelayPlayer, Reserve, COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(ACrosslineRelayPlayer, bExhausted, COND_OwnerOnly);
}

void ACrosslineRelayPlayer::OnRep_Reserve()
{
    if (!bReceivedReserve)
        UE_LOG(LogTemp, Display, TEXT("RELAY_RESERVE first=%u"), Reserve);
    bReceivedReserve = true;
}

ACrosslineRelayMode::ACrosslineRelayMode()
{
    GameStateClass = ACrosslineRelayState::StaticClass();
    PlayerStateClass = ACrosslineRelayPlayer::StaticClass();
    PlayerControllerClass = ACrosslineRelayController::StaticClass();
    DefaultPawnClass = ACrosslineRelayRunner::StaticClass();
    HUDClass = ACrosslineRelayHUD::StaticClass();
}

void ACrosslineRelayMode::BeginPlay()
{
    Super::BeginPlay();
    MintStart = GetWorld()->SpawnActor<APlayerStart>(CrosslineRelay::Start(1), FRotator::ZeroRotator);
    AmberStart = GetWorld()->SpawnActor<APlayerStart>(CrosslineRelay::Start(2), FRotator::ZeroRotator);
    if (GetNetMode() == NM_DedicatedServer && MintStart && AmberStart)
        UE_LOG(LogTemp, Display, TEXT("RELAY_SERVER_READY"));
}

FString ACrosslineRelayMode::InitNewPlayer(APlayerController* PC, const FUniqueNetIdRepl& Id,
    const FString& Options, const FString& Portal)
{
    bool Used[3]{};
    for (APlayerState* Item : GameState->PlayerArray)
    {
        if (auto* Other = Cast<ACrosslineRelayPlayer>(Item); Other && Other->Lane <= 2)
            Used[Other->Lane] = true;
    }
    if (Used[1] && Used[2]) return TEXT("Relay is full");
    ACrosslineRelayPlayer* Member = PC->GetPlayerState<ACrosslineRelayPlayer>();
    if (!Member) return TEXT("Missing relay player");
    Member->Lane = Used[1] ? 2 : 1;
    Member->Reserve = 100;
    return Super::InitNewPlayer(PC, Id, Options, Portal);
}

AActor* ACrosslineRelayMode::ChoosePlayerStart_Implementation(AController* Player)
{
    const auto* Member = Player ? Player->GetPlayerState<ACrosslineRelayPlayer>() : nullptr;
    return Member && Member->Lane == 2 ? AmberStart.Get() : MintStart.Get();
}

void ACrosslineRelayMode::Logout(AController* Exiting)
{
    if (const auto* Member = Exiting->GetPlayerState<ACrosslineRelayPlayer>(); Member && Member->Lane)
    {
        GetWorldTimerManager().ClearTimer(PhaseTimer);
        auto* Match = GetGameState<ACrosslineRelayState>();
        const uint32 Next = Match->Board.Revision + 1;
        Match->Board = FRelayBoard{};
        Match->Board.Revision = Next;
        Match->ForceNetUpdate();
    }
    Super::Logout(Exiting);
}

void ACrosslineRelayMode::TryStart()
{
    auto* Match = GetGameState<ACrosslineRelayState>();
    if (Match->Board.Phase == ERelayPhase::Racing || Match->PlayerArray.Num() != 2) return;
    for (APlayerState* Item : Match->PlayerArray)
    {
        auto* Member = Cast<ACrosslineRelayPlayer>(Item);
        if (!Member || !Member->bReady || !Cast<ACrosslineRelayRunner>(Member->GetPawn())) return;
    }
    for (APlayerState* Item : Match->PlayerArray)
    {
        auto* Member = CastChecked<ACrosslineRelayPlayer>(Item);
        CastChecked<ACrosslineRelayRunner>(Member->GetPawn())->ResetRunner(CrosslineRelay::Start(Member->Lane));
    }
    FRelayBoard& Board = Match->Board;
    Board.Mint = Board.Amber = 0;
    Board.Phase = ERelayPhase::Racing;
    Board.Deadline = Match->GetServerWorldTimeSeconds() + 60.;
    ++Board.Revision;
    Match->ForceNetUpdate();
    GetWorldTimerManager().SetTimer(PhaseTimer, this, &ACrosslineRelayMode::Finish, 60.f);
    UE_LOG(LogTemp, Display, TEXT("RELAY_START revision=%u"), Board.Revision);
}

void ACrosslineRelayMode::Finish()
{
    auto* Match = GetGameState<ACrosslineRelayState>();
    Match->Board.Phase = ERelayPhase::Results;
    Match->Board.Deadline = Match->GetServerWorldTimeSeconds() + 6.;
    ++Match->Board.Revision;
    Match->ForceNetUpdate();
    GetWorldTimerManager().SetTimer(PhaseTimer, this, &ACrosslineRelayMode::TryStart, 6.f);
}

ERelayDecision ACrosslineRelayMode::Claim(APlayerController& Requester, uint32 Revision)
{
    auto* Member = Requester.GetPlayerState<ACrosslineRelayPlayer>();
    const auto* Runner = Cast<ACrosslineRelayRunner>(Requester.GetPawn());
    auto* Match = GetGameState<ACrosslineRelayState>();
    FRelayBoard& Board = Match->Board;
    if (!Member || !Runner || Member->GetPawn() != Runner || !Member->bReady ||
        Board.Phase != ERelayPhase::Racing || Match->GetServerWorldTimeSeconds() >= Board.Deadline)
        return ERelayDecision::Inactive;
    // Two requests for the same gate cannot both score, even in the same frame.
    if (Revision != Board.Revision) return ERelayDecision::Outdated;
    if (!Board.InRange(Runner->GetActorLocation())) return ERelayDecision::TooFar;
    if (Member->Lane == 1) ++Board.Mint;
    else ++Board.Amber;
    ++Board.Revision;
    Match->ForceNetUpdate();
    return ERelayDecision::Accepted;
}
