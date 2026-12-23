#pragma once
#include "AIController.h"
#include "CrosslineBotController.Policy.inl"
#include "CrosslineBotController.generated.h"
UCLASS()
class ACrosslineBotController : public AAIController
{
    GENERATED_BODY()
public:
    ACrosslineBotController();
    virtual void OnPossess(APawn* InPawn) override;
    virtual void OnUnPossess() override;
    virtual void OnMoveCompleted(FAIRequestID RequestID,const FPathFollowingResult& Result) override;
    void Hear(const FVector& At);
    void SetRoundVariation(uint32 InRound) { RoundVariation=InRound; }
    uint8 CrossObservedState() const { return Behavior; }
    bool CrossHasSight() const { return bSawBefore; }
    double CrossFirstSightDelay() const { return Profile.Reaction+.016*Phase; }
    double CrossBurstRest() const { return Profile.Rest; }
    FVector CrossLastStimulus() const { return Memory; }
    bool CrossIsScanning() const { return Behavior==1 && SearchSince>=0.; }
    bool CrossStimulusWasSight() const { return bFromSight; }
    uint8 CrossMoveStatus() const { return uint8(Route); }
    int32 CrossRouteAttempts() const { return Attempts; }
    bool CrossHoldingTerminal() const { return Behavior==CrosslineBotPolicy::Terminal && bTerminalHeld; }
private:
    enum class ERoute : uint8 { Unset, Waiting, Moving, Arrived, Exhausted };
    FTimerHandle Pulse;
    TArray<FVector> AuthoredPatrol;
    CrosslineBotPolicy::Deck PatrolDeck;
    CrosslineBotPolicy::Profile Profile=CrosslineBotPolicy::Settings(CrosslineBotPolicy::Difficulty::Regular);
    uint32 RoundVariation=0;
    FVector Home=FVector::ZeroVector, Memory=FVector::ZeroVector, PatrolGoal=FVector::ZeroVector;
    FVector RequestedGoal=FVector::ZeroVector, ProgressAt=FVector::ZeroVector;
    FAIRequestID ActiveMove=FAIRequestID::InvalidRequest;
    ERoute Route=ERoute::Unset;
    double KnownUntil=0., NextPatrol=0., SeenSince=0., BurstUntil=0., NextBurst=0.;
    double RetryAfter=0., LastProgress=0., SearchSince=-1., DetourUntil=0.;
    float SearchHeading=0.f;
    uint32 Phase=0, Attempts=0;
    uint8 Behavior=255;
    bool bSawBefore=false, bPatrolGoal=false, bFromSight=false, bDetour=false, bTryDetour=false;
    bool bTerminalHeld=false;
    UPROPERTY(Transient)
    TObjectPtr<class UTextRenderComponent> Cue;
    void Think();
    ERoute NavigateTo(const FVector& At,float Radius,double Now);
    void UpdateTerminal(class AShooterNPC& Bot, const class AShooterGameMode& Mode, const FVector& At, double Now);
    void StopOwnedMove();
    void CompleteLeg(bool bSuccess,double Now);
    void CancelRoute();
    void Change(uint8 Next);
    void Scan(class AShooterNPC* Bot,double Now);
    void SetCue(const TCHAR* Glyph, FColor Color);
};
