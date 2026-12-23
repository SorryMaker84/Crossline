// Adapted from Epic Games' First Person Arena Shooter.
#include "ShooterGameMode.h"
#include "UI/CrosslineQuality.h"
#include "UI/CrosslineSoundOutput.h"
#include "CrosslineCareer.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "Framework/CrosslineMatchState.h"
#include "AI/CrosslineDefenderProfile.h"
#include "Objectives/CrosslinePlantedDevice.h"
#include "Framework/Application/SlateApplication.h"
#include "CrosslineRoundPresentation.h"
#include "CrosslineRoundAudio.h"
#include "CrosslineRecapPolicy.h"
#include "CrosslineSupplySettings.h"
#include "Misc/ConfigCacheIni.h"
#include "ShooterCharacter.h"
#include "ShooterPlayerController.h"
#include "ShooterNPC.h"
#include "CrosslineBotController.h"
#include "ShooterNPCSpawner.h"
#include "ShooterWeapon.h"
#include "ShooterPickup.h"
#include "ShooterProjectile.h"
#include "CrosslineGadget.h"
#include "AIController.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/Font.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "NavigationSystem.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SBoxPanel.h"
#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateNoResource.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SViewport.h"
#include "CrosslinePanelArt.h"
#include "CrosslineTransferSkyline.inl"
#include "CrosslineTerminalArt.inl"

namespace
{
    const FLinearColor SlateInk(.014f,.025f,.042f,.98f), Accent(.16f,.91f,.86f), Muted(.58f,.68f,.77f);
    FString ArmorReceipt(const FCrossEconomyReceipt& E)
    {
        return FString::Printf(TEXT("开局 %d  −  步枪 %d  −  护甲 %d  +  收入 %d  =  %d\n护甲抵挡 %s 点伤害，本回合结束清零"),
            E.Opening,E.Spent-E.ArmorSpent,E.ArmorSpent,E.Award,E.Closing,*FText::AsNumber(E.ArmorAbsorbed).ToString());
    }
    int32 BearingSector(double Yaw,int32 Prior=INDEX_NONE)
    {
        constexpr double Width=45., Half=Width*.5, Margin=3.;
        Yaw=FRotator::NormalizeAxis(Yaw);
        if(Prior>=0 && Prior<8 && FMath::Abs(FMath::FindDeltaAngleDegrees(Prior*Width,Yaw))<=Half+Margin)
            return Prior;
        return (FMath::FloorToInt((Yaw+Half)/Width)+8)%8;
    }
    const FSlateBrush* White() { return FCoreStyle::Get().GetBrush("WhiteBrush"); }
    FSlateFontInfo Font(int32 Size, bool Bold=false)
    {
        if (const auto* Chinese=FindObject<UFont>(nullptr,TEXT("/Game/UI/Fonts/F_RaidChinese.F_RaidChinese")))
            if (Chinese->FontCacheType==EFontCacheType::Runtime) return FSlateFontInfo(Chinese,Size);
        return FCoreStyle::GetDefaultFontStyle(Bold ? "Bold" : "Regular",Size);
    }
    TSharedRef<STextBlock> Line(const FString& Label,int32 Size,FLinearColor Color=FLinearColor::White,bool Bold=false)
    {
        return SNew(STextBlock).Text(FText::FromString(Label)).Font(Font(Size,Bold)).ColorAndOpacity(Color);
    }
}

AShooterGameMode::AShooterGameMode()
{
    GameStateClass=ACrosslineGameState::StaticClass();
    PlayerStateClass=ACrosslinePlayerState::StaticClass();
    PrimaryActorTick.bCanEverTick=true;
}

const FCrosslineDefenderProfile* AShooterGameMode::GetSelectedDefenderProfile() const
{
    if(!DefenderProfiles) return nullptr;
    return DefenderProfiles->FindRow<FCrosslineDefenderProfile>(
        bPracticeDifficulty ? TEXT("Practice") : TEXT("Standard"), TEXT("Defender difficulty"));
}

void AShooterGameMode::SetPracticeDifficulty(bool bPractice)
{
    if(Match().Phase!=ECrossPhase::Menu || bPaused || bArenaTravelPending) return;
    bPracticeDifficulty=bPractice && DefenderProfiles &&
        DefenderProfiles->FindRow<FCrosslineDefenderProfile>(TEXT("Practice"), TEXT("Select defender difficulty"));
    RefreshCareer();
}

double AShooterGameMode::Now() const { return GetWorld()->GetTimeSeconds(); }
void AShooterGameMode::ReportPlayerNoise(const FVector& At, float MaxDistance)
{
    if (!CanFight()) return;
    const float RadiusSquared=FMath::Square(MaxDistance);
    for (const auto& Bot:Bots)
    {
        if (!Bot.IsValid() || FVector::DistSquared(Bot->GetActorLocation(),At)>RadiusSquared) continue;
        if (auto* Brain=Cast<ACrosslineBotController>(Bot->GetController())) Brain->Hear(At);
    }
}
void AShooterGameMode::RecordPlayerGunshot()
{
    ++ShotsFired;
    ShotPulseAt=Now();
}
void AShooterGameMode::RecordPlayerGunHit(float HealthLost, bool bEliminated)
{
    if (HealthLost<=0.f) return;
    ++ShotsHit;
    GunDamage+=HealthLost;
    if (bEliminated) ++GunEliminations;
    bEliminationMarker=bEliminated;
    HitPulseAt=Now();
    LastHitAmount=HealthLost;
    HitMarkerUntil=HitPulseAt+(bEliminated?.56:.31);
    CrosslineRoundAudio::PlayContact(this,bEliminated?CrosslineRoundAudio::EContact::Elimination:CrosslineRoundAudio::EContact::Hit);
}
void AShooterGameMode::RecordIncoming(const AShooterCharacter* Target,float Amount,const AActor* Source)
{
    if(!(Amount>0.f) || Target!=Player() || !CanFight())return;
    const double T=Now();
    if(T-DamagePulseAt>.075)CrosslineRoundAudio::PlayContact(this,CrosslineRoundAudio::EContact::Injury);
    DamagePulseAt=T;
    LastDamageAmount=Amount;
    bDirectionalDamage=IsValid(Source) && Source!=Target;
    if(bDirectionalDamage)LastDamageSource=Source->GetActorLocation();
}
AShooterCharacter* AShooterGameMode::Player() const { return Cast<AShooterCharacter>(UGameplayStatics::GetPlayerPawn(this,0)); }

bool AShooterGameMode::IsSaffron() const
{
    return GetWorld()->GetMapName().EndsWith(TEXT("SaffronSquare"));
}

void AShooterGameMode::RefreshCareer()
{
    if(Career)Career->Select(IsSaffron(),IsPracticeDifficulty(),bQuickMatch);
}

void AShooterGameMode::SelectFormat(bool bShort)
{
    if(!IsFrontEnd() || bPaused || bArenaTravelPending)return;
    bQuickMatch=bShort;
    RefreshCareer();
}

void AShooterGameMode::ChangeArena()
{
    if (Match().Phase!=ECrossPhase::Menu || bPaused || IsMenuLookSettingsOpen() || GetNetMode()!=NM_Standalone) return;
    if(bArenaTravelPending)return;
    bArenaTravelPending=true;
    const FName Target(IsSaffron()?TEXT("/Game/Crossline/Maps/Transfer07"):TEXT("/Game/Crossline/Maps/SaffronSquare"));
    UE_LOG(LogTemp,Display,TEXT("CROSSLINE_ARENA destination=%s practice=%d"),*Target.ToString(),IsPracticeDifficulty());
    const FString Options=FString::Printf(TEXT("CLPractice=%d?CLShort=%d"),int(IsPracticeDifficulty()),int(bQuickMatch));
    UGameplayStatics::OpenLevel(this,Target,true,Options);
}

const TCHAR* AShooterGameMode::ArenaSiteName(int32 Site) const
{
    if (IsSaffron()) return Site==1?TEXT("B 水庭"):TEXT("A 香料街");
    return Site==1?TEXT("B 泵站"):SiteMarkers[0].IsValid()?TEXT("A 集装箱区"):TEXT("A 爆破点");
}

void AShooterGameMode::BeginPlay()
{
    Super::BeginPlay();
    DefenderProfiles=LoadObject<UDataTable>(nullptr, TEXT("/Game/Crossline/Data/DT_DefenderProfiles.DT_DefenderProfiles"));
    if (UGameplayStatics::ParseOption(OptionsString,TEXT("CLPractice"))==TEXT("1")) SetPracticeDifficulty(true);
    bQuickMatch=UGameplayStatics::ParseOption(OptionsString,TEXT("CLShort"))==TEXT("1");
    Career=MakeShared<FCrosslineCareer>();
    RefreshCareer();
    LoadCrossLook();
    if(auto* P=Player()) P->SetCrossLookSensitivity(CrossSensitivity);
    OverlayFont=LoadObject<UFont>(nullptr,TEXT("/Game/UI/Fonts/F_RaidChinese.F_RaidChinese"));
    PistolClass=LoadClass<AShooterWeapon>(nullptr,TEXT("/Game/Variant_Shooter/Blueprints/Pickups/Weapons/BP_ShooterWeapon_Pistol.BP_ShooterWeapon_Pistol_C"));
    RifleClass=LoadClass<AShooterWeapon>(nullptr,TEXT("/Game/Variant_Shooter/Blueprints/Pickups/Weapons/BP_ShooterWeapon_Rifle.BP_ShooterWeapon_Rifle_C"));
    for(TActorIterator<AShooterNPC> It(GetWorld());It;++It)
    {
        AController* Controller=It->GetController();
        It->Destroy(); if(IsValid(Controller)) Controller->Destroy();
    }
    for(TActorIterator<AShooterPickup> It(GetWorld());It;++It) It->Destroy();
    if (GEngine && GEngine->GameViewport) { BuildOverlay(); ApplyInput(); }
    UE_LOG(LogTemp,Display,TEXT("CROSSLINE_MENU pistol=%d rifle=%d"),PistolClass!=nullptr,RifleClass!=nullptr);
    CrosslineTransferSkyline::Install(GetWorld());
    // Observe transitions only; a background launch must not imply a focus loss.
    if(GetWorld() && GetWorld()->WorldType==EWorldType::Game && GetNetMode()==NM_Standalone
        && GEngine && GEngine->GameViewport && FSlateApplication::IsInitialized())
        ClockAppActivation216=FSlateApplication::Get().OnApplicationActivationStateChanged().AddUObject(this,&AShooterGameMode::HandleClockAppActivation216);

}
void AShooterGameMode::EndPlay(const EEndPlayReason::Type Reason)
{
    if(ClockAppActivation216.IsValid() && FSlateApplication::IsInitialized())
        FSlateApplication::Get().OnApplicationActivationStateChanged().Remove(ClockAppActivation216);
    ClockAppActivation216.Reset();
    if(Career)Career->RetryPendingSave();
    CommitCrossLook();
    if(Overlay && GEngine && GEngine->GameViewport) GEngine->GameViewport->RemoveViewportWidgetContent(Overlay.ToSharedRef());
    Overlay.Reset(); Super::EndPlay(Reason);
}
AActor* AShooterGameMode::ChoosePlayerStart_Implementation(AController* Controller)
{
    if (SelectedStart.IsValid()) return SelectedStart.Get();
    for (TActorIterator<APlayerStart> It(GetWorld());It;++It)
        if(It->ActorHasTag(TEXT("Player0")) || It->PlayerStartTag==TEXT("Player0")) {SelectedStart=*It; return *It;}
    AActor* Start=Super::ChoosePlayerStart_Implementation(Controller); SelectedStart=Start; return Start;
}
void AShooterGameMode::ClearBots()
{
    if (PlantedDevice.IsValid()) PlantedDevice->Destroy();
    PlantedDevice.Reset();
    for (auto& Bot:Bots) if(Bot.IsValid())
    {
        AController* Controller=Bot->GetController();
        Bot->Destroy();
        if(IsValid(Controller)) Controller->Destroy();
    }
    Bots.Reset(); LiveBots=InitialBots=0;
    for(TActorIterator<ACrosslineGadget> It(GetWorld());It;++It) It->Destroy();
    for(TActorIterator<AShooterProjectile> It(GetWorld());It;++It) It->Destroy();
}
void AShooterGameMode::FreshRound()
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Crossline_FreshRound);
    ShotsFired=ShotsHit=GunEliminations=0;
    GunDamage=0.f;
    HitMarkerUntil=-1.;
    ShotPulseAt=HitPulseAt=DamagePulseAt=-10.;
    LastHitAmount=LastDamageAmount=0.f;
    bDirectionalDamage=false;
    bEliminationMarker=false;
    bRecapHold=false;
    bTerminalWonEarly222=false;
    ObjectiveBearing[0]=ObjectiveBearing[1]=INDEX_NONE;
    ObjectiveReleaseNoticeUntil=0.; ObjectiveReleaseNoticeSite=INDEX_NONE;
    ClearBots(); UpdateBeacon(false); SiteMarkers[0].Reset(); SiteMarkers[1].Reset(); CurrentSite=INDEX_NONE; DisarmingBot.Reset(); Held=0; DisarmHeld=0.f; bObjectiveHeld=false; bNearObjective=false;
    if(auto* PC=UGameplayStatics::GetPlayerController(this,0))
    {
        if(APawn* P=PC->GetPawn()) { PC->UnPossess(); P->Destroy(); }
        RestartPlayer(PC);
        if(auto* P=Cast<AShooterCharacter>(PC->GetPawn())) P->SetCrossLookSensitivity(CrossSensitivity);
    }
    ApplyInput();
    if(Match().Phase==ECrossPhase::Buy) UE_LOG(LogTemp,Display,TEXT("CROSSLINE_BUY round=%d credits=%d pawn=%d"),Match().Round,Wallet().Credits,Player()!=nullptr);
}
void AShooterGameMode::BeginLive()
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Crossline_BeginLive);
    FCrossRound Change=RoundSnapshot();
    if (!Player() || !PistolClass || !RifleClass || !Change.Engage(Now()) || !CommitRound(Change)) return;
    Player()->CrossEquip(PistolClass,Wallet().bOwnsRifle ? RifleClass.Get() : nullptr);
    if(Wallet().bOwnsRifle && !Wallet().bRifle) Player()->CrossSelect(2);
    // Stable authored spawn ordering with a rotating subset for each round.
    TArray<AShooterNPCSpawner*> Starts;
    for(TActorIterator<AShooterNPCSpawner> It(GetWorld());It;++It) Starts.Add(*It);
    Starts.Sort([](const AShooterNPCSpawner& A,const AShooterNPCSpawner& B){return A.GetFName().LexicalLess(B.GetFName());});
    // Actor tags (not editor-only labels) survive cooking. A/B are independent choices until activation.
    for (TActorIterator<AActor> It(GetWorld());It;++It)
    {
        for(int32 I=0;I<2;++I)
            if(It->ActorHasTag(I==0?TEXT("CrosslineSiteA"):TEXT("CrosslineSiteB")) &&
               (!SiteMarkers[I].IsValid() || It->GetFName().LexicalLess(SiteMarkers[I]->GetFName()))) SiteMarkers[I]=*It;
    }
    CrosslineTerminalArt::Install(GetWorld(),SiteMarkers[0].Get(),SiteMarkers[1].Get());
    if (!Starts.IsEmpty())
    {
        const FVector PlayerAt=Player()->GetActorLocation();
        Starts.StableSort([&](const AShooterNPCSpawner& A,const AShooterNPCSpawner& B){return FVector::DistSquared(A.GetActorLocation(),PlayerAt)>FVector::DistSquared(B.GetActorLocation(),PlayerAt);});
        for (int32 I=0;I<FMath::Min(Starts.Num(),3);++I)
            if(auto* Bot=Starts[(I+(Match().Round-1)%FMath::Min(Starts.Num(),2))%Starts.Num()]->CrossSpawnRoundBot(uint32(Match().Round))) Bots.Add(Bot);
        if (!SiteMarkers[0].IsValid() && !SiteMarkers[1].IsValid())
        {
            Objective=Starts[0]->GetActorLocation(); FNavLocation Projected;
            if(const auto* Nav=UNavigationSystemV1::GetCurrent(GetWorld()))
                if(Nav->ProjectPointToNavigation(Objective,Projected,FVector(250,250,450)))Objective=Projected.Location;
            Objective.Z+=65; UpdateBeacon(true);
        }
    }
    UpdateClosestSite();
    UpdateObjectiveBearings();
    for(const auto& Bot:Bots) if(Bot.IsValid()) ++InitialBots;
    LiveBots=InitialBots;
    ApplyInput();
    UE_LOG(LogTemp,Display,TEXT("CROSSLINE_LIVE round=%d bots=%d rifle=%d objective=%s"), Match().Round,InitialBots,Wallet().bRifle,*Objective.ToCompactString());
    if (!InitialBots) Finish(ECrossReason::Time);
}
void AShooterGameMode::UpdateBeacon(bool bVisible)
{
    if(!bVisible)
    {
        if(ObjectiveBeacon.IsValid()) ObjectiveBeacon->Destroy();
        ObjectiveBeacon.Reset(); return;
    }
    auto* Mesh=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    if(!Mesh) return;
    auto* A=GetWorld()->SpawnActor<AStaticMeshActor>(Objective,FRotator::ZeroRotator);
    if(!A) return;
    A->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
    A->GetStaticMeshComponent()->SetStaticMesh(Mesh);
    A->SetActorScale3D(FVector(.45,.45,1.1)); A->SetActorEnableCollision(false);
    A->Tags.Add(TEXT("CrosslineTerminal"));
    ObjectiveBeacon=A;
}
void AShooterGameMode::SetObjectiveHeld(bool bHeld)
{
    const bool bReleaseWithProgress = !bHeld && bObjectiveHeld && Held>0.f && CanFight() && !Match().bTerminalActive;
    if (bHeld)
    {
        ObjectiveReleaseNoticeUntil=0.;
        ObjectiveReleaseNoticeSite=INDEX_NONE;
    }
    else if (bReleaseWithProgress)
    {
        ObjectiveReleaseNoticeUntil=Now()+1.6;
        ObjectiveReleaseNoticeSite=CurrentSite;
        // Release and re-press can be dispatched before the next Tick.
        Held=0.f;
    }
    bObjectiveHeld=bHeld && CanFight() && !Match().bTerminalActive;
}
void AShooterGameMode::Finish(ECrossReason Why,bool bWonEarly)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Crossline_Finish);
    const AShooterCharacter* SettlingPlayer=Player();
    FCrossRound Change=RoundSnapshot();
    if(!Change.Resolve(Why,Now(),SettlingPlayer && !SettlingPlayer->IsDead()) || !CommitRound(Change)) return;
    if(Career)Career->Settle(FCrossRound::IsWin(Why),Change.Complete(),Change.bTerminalActive?CurrentSite:INDEX_NONE);
    bTerminalWonEarly222=bWonEarly && Why==ECrossReason::Secured && Match().bTerminalActive;
    if (PlantedDevice.IsValid())
    {
        if (bTerminalWonEarly222) PlantedDevice->Destroy();
        else PlantedDevice->Resolve(Why==ECrossReason::Secured);
    }
    bRecapHold=false;
    if(auto* P=Player()) P->DoStopFiring();
    for(auto& Bot:Bots) if(Bot.IsValid())
    {
        Bot->StopShooting();
        if(auto* C=Cast<AAIController>(Bot->GetController())) C->StopMovement();
    }
    ApplyInput();
    UE_LOG(LogTemp,Display,TEXT("CROSSLINE_RECAP round=%d score=%d:%d reason=%d"),Match().Round,Match().Wins,Match().Losses,int32(Why));
}
void AShooterGameMode::Tick(float Delta)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Crossline_RoundTick);
    Super::Tick(Delta);
    if(bPaused) return;
    if(Match().Phase!=ECrossPhase::Live)
    {
        HealthSeenPawn160.Reset(); HealthSeen160=INDEX_NONE; HealthLoss160=0;
    }
    if(bCrossScoreboard)
        if(auto* PC=UGameplayStatics::GetPlayerController(this,0); !PC || !PC->IsInputKeyDown(EKeys::Tab))
            bCrossScoreboard=false;
    const auto Phase=Match().Phase;
    if(Phase==ECrossPhase::Buy && Match().Left(Now())<=0) BeginLive();
    if(Phase==ECrossPhase::Live)
    {
        LiveBots=0; for(const auto& Bot:Bots) if(Bot.IsValid() && Bot->CurrentHP>0) ++LiveBots;
        auto* P=Player();
        if(!P || P->IsDead())
        {
            HealthSeenPawn160.Reset(); HealthSeen160=INDEX_NONE; HealthLoss160=0;
        }
        else
        {
            const int32 Hp=P->CrossHP();
            if(HealthSeenPawn160.Get()!=P || HealthSeenRound160!=Match().Round || Hp>HealthSeen160)
                HealthLoss160=0;
            else if(HealthSeen160>Hp)
            {
                HealthLoss160=HealthSeen160-Hp;
                HealthBeforeLoss270=HealthSeenFraction270;
                HealthLossUntil160=Now()+1.15;
            }
            HealthSeenFraction270=P->CrossHealthFraction();
            HealthSeenPawn160=P; HealthSeenRound160=Match().Round; HealthSeen160=Hp;
        }

        if(Match().bTerminalActive)
        {
            if(Match().Left(Now())<=0) {Finish(ECrossReason::Secured);return;}
            if(LiveBots==0) {Finish(ECrossReason::Secured,true);return;}
            AShooterNPC* Candidate=nullptr;
            for(const auto& Bot:Bots)
            {
                if(!Bot.IsValid() || Bot->CurrentHP<=0) continue;
                const auto* Brain=Cast<ACrosslineBotController>(Bot->GetController());
                if(!Brain || !CrosslineBotPolicy::TerminalCounterSettled(Brain->CrossHoldingTerminal(),
                   Bot->GetCharacterMovement()->IsMovingOnGround(),Bot->CrossIsBlind(),Bot->CrossFiring(),
                   Bot->GetVelocity().SizeSquared2D())) continue;
                if(!CanReachActiveTerminalFrom(Bot->GetActorLocation(),Bot.Get())) continue;
                // Retain the same worker while eligible; a second Bot cannot inherit another Bot's hold.
                if(!Candidate || DisarmingBot.Get()==Bot.Get())Candidate=Bot.Get();
            }
            if(Candidate!=DisarmingBot.Get() || !Candidate)DisarmHeld=0.f;
            DisarmingBot=Candidate;
            if(Candidate)DisarmHeld+=Delta;
            if(DisarmHeld>=FCrossRound::DisarmSeconds) Finish(ECrossReason::Disabled);
            return;
        }
        if(!P || P->IsDead())
        {
            Finish(ECrossReason::KnockedOut);return;
        }
        if(LiveBots==0) {Finish(ECrossReason::Cleared);return;}
        if(Match().Left(Now())<=0) {Finish(ECrossReason::Time);return;}
        UpdateClosestSite();
        UpdateObjectiveBearings();
        if (Held<=0.f && IsPlantingObjective()) P->CrossBeginPlanting();
        Held=(bNearObjective && bObjectiveHeld) ? Held+Delta : 0.f;
        if (Held>=FCrossRound::ArmSeconds)
        {
            FCrossRound Change=RoundSnapshot();
            if (!Change.ActivateTerminal(Now()) || !CommitRound(Change)) return;
            FVector Ground=PositionOfSite(CurrentSite);
            if (!SiteMarkers[CurrentSite].IsValid()) Ground.Z-=65.f;
            // The case opens toward local -X; present the latches and digits to the planter.
            const FVector AwayFromPlayer=Ground-P->GetActorLocation();
            FActorSpawnParameters Spawn;
            Spawn.ObjectFlags|=RF_Transient;
            Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            PlantedDevice=GetWorld()->SpawnActor<ACrosslinePlantedDevice>(Ground,FRotator(0,AwayFromPlayer.Rotation().Yaw,0),Spawn);
            if (PlantedDevice.IsValid()) PlantedDevice->BeginCountdown(Match().Left(Now()));
            bObjectiveHeld=false; Held=0; bNearObjective=false;
            UE_LOG(LogTemp,Display,TEXT("CROSSLINE_TERMINAL_ARMED round=%d site=%d"),Match().Round,CurrentSite);
        }
    }
    if(Phase==ECrossPhase::Recap && !bRecapHold && Match().Left(Now())<=0) Confirm();
}
void AShooterGameMode::OpenMenuLookSettings()
{
    if(Match().Phase==ECrossPhase::Menu && !bPaused && !bArenaTravelPending)
    {
        bMenuLookSettings=true;
        if(auto* Sound=GetWorld()->GetSubsystem<UCrosslineSoundOutput>())Sound->Refresh();
    }
}
void AShooterGameMode::CloseMenuLookSettings()
{
    if(!IsMenuLookSettingsOpen()) return;
    CommitCrossLook();
    bMenuLookSettings=false;
}
void AShooterGameMode::HoldRecap()
{
    if(!bPaused && Match().Phase==ECrossPhase::Recap) bRecapHold=true;
}
void AShooterGameMode::Confirm()
{
    if(bArenaTravelPending)return;
    if(IsMenuLookSettingsOpen()){CloseMenuLookSettings();return;}
    if(bPaused)
    {
        if(bConfirmAbandon) {bConfirmAbandon=false;return;}
        CommitCrossLook(); bPaused=false; bPauseFromFocusLoss229=false; UGameplayStatics::SetGamePaused(this,false); ApplyInput();return;
    }
    switch(Match().Phase)
    {
        case ECrossPhase::Menu: case ECrossPhase::Match:
        {
            FCrossRound Start;
            Start.Begin(Now(),GetDefault<UCrosslineSupplySettings>()->GetOffer());
            Start.bQuick=bQuickMatch;
            if(CommitRound(Start))
            {
                if(Career) Career->BeginMatch();
                FreshRound();
            }
            break;
        }
        case ECrossPhase::Buy: BeginLive(); break;
        case ECrossPhase::Recap:
        {
            bRecapHold=false;
            FCrossRound Change=RoundSnapshot();
            if(Change.Complete())
            {
                Change.Phase=ECrossPhase::Match;
                if (CommitRound(Change)) { ClearBots(); UpdateBeacon(false); ApplyInput(); }
            }
            else
            {
                Change.Next(Now());
                if (CommitRound(Change)) FreshRound();
            }
            break;
        }
        default: break;
    }
}
void AShooterGameMode::BackToMenu()
{
    if (bPaused) {CommitCrossLook(); bPaused=false; UGameplayStatics::SetGamePaused(this,false);}
    bMenuLookSettings=false; bConfirmAbandon=false; bPauseFromFocusLoss229=false; if (CommitRound(FCrossRound{})) FreshRound();
}
void AShooterGameMode::RequestAbandon()
{
    if(!bPaused)return;
    if(bConfirmAbandon)BackToMenu();else bConfirmAbandon=true;
}
void AShooterGameMode::RetryCrossLookFromUI()
{
    if(!(IsMenuLookSettingsOpen() || (bPaused && !bConfirmAbandon)))return;
    if(bCrossLookSaveFailed)CommitCrossLook();
    if(bDimFlashSaveFailed242)SaveDimFlash242();
}

void AShooterGameMode::ResetCrossLookFromUI()
{
    if (!(IsMenuLookSettingsOpen() || (bPaused && !bConfirmAbandon))) return;
    PreviewCrossLook(1.f);
    CommitCrossLook();
}
void AShooterGameMode::AdjustPausedLook(int32 Step)
{
    if (!(IsMenuLookSettingsOpen() || (bPaused && !bConfirmAbandon)) || (Step!=1 && Step!=-1)) return;
    PreviewCrossLook(CrossSensitivity + .05f*Step);
    CommitCrossLook();
}
void AShooterGameMode::OpenAbandonConfirmation()
{
    if (bPaused && !bConfirmAbandon) RequestAbandon();
}
void AShooterGameMode::ConfirmAbandonFromKey()
{
    if (bPaused && bConfirmAbandon) RequestAbandon();
}
void AShooterGameMode::RequestMenuQuit()
{
    if(Match().Phase!=ECrossPhase::Menu || bPaused || IsMenuLookSettingsOpen()) return;
    if(auto* PC=UGameplayStatics::GetPlayerController(this,0)) PC->ConsoleCommand(TEXT("quit"));
}
void AShooterGameMode::HandleClockAppActivation216(bool bActive)
{
    if(bActive || bPaused || bHandlingClockLoss216 || (Match().Phase!=ECrossPhase::Buy && Match().Phase!=ECrossPhase::Recap)) return;
    TGuardValue<bool> Guard(bHandlingClockLoss216,true);
    Escape(); // No automatic resume on activation.
    bPauseFromFocusLoss229=bPaused;
}
void AShooterGameMode::Escape()
{
    
    if(IsMenuLookSettingsOpen() || bPaused) {Confirm();return;}
    if(Match().Phase==ECrossPhase::Live || Match().Phase==ECrossPhase::Buy || Match().Phase==ECrossPhase::Recap)
    {
        if(auto* P=Player()) P->DoStopFiring();
        bPauseFromFocusLoss229=false; bConfirmAbandon=false; bObjectiveHeld=false; Held=0.f; bPaused=UGameplayStatics::SetGamePaused(this,true); if(bPaused){HealthSeen160=INDEX_NONE;HealthLoss160=0;} ApplyInput();
    }
    else if(Match().Phase!=ECrossPhase::Menu) BackToMenu();
}
void AShooterGameMode::BuyPistol()
{
    if (!bPaused)
    {
        FCrossRound Change=RoundSnapshot();
        Change.Buy(false,Now());
        CommitRound(Change); // Failed requests also carry purchase feedback.
    }
}
void AShooterGameMode::BuyRifle()
{
    if (!bPaused)
    {
        FCrossRound Change=RoundSnapshot();
        Change.Buy(true,Now());
        CommitRound(Change); // Failed requests also carry purchase feedback.
    }
}
void AShooterGameMode::BuyArmor()
{
    if (IsBuyInputActive())
    {
        FCrossRound Change=RoundSnapshot();
        Change.BuyArmor(Now());
        CommitRound(Change); // Failed requests also carry purchase feedback.
    }
}

bool AShooterGameMode::GetPracticeSite(int32 Site,FVector& Location,bool& bActive) const
{
    if(Site<0 || Site>1 || !SiteMarkers[Site].IsValid())return false;
    Location=PositionOfSite(Site);
    bActive=Match().bTerminalActive && CurrentSite==Site;
    return true;
}

float AShooterGameMode::DamageAfterPlayerArmor(const AShooterCharacter* Target,float Incoming)
{
    if (!CanFight() || Target!=Player() || Wallet().ArmorLeft<=0.f || !(Incoming>0.f)) return Incoming;
    FCrossRound Change=RoundSnapshot();
    const float Remaining=Change.DamageAfterArmor(Incoming);
    return CommitRound(Change) ? Remaining : Incoming;
}
void AShooterGameMode::ApplyInput()
{
    if(auto* PC=UGameplayStatics::GetPlayerController(this,0))
    {
        const bool bUI=bPaused || Match().Phase!=ECrossPhase::Live;
        bCrossScoreboard=false;
        PC->ResetIgnoreMoveInput(); PC->ResetIgnoreLookInput();
        PC->SetIgnoreMoveInput(bUI); PC->SetIgnoreLookInput(bUI);
        PC->bShowMouseCursor=bUI;
        if(bUI)
        {
            FInputModeGameAndUI Mode; Mode.SetHideCursorDuringCapture(false); Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
            if(GEngine && GEngine->GameViewport)Mode.SetWidgetToFocus(GEngine->GameViewport->GetGameViewportWidget());
            PC->SetInputMode(Mode);
        }
        else
        {
            FInputModeGameOnly Mode; Mode.SetConsumeCaptureMouseDown(true); PC->SetInputMode(Mode);
        }
        PC->FlushPressedKeys();
        if(auto* P=Cast<AShooterCharacter>(PC->GetPawn())) P->CrossSetGameplayInput(!bUI);
    }
}
bool AShooterGameMode::HasSite(int32 I) const
{
    return I>=0 && I<2 && (SiteMarkers[I].IsValid() || (I==0 && ObjectiveBeacon.IsValid()));
}
FVector AShooterGameMode::PositionOfSite(int32 I) const
{
    return I>=0 && I<2 && SiteMarkers[I].IsValid()? SiteMarkers[I]->GetActorLocation():Objective;
}
bool AShooterGameMode::HasSiteLine(const AActor* Pawn) const
{
    return Pawn && HasSiteLineFrom(Pawn->GetActorLocation(),Pawn);
}
bool AShooterGameMode::HasSiteLineFrom(const FVector& From,const AActor* Ignore) const
{
    return CanSeeSiteFrom(CurrentSite,From,Ignore);
}
bool AShooterGameMode::CanSeeSiteFrom(int32 Site,const FVector& From,const AActor* Ignore) const
{
    if(!HasSite(Site))return false;
    // Authored targets are on walkable ground. Check at torso height; an adjacent wall blocks the interaction.
    const FVector End=PositionOfSite(Site)+FVector(0,0,SiteMarkers[Site].IsValid()?65.f:0.f);
    FCollisionQueryParams Params(SCENE_QUERY_STAT(CrosslineSiteAccess),false,Ignore);
    if(SiteMarkers[Site].IsValid())Params.AddIgnoredActor(SiteMarkers[Site].Get());
    return !GetWorld()->LineTraceTestByObjectType(From,End,
            FCollisionObjectQueryParams(ECC_WorldStatic),Params);
}
void AShooterGameMode::UpdateClosestSite()
{
    if(Match().bTerminalActive || !Player())return;
    const FVector P=Player()->GetActorLocation();
    const FVector A=PositionOfSite(0),B=PositionOfSite(1);
    const double AD=HasSite(0)?FVector::DistSquared2D(P,A):-1.,BD=HasSite(1)?FVector::DistSquared2D(P,B):-1.;
    const int32 Selected=FCrossSites::Select(AD,P.Z-A.Z,BD,P.Z-B.Z,CurrentSite);
    if(Selected!=CurrentSite)Held=0.f;
    CurrentSite=Selected; bNearObjective=false;
    if(Selected==INDEX_NONE)return;
    Objective=PositionOfSite(Selected);
    bNearObjective=FCrossSites::InRange(Selected==0?AD:BD,P.Z-Objective.Z) && HasSiteLine(Player());
}
void AShooterGameMode::UpdateObjectiveBearings()
{
    const auto* P=Player();
    for(int32 I=0;I<2;++I)
    {
        if(!P || !HasSite(I)) {ObjectiveBearing[I]=INDEX_NONE;continue;}
        const FVector V=PositionOfSite(I)-P->GetActorLocation();
        const double RelativeYaw=FMath::FindDeltaAngleDegrees(static_cast<double>(P->GetViewRotation().Yaw),static_cast<double>(V.Rotation().Yaw));
        ObjectiveBearing[I]=BearingSector(RelativeYaw,ObjectiveBearing[I]);
    }
}
FText AShooterGameMode::PhaseLabel() const
{
    const int32 Rem=FMath::CeilToInt(Match().Left(Now()));
    return FText::FromString(FString::Printf(TEXT("%02d  :  %02d     /     %02d:%02d     /     R%02d"),Match().Wins,Match().Losses,Rem/60,Rem%60,Match().Round));
}
FText AShooterGameMode::RoundStrip() const
{
    FString S;
    for(int32 I=0;I<Match().RoundLimit();++I)
    {
        const auto R=Match().History[I];
        if(Match().Phase==ECrossPhase::Match || Match().Phase==ECrossPhase::Recap)
        {
            if(R==ECrossReason::None)break;
            if(I>0)S+=(I==4?TEXT("\n"):TEXT("    "));
            S+=FString::Printf(TEXT("%02d %s"),I+1,FCrossRound::IsWin(R)?TEXT("胜"):TEXT("负"));
            continue;
        }
        S+=FString::Printf(TEXT("%02d %s%s"),I+1,R==ECrossReason::None?TEXT("·"):FCrossRound::IsWin(R)?TEXT("W"):TEXT("L"),I==3?TEXT("\n"):TEXT("      "));
    }
    return FText::FromString(S);
}
FText AShooterGameMode::Headline() const
{
    if(bPaused)return FText::FromString(bConfirmAbandon?TEXT("离开本场？"):TEXT("对局暂停"));
    switch(Match().Phase)
    {
    case ECrossPhase::Menu:return FText::FromString(TEXT("CROSSLINE"));
    case ECrossPhase::Buy:return FText::FromString(TEXT("选择装备"));
    case ECrossPhase::Recap:return FText::FromString(FCrossRound::IsWin(Match().Reason)?TEXT("本回合胜利"):TEXT("本回合失利"));
    case ECrossPhase::Match:return FText::FromString(Match().Complete() && Match().Wins==Match().WinTarget()?TEXT("比赛胜利"):TEXT("比赛失利"));
    default:return FText::GetEmpty();
    }
}
static const TCHAR* CrosslineSettledReason222(ECrossReason Why,bool bTerminal,bool bWonEarly)
{
    return Why==ECrossReason::Secured && bTerminal && bWonEarly
        ? TEXT("装置已安放，守方已全灭") : FCrossRoundPresentation::Result(Why,bTerminal);
}
FText AShooterGameMode::DetailLabel() const
{
    if(bPaused && !bConfirmAbandon && bPauseFromFocusLoss229)
    {
        if(Match().Phase==ECrossPhase::Buy)return FText::FromString(TEXT("窗口失焦，购买倒计时已暂停。继续后返回购买界面。"));
        if(Match().Phase==ECrossPhase::Recap)return FText::FromString(TEXT("窗口失焦，战报倒计时已暂停。继续后返回回合战报。"));
    }
    if(bPaused && !bConfirmAbandon && Match().Phase==ECrossPhase::Live && Match().bTerminalActive)
        return FText::FromString(TEXT("引爆倒计时已暂停，继续后返回守包阶段。"));
    if(bPaused)return FText::FromString(bConfirmAbandon?TEXT("返回主菜单后，本场比分不保留。"):TEXT("回合计时已暂停，继续后回到当前阶段。"));
    if(Match().Phase==ECrossPhase::Buy)return FText::FromString(FString::Printf(TEXT("回合 %02d    /    %d 秒后自动开始"),Match().Round,FMath::CeilToInt(Match().Left(Now()))));
    const auto SettledReason=[this]()->FString {
        const auto* Why=CrosslineSettledReason222(Match().Reason,Match().bTerminalActive,bTerminalWonEarly222);
        const bool bNamedSite=Match().bTerminalActive && HasSite(CurrentSite);
        const auto* Site=bNamedSite?(IsSaffron()?(CurrentSite==1?TEXT("B 水庭  /  "):TEXT("A 香料街  /  ")):(CurrentSite==1?TEXT("B 泵站  /  "):SiteMarkers[0].IsValid()?TEXT("A 集装箱区  /  "):TEXT("A 爆破点  /  "))):TEXT("");
        return FString(Site)+Why;
    };
    if(Match().Phase==ECrossPhase::Recap)
    {
        const bool bValidRound=Match().Round>=1 && Match().Round<=FCrossRound::MaxRounds;
        const FCrossEconomyReceipt Entry=bValidRound?Wallet().Ledger[Match().Round-1]:FCrossEconomyReceipt{};
        const auto* Carry=Match().Complete()?TEXT("本场结算"):
            Entry.bCarriesRifle?TEXT("装备：保留步枪"):
            Entry.bHadRifle?TEXT("装备：步枪已丢失，下回合从手枪开始"):TEXT("装备：下回合可重新选购");
        const TCHAR* Cap=Entry.Award<Entry.ScheduledAward?TEXT("（上限）"):TEXT("");
        const FString Schedule=bRecapHold?FString(TEXT("已停留 · 按 Enter 继续")):
            FString::Printf(TEXT("%d 秒后%s"),FMath::CeilToInt(Match().Left(Now())),Match().Complete()?TEXT("查看最终比分"):TEXT("进入下一回合"));
        const FString ArmorLine=Entry.ArmorSpent?TEXT("\n")+ArmorReceipt(Entry):FString();
        return FText::FromString(FString::Printf(TEXT("%s\n资金 +%d · 余额 %d%s\n%s%s\n%s"),
            *SettledReason(),Entry.Award,Entry.Closing,Cap,Carry,*ArmorLine,*Schedule));
    }
    if(Match().Phase==ECrossPhase::Match)return FText::FromString(FString::Printf(TEXT("最后一回合：%s"),*SettledReason()));
    return FText::FromString(bQuickMatch?TEXT("进攻方   /   速赛   /   先赢两回合"):TEXT("进攻方   /   爆破模式   /   先赢四回合"));
}
FText AShooterGameMode::PurchaseLabel() const
{
    const auto R=Wallet().LastPurchase;
    if(R==ECrossPurchase::Insufficient)return FText::FromString(FString::Printf(TEXT("资金不足，还差 %d    /    保留手枪"),FCrossRound::RiflePrice-Wallet().Credits));
    const TCHAR* Note=R==ECrossPurchase::Refunded?TEXT("已退回 650"):R==ECrossPurchase::AlreadySelected?TEXT("已选，无重复扣费"):R==ECrossPurchase::Equipped?TEXT("已扣除 650"):TEXT("可在本阶段更换");
    return FText::FromString(FString::Printf(TEXT("余额 %d    /    %s\n当前：%s"),Wallet().Credits,Note,Wallet().bRifle?TEXT("步枪 + 手枪"):TEXT("手枪")));
}
ECrossSiteReadout AShooterGameMode::ObjectiveReadout() const
{
    // No extra trace in the HUD. The gameplay tick has already checked the line of sight.
    const auto* P=Player();
    const bool bHasSite=HasSite(CurrentSite);
    const FVector Offset=P && bHasSite?P->GetActorLocation()-Objective:FVector::ZeroVector;
    return FCrossRoundPresentation::Site(bHasSite,Match().bTerminalActive,P && !P->IsDead(),
        P && Offset.SizeSquared2D()<=FMath::Square(160.),
        FCrossSites::InRange(0.,Offset.Z),bNearObjective,Held,DisarmHeld);
}
FText AShooterGameMode::ObjectiveLabel() const
{
    const TCHAR* Name=ArenaSiteName(CurrentSite);
    auto Text=[](const FString& S){return FText::FromString(S);};
    switch(ObjectiveReadout())
    {
        case ECrossSiteReadout::WrongLevel:
            return Text(FString::Printf(TEXT("%s  /  不在同一层，沿通道接近"),Name));
        case ECrossSiteReadout::Blocked:
            return Text(FString::Printf(TEXT("%s  /  有遮挡，请走到标记旁"),Name));
        case ECrossSiteReadout::Ready:
            if (!bObjectiveHeld && CurrentSite==ObjectiveReleaseNoticeSite && Now()<ObjectiveReleaseNoticeUntil)
                return Text(FString::Printf(TEXT("%s  /  安放已取消，重新按住 E"),Name));
            return Text(FString::Printf(TEXT("%s  /  按住 E 安放"),Name));
        case ECrossSiteReadout::Capturing:
            return Text(FString::Printf(TEXT("%s  /  安放中 %d%% · 松开重置"),Name,FCrossRoundPresentation::PendingPercent(Held,FCrossRound::ArmSeconds)));
        case ECrossSiteReadout::Defending:
            return Text(FString::Printf(TEXT("%s 已安放  /  守包至引爆"),Name));
        case ECrossSiteReadout::UnderDisarm:
            return Text(FString::Printf(TEXT("%s  /  守方正在拆除   %d%%"),Name,FCrossRoundPresentation::PendingPercent(DisarmHeld,FCrossRound::DisarmSeconds)));
        case ECrossSiteReadout::AwaitResult:
            return Text(FString::Printf(TEXT("%s 已安放  /  出局后等待结果"),Name));
        case ECrossSiteReadout::NoSite:return FText::GetEmpty();
        default:break;
    }
    const auto* P=Player(); if(!P)return FText::GetEmpty();
    FString Labels;
    for(int I=0;I<2;++I)if(HasSite(I))
    {
        const FVector V=PositionOfSite(I)-P->GetActorLocation();
        // Classify horizontal yaw only. Looking straight up or down must not change a site bearing.
        const double RelativeYaw=FMath::FindDeltaAngleDegrees(static_cast<double>(P->GetViewRotation().Yaw),static_cast<double>(V.Rotation().Yaw));
        constexpr const TCHAR* Sectors[]={TEXT("前方"),TEXT("右前"),TEXT("右侧"),TEXT("右后"),TEXT("后方"),TEXT("左后"),TEXT("左侧"),TEXT("左前")};
        const int32 Sector=ObjectiveBearing[I]==INDEX_NONE?BearingSector(RelativeYaw):ObjectiveBearing[I];
        const TCHAR* Dir=Sectors[Sector];
        if(!Labels.IsEmpty())Labels+=TEXT("\n");
        Labels+=FString::Printf(TEXT("%s   %s · 水平 %d m"),ArenaSiteName(I),
            Dir,FMath::RoundToInt(V.Size2D()/100.f));
    }
    return Text(Labels);
}

#include "CrosslinePresentation.inl"
bool AShooterGameMode::GetActiveTerminal(FVector& At) const
{
    if(!Match().bTerminalActive||!CanFight()||!HasSite(CurrentSite))return false;
    At=Objective;return true;
}
bool AShooterGameMode::CanReachActiveTerminalFrom(const FVector& From,const AActor* Ignore) const
{
    FVector At;
    return GetActiveTerminal(At)
        && FCrossSites::InRange(FVector::DistSquared2D(From,At),From.Z-At.Z,145.)
        && HasSiteLineFrom(From,Ignore);
}
