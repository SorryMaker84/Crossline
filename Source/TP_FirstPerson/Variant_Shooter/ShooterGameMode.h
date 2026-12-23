// Adapted from Epic Games' First Person Arena Shooter GameMode.
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "CrosslineRound.h"
#include "ShooterGameMode.generated.h"

class FCrosslineCareer;
class UFont;
class UDataTable;
struct FCrosslineDefenderProfile;
class UShooterUI;
class AShooterNPC;
class ACrosslinePlantedDevice;
class AShooterCharacter;
class AShooterWeapon;
class SWidget;
enum class ECrossSiteReadout : unsigned char;

UCLASS(abstract)
class TP_FIRSTPERSON_API AShooterGameMode : public AGameModeBase
{
    GENERATED_BODY()
protected:
    UPROPERTY(EditAnywhere, Category="Shooter") TSubclassOf<UShooterUI> ShooterUIClass;
    UPROPERTY(EditDefaultsOnly, Category="Local Multiplayer", meta=(ClampMin=1, ClampMax=4))
    int32 NumberOfLocalPlayers=1;
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void Tick(float DeltaSeconds) override;
    virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;
public:
    AShooterGameMode();
    bool ShouldSpawnEnemyNPCs() const { return false; }
    bool CanFight() const { return Match().Phase==ECrossPhase::Live && !bPaused; }
    void Confirm();
    void HoldRecap();
    void OpenMenuLookSettings();
    bool IsSaffron() const;
    bool IsFrontEnd() const {return Match().Phase==ECrossPhase::Menu;}
    void SelectFormat(bool bShort);
    void RefreshCareer();
    void ChangeArena();
    const TCHAR* ArenaSiteName(int32 Site) const;
    bool IsPracticeDifficulty() const { return bPracticeDifficulty; }
    void SetPracticeDifficulty(bool bPractice);
    const FCrosslineDefenderProfile* GetSelectedDefenderProfile() const;
    void RequestMenuQuit();
    void ReportPlayerNoise(const FVector& At, float MaxDistance=2000.f);
    void RecordPlayerGunshot();
    void RecordIncoming(const AShooterCharacter* Target,float Amount,const AActor* Source);
    void RecordPlayerGunHit(float HealthLost, bool bEliminated);
    bool GetActiveTerminal(FVector& At) const;
    bool GetPracticeSite(int32 Site,FVector& Location,bool& bActive) const;
    bool CanSeeSiteFrom(int32 Site,const FVector& From,const AActor* Ignore) const;
    bool CanReachActiveTerminalFrom(const FVector& From,const AActor* Ignore) const;

    void Escape();
    void OpenAbandonConfirmation();
    void AdjustPausedLook(int32 Step);
    void ResetCrossLookFromUI();
    void RetryCrossLookFromUI();
    void ToggleDimFlash242();
    void ConfirmAbandonFromKey();
    bool IsBuyInputActive() const { return Match().Phase==ECrossPhase::Buy && !bPaused; }
    bool BlocksRepeatedConfirm() const { return !bPaused && (Match().Phase==ECrossPhase::Buy || Match().Phase==ECrossPhase::Match); }
    void BuyPistol();
    void BuyRifle();
    void BuyArmor();
    float DamageAfterPlayerArmor(const AShooterCharacter* Target, float Incoming);
    void SetScoreboardHeld(bool bHeld) { bCrossScoreboard = bHeld && CanFight(); }
    void SetObjectiveHeld(bool bHeld);
    bool IsPlantingObjective() const { return CanFight() && !Match().bTerminalActive && bNearObjective && bObjectiveHeld; }
private:
    FDelegateHandle ClockAppActivation216;
    bool bHandlingClockLoss216=false;
    void HandleClockAppActivation216(bool bActive);
    class ACrosslinePlayerState* LocalAccount() const;
    const FCrossMatch& Match() const;
    const FCrossWallet& Wallet() const;
    FCrossRound RoundSnapshot() const;
    bool CommitRound(const FCrossRound& Change);
    UPROPERTY(Transient) TObjectPtr<UDataTable> DefenderProfiles;
    bool bPracticeDifficulty=false;
    bool bQuickMatch=false;
    bool bArenaTravelPending=false;
    TSharedPtr<FCrosslineCareer> Career;
    int32 ShotsFired=0, ShotsHit=0, GunEliminations=0;
    float GunDamage=0.f;
    double HitMarkerUntil=-1.;
    double ShotPulseAt=-10., HitPulseAt=-10., DamagePulseAt=-10.;
    float LastHitAmount=0.f, LastDamageAmount=0.f;
    FVector LastDamageSource=FVector::ZeroVector;
    bool bDirectionalDamage=false;
    bool bEliminationMarker=false;
    TWeakObjectPtr<AShooterCharacter> HealthSeenPawn160;
    int32 HealthSeenRound160=INDEX_NONE, HealthSeen160=INDEX_NONE, HealthLoss160=0;
    float HealthSeenFraction270=0.f, HealthBeforeLoss270=0.f;
    double HealthLossUntil160=0.;
    // Slate widgets do not own the runtime font in the UObject GC graph.
    UPROPERTY(Transient) TObjectPtr<UFont> OverlayFont;
    TSharedPtr<SWidget> Overlay;
    TArray<TWeakObjectPtr<AShooterNPC>> Bots;
    bool bPaused=false, bObjectiveHeld=false, bNearObjective=false;
    TWeakObjectPtr<AActor> SiteMarkers[2];
    int32 ObjectiveBearing[2]={INDEX_NONE,INDEX_NONE};
    TWeakObjectPtr<AShooterNPC> DisarmingBot;
    int32 CurrentSite=INDEX_NONE;
    bool bConfirmAbandon=false;
    bool bPauseFromFocusLoss229=false; // Presentation only; never drives pause or resume.
    bool bMenuLookSettings=false;
    bool IsMenuLookSettingsOpen() const { return Match().Phase==ECrossPhase::Menu && bMenuLookSettings; }
    void CloseMenuLookSettings();
    bool bCrossScoreboard=false;
    float CrossSensitivity=1.f;
    bool bCrossLookDirty=false;
    bool bCrossLookSaveFailed=false;
    bool bDimFlash242=false, bDimFlashSaveFailed242=false;
    void SaveDimFlash242();
    FLinearColor GetCrossFlashTint242(float Alpha) const { return (bDimFlash242?FLinearColor(.075f,.08f,.085f):FLinearColor(.91f,.96f,1.f)).CopyWithNewOpacity(Alpha); }
    void LoadCrossLook();
    void PreviewCrossLook(float Value);
    void CommitCrossLook();
    bool HasSite(int32 Index) const;
    FVector PositionOfSite(int32 Index) const;
    void UpdateClosestSite();
    void UpdateObjectiveBearings();
    bool HasSiteLine(const AActor* Pawn) const;
    bool HasSiteLineFrom(const FVector& From,const AActor* Ignore) const;
    FText ObjectiveLabel() const;
    ECrossSiteReadout ObjectiveReadout() const;
    FText DetailLabel() const;
    FText PurchaseLabel() const;
    FText RoundStrip() const;
    float Held=0.f, DisarmHeld=0.f;
    double ObjectiveReleaseNoticeUntil=0.;
    int32 ObjectiveReleaseNoticeSite=INDEX_NONE;
    bool bTerminalWonEarly222=false;
    int32 LiveBots=0, InitialBots=0;
    FVector Objective=FVector::ZeroVector;
    TWeakObjectPtr<AActor> ObjectiveBeacon;
    TWeakObjectPtr<ACrosslinePlantedDevice> PlantedDevice;
    TWeakObjectPtr<AActor> SelectedStart;
    UPROPERTY() TSubclassOf<AShooterWeapon> PistolClass;
    UPROPERTY() TSubclassOf<AShooterWeapon> RifleClass;
    void BuildOverlay();
    void ApplyInput();
    void FreshRound();
    void BeginLive();
    void ClearBots();
    void BackToMenu();
    void RequestAbandon();
    void Finish(ECrossReason Why,bool bWonEarly=false);
    void UpdateBeacon(bool bVisible);
    FText PhaseLabel() const;
    FText Headline() const;
    double Now() const;
    AShooterCharacter* Player() const;
    bool bRecapHold=false;
};
