// Crossline Relay. Only the explicit Entry?game=... URL selects this game mode.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "CrosslineRelay.generated.h"

namespace CrosslineRelay
{
    constexpr float HalfLength = 1200.f;
    constexpr float HalfWidth = 520.f;
    constexpr float Radius = 185.f;
    constexpr uint8 HiddenReserve = 255;
}

UENUM()
enum class ERelayPhase : uint8 { Waiting, Racing, Results };

UENUM()
enum class ERelayDecision : uint8 { Accepted, Inactive, TooFar, Outdated, Busy };

USTRUCT()
struct FRelayBoard
{
    GENERATED_BODY()

    UPROPERTY() ERelayPhase Phase = ERelayPhase::Waiting;
    UPROPERTY() double Deadline = 0.0;
    UPROPERTY() int32 Mint = 0;
    UPROPERTY() int32 Amber = 0;
    UPROPERTY() uint32 Revision = 0;

    FVector Gate() const { return FVector(0., ((Mint + Amber) % 2) ? -860. : 860., 0.); }
    bool InRange(const FVector& Position) const
    {
        return FVector::DistSquared2D(Position, Gate()) <= FMath::Square(CrosslineRelay::Radius);
    }
};

UCLASS()
class ACrosslineRelayState : public AGameStateBase
{
    GENERATED_BODY()
public:
    ACrosslineRelayState();
    virtual void BeginPlay() override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    UPROPERTY(ReplicatedUsing=OnRep_Board) FRelayBoard Board;
    UFUNCTION() void OnRep_Board();
};

UCLASS()
class ACrosslineRelayPlayer : public APlayerState
{
    GENERATED_BODY()
public:
    ACrosslineRelayPlayer();
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    UPROPERTY(Replicated) uint8 Lane = 0;
    UPROPERTY(Replicated) bool bSprinting = false;
    UPROPERTY(Replicated) bool bExhausted = false;
    UPROPERTY(ReplicatedUsing=OnRep_Reserve) uint8 Reserve = CrosslineRelay::HiddenReserve;
    UFUNCTION() void OnRep_Reserve();
    bool bReceivedReserve = false;
    bool bReady = false; // Authority only.
};

UCLASS()
class UCrosslineRelayMovement : public UCharacterMovementComponent
{
    GENERATED_BODY()
public:
    virtual float GetMaxSpeed() const override;
    virtual void UpdateFromCompressedFlags(uint8 Flags) override;
    virtual FNetworkPredictionData_Client* GetPredictionData_Client() const override;
    bool CanSprint() const;
    bool bSprintHeld = false;
};

UCLASS()
class ACrosslineRelayRunner : public ACharacter
{
    GENERATED_BODY()
public:
    ACrosslineRelayRunner(const FObjectInitializer& Initializer);
    virtual void Tick(float DeltaSeconds) override;
    void ResetRunner(const FVector& Position);
private:
    float ReserveExact = 100.f;
};

UCLASS()
class ACrosslineRelayMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    ACrosslineRelayMode();
    virtual void BeginPlay() override;
    virtual FString InitNewPlayer(APlayerController* PC, const FUniqueNetIdRepl& Id, const FString& Options, const FString& Portal) override;
    virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;
    virtual void Logout(AController* Exiting) override;
    void TryStart();
    ERelayDecision Claim(APlayerController& Requester, uint32 Revision);
private:
    void Finish();
    FTimerHandle PhaseTimer;
    UPROPERTY() TObjectPtr<AActor> MintStart;
    UPROPERTY() TObjectPtr<AActor> AmberStart;
};

UCLASS()
class ACrosslineRelayController : public APlayerController
{
    GENERATED_BODY()
public:
    virtual void PlayerTick(float DeltaSeconds) override;
    UFUNCTION(Server, Reliable) void ServerReady();
    UFUNCTION(Server, Reliable) void ServerClaim(uint32 Revision);
    UFUNCTION(Client, Reliable) void ClientDecision(uint32 Revision, ERelayDecision Decision);

    bool bPending = false;
    ERelayDecision LastDecision = ERelayDecision::Inactive;
    double DecisionAt = -10.;
    float TripMs = 0.f;
private:
    void RequestGate(uint32 Revision);
    bool bSentReady = false;
    uint32 PendingRevision = 0;
    double RequestAt = -10.;
    double RequestWallTime = 0.;
    double PreviousServerRequest = -10.;

};

UCLASS()
class ACrosslineRelayHUD : public AHUD
{
    GENERATED_BODY()
public:
    virtual void DrawHUD() override;
private:
    UPROPERTY() TObjectPtr<class UFont> LabelFont;
};
