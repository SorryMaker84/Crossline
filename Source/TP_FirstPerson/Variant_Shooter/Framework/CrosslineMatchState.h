#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"
#include "CrosslineEconomy.h"
#include "CrosslineMatchState.generated.h"

class AShooterGameMode;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FCrosslineRoundUpdated);

// Transfer07 is standalone. Replication and prediction live in the separate network lab.
UCLASS()
class TP_FIRSTPERSON_API ACrosslineGameState : public AGameStateBase
{
    GENERATED_BODY()
public:
    const FCrossMatch& GetMatch() const { return PublicMatch; }

    UFUNCTION(BlueprintPure, Category="Crossline|Match") int32 GetRoundNumber() const { return PublicMatch.Round; }
    UFUNCTION(BlueprintPure, Category="Crossline|Match") int32 GetRoundsWon() const { return PublicMatch.Wins; }
    UFUNCTION(BlueprintPure, Category="Crossline|Match") int32 GetRoundsLost() const { return PublicMatch.Losses; }
    UFUNCTION(BlueprintPure, Category="Crossline|Match") float GetSecondsLeft() const;

    // Listeners always see both the public score and the updated personal balance.
    UPROPERTY(BlueprintAssignable, Category="Crossline|Match")
    FCrosslineRoundUpdated OnRoundUpdated;
private:
    friend class AShooterGameMode;
    FCrossMatch PublicMatch;
};

UCLASS()
class TP_FIRSTPERSON_API ACrosslinePlayerState : public APlayerState
{
    GENERATED_BODY()
public:
    const FCrossWallet& GetWallet() const { return Account; }

    UFUNCTION(BlueprintPure, Category="Crossline|Economy") int32 GetCredits() const { return Account.Credits; }
    UFUNCTION(BlueprintPure, Category="Crossline|Economy") int32 GetLastAward() const { return Account.LastAward; }
    UFUNCTION(BlueprintPure, Category="Crossline|Economy") int32 GetNextLossAward() const { return Account.NextLossAward(); }
    UFUNCTION(BlueprintPure, Category="Crossline|Economy") float GetArmorLeft() const { return Account.ArmorLeft; }
private:
    friend class AShooterGameMode;
    FCrossWallet Account;
};
