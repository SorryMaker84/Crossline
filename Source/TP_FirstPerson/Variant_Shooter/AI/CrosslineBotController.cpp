#include "CrosslineBotController.h"
#include "CrosslineGadget.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "CrosslineDefenderProfile.h"
#include "ShooterGameMode.h"
#include "ShooterCharacter.h"
#include "ShooterNPC.h"
#include "NavigationSystem.h"
#include "Navigation/PathFollowingComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/TextRenderComponent.h"
#include "Components/CapsuleComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "TimerManager.h"
#include "Engine/World.h"

namespace CBP=CrosslineBotPolicy;

ACrosslineBotController::ACrosslineBotController()
{
    bAttachToPawn=true;
    SetActorTickEnabled(true);
}

void ACrosslineBotController::OnPossess(APawn* InPawn)
{
    Super::OnPossess(InPawn);
    Home=Memory=InPawn->GetActorLocation();
    const uint32 Seed=CBP::RouteSeed(FMath::RoundToInt(Home.X/40.),FMath::RoundToInt(Home.Y/40.),RoundVariation);
    Phase=Seed&7u;
    FString Level;
    FParse::Value(FCommandLine::Get(),TEXT("CrosslineBotDifficulty="),Level);
    const auto Difficulty=Level.Equals(TEXT("rookie"),ESearchCase::IgnoreCase) ? CBP::Difficulty::Rookie :
        Level.Equals(TEXT("veteran"),ESearchCase::IgnoreCase) ? CBP::Difficulty::Veteran : CBP::Difficulty::Regular;
    Profile=CBP::Settings(Difficulty);
    if(const auto* Mode=GetWorld()->GetAuthGameMode<AShooterGameMode>())
    {
        if(const auto* Tuning=Mode->GetSelectedDefenderProfile())
        {
            Profile.Reaction+=FMath::Max(0.,Tuning->FirstSightDelayBonus);
            Profile.Rest+=FMath::Max(0.,Tuning->BurstRestBonus);
        }
    }

    AuthoredPatrol.Reset();
    TArray<AActor*> Nodes;
    UGameplayStatics::GetAllActorsWithTag(this,TEXT("CrosslinePatrol"),Nodes);
    for(const AActor* Node:Nodes) if(IsValid(Node)) AuthoredPatrol.Add(Node->GetActorLocation());
    AuthoredPatrol.Sort([this](const FVector& A,const FVector& B)
    {
        const double DA=FVector::DistSquared2D(A,Home), DB=FVector::DistSquared2D(B,Home);
        if(DA!=DB) return DA<DB;
        if(A.X!=B.X) return A.X<B.X;
        if(A.Y!=B.Y) return A.Y<B.Y;
        return A.Z<B.Z;
    });
    AuthoredPatrol.SetNum(FMath::Min(8,AuthoredPatrol.Num()));
    PatrolDeck.Init(AuthoredPatrol.IsEmpty()?8u:uint32(AuthoredPatrol.Num()),Seed);
    UE_LOG(LogTemp,Display,TEXT("CROSSLINE_BOT_ROUTE bot=%s authored=%d phase=%u seed=%u difficulty=%d"),*GetName(),AuthoredPatrol.Num(),Phase,Seed,int32(Difficulty));
    KnownUntil=NextPatrol=SeenSince=BurstUntil=NextBurst=0.;
    SearchSince=-1.; Behavior=255; bSawBefore=bFromSight=bPatrolGoal=bTerminalHeld=false;
    CancelRoute();
    if(auto* B=Cast<AShooterNPC>(InPawn))
    {
        B->bUseControllerRotationYaw=false;
        auto* Move=B->GetCharacterMovement();
        Move->MaxWalkSpeed=Profile.Speed; Move->bOrientRotationToMovement=false;
        Move->bUseControllerDesiredRotation=true;
        Move->RotationRate=FRotator(0.,250.,0.);
        if(Difficulty==CBP::Difficulty::Rookie || FParse::Param(FCommandLine::Get(),TEXT("CrosslineBotCues")))
        {
            // Training-only world glyph, never drawn through occluders.
            Cue=NewObject<UTextRenderComponent>(B);
            Cue->SetupAttachment(B->GetRootComponent());
            Cue->SetRelativeLocation(FVector(2.,0.,123.));
            Cue->SetHorizontalAlignment(EHTA_Center);
            Cue->SetVerticalAlignment(EVRTA_TextCenter);
            Cue->SetWorldSize(26.f); Cue->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Cue->SetHiddenInGame(true); Cue->RegisterComponent();
        }
    }
    GetWorldTimerManager().SetTimer(Pulse,this,&ACrosslineBotController::Think,.18f,true,.07f+.008f*Phase);
}

void ACrosslineBotController::SetCue(const TCHAR* Glyph,FColor Color)
{
    if(!IsValid(Cue)) return;
    const bool bHide=!Glyph;
    if(!bHide)
    {
        const FString Next(Glyph);
        if(Cue->Text.ToString()!=Next) Cue->SetText(FText::FromString(Next));
        if(Cue->TextRenderColor!=Color) Cue->SetTextRenderColor(Color);
    }
    Cue->SetHiddenInGame(bHide);
}

void ACrosslineBotController::OnUnPossess()
{
    GetWorldTimerManager().ClearTimer(Pulse);
    ClearFocus(EAIFocusPriority::Gameplay);
    if(auto* B=Cast<AShooterNPC>(GetPawn())) B->StopShooting();
    if(IsValid(Cue)) Cue->DestroyComponent();
    Cue=nullptr;
    CancelRoute();
    Super::OnUnPossess();
}

void ACrosslineBotController::Hear(const FVector& At)
{
    const auto* B=Cast<AShooterNPC>(GetPawn());
    if(!B || B->CurrentHP<=0 || bSawBefore || FVector::DistSquared(B->GetActorLocation(),At)>FMath::Square(2000.f)) return;
    const double Now=GetWorld()->GetTimeSeconds();
    const bool bFresh=!CBP::MemoryLive(Now,KnownUntil) || FVector::DistSquared(Memory,At)>FMath::Square(110.f);
    if(bFresh)
    {
        SearchSince=-1.;
        if(Behavior==CBP::Investigate) CancelRoute();
    }
    // Nearby sounds refresh expiry but cannot restart an exhausted path every heartbeat.
    if(bFresh || !bFromSight) { Memory=At; bFromSight=false; }
    KnownUntil=Now+4.;
}

void ACrosslineBotController::StopOwnedMove()
{
    if(!ActiveMove.IsValid()) return;
    ActiveMove=FAIRequestID::InvalidRequest;
    if(GetPawn() && GetMoveStatus()!=EPathFollowingStatus::Idle) StopMovement();
}

void ACrosslineBotController::CancelRoute()
{
    StopOwnedMove();
    Route=ERoute::Unset; Attempts=0; bTryDetour=bDetour=false; RetryAfter=DetourUntil=0.;
}

void ACrosslineBotController::Change(uint8 Next)
{
    if(Behavior==Next) return;
    CancelRoute();
    bPatrolGoal=false;
    SearchSince=-1.;
    bTerminalHeld=false;
    Behavior=Next;
    UE_LOG(LogTemp,Display,TEXT("CROSSLINE_BOT state=%d bot=%s"),Behavior,*GetName());
}

void ACrosslineBotController::CompleteLeg(bool bSuccess,double Now)
{
    if(bSuccess && !bDetour)
    {
        Route=ERoute::Arrived;
        UE_LOG(LogTemp,Display,TEXT("CROSSLINE_BOT_NAV arrived state=%d attempts=%u bot=%s"),Behavior,Attempts,*GetName());
        return;
    }
    if(!CBP::CanIssue(Attempts))
    {
        Route=ERoute::Exhausted;
        UE_LOG(LogTemp,Display,TEXT("CROSSLINE_BOT_NAV exhausted state=%d attempts=%u bot=%s"),Behavior,Attempts,*GetName());
        return;
    }
    bTryDetour=Behavior!=CBP::Terminal && !bDetour && !bSuccess && Attempts<CBP::MoveBudget-1;
    Route=ERoute::Waiting; RetryAfter=Now+(bSuccess?.12:CBP::NextTry(Attempts));
}

void ACrosslineBotController::OnMoveCompleted(FAIRequestID Id,const FPathFollowingResult& Result)
{
    Super::OnMoveCompleted(Id,Result);
    if(!ActiveMove.IsValid() || !CBP::CompletionMatches(ActiveMove.GetID(),Id.GetID())) return;
    ActiveMove=FAIRequestID::InvalidRequest;
    CompleteLeg(Result.IsSuccess(),GetWorld()->GetTimeSeconds());
}

ACrosslineBotController::ERoute ACrosslineBotController::NavigateTo(const FVector& At,float Radius,double Now)
{
    const FVector Here=GetPawn()->GetActorLocation();
    if(Route==ERoute::Unset || FVector::DistSquared(At,RequestedGoal)>FMath::Square(140.f))
    {
        CancelRoute();
        Route=ERoute::Waiting; RequestedGoal=At;
    }
    if(Route==ERoute::Moving)
    {
        const double MovedSq=FVector::DistSquared2D(Here,ProgressAt);
        if(MovedSq>=FMath::Square(35.f)) { ProgressAt=Here; LastProgress=Now; }
        if((bDetour && Now>=DetourUntil) || GetMoveStatus()==EPathFollowingStatus::Idle ||
            CBP::RetryStalled(Now,LastProgress,MovedSq))
        {
            StopOwnedMove();
            CompleteLeg(false,Now);
        }
    }
    if(Route!=ERoute::Waiting || Now<RetryAfter) return Route;

    const auto* Nav=UNavigationSystemV1::GetCurrent(GetWorld());
    bDetour=bTryDetour; bTryDetour=false;
    ++Attempts;
    FVector Probe=RequestedGoal;
    const bool bTerminalApproach=Behavior==CBP::Terminal;
    if(bTerminalApproach)
    {
        const int32 Slot=CBP::TerminalSlot(Attempts,Phase);
        if(Slot>=0)
            Probe+=FRotator(0.,Slot*90.,0.).Vector()*91.;
    }
    else if(bDetour)
    {
        const FVector Dir=(RequestedGoal-Here).GetSafeNormal2D();
        const FVector Side(-Dir.Y,Dir.X,0.);
        const int32 Sign=((Phase+Attempts/2)&1) ? 1 : -1;
        Probe=Here+Side*(Sign*145.)+Dir*45.;
    }
    FNavLocation Point;
    const FVector Extent=bTerminalApproach ? FVector(50.,50.,180.) :
        bDetour ? FVector(60.,60.,135.) : FVector(115.,115.,230.);
    if(!Nav || !Nav->ProjectPointToNavigation(Probe,Point,Extent))
    { CompleteLeg(false,Now); return Route; }

    if(bTerminalApproach)
    {
        const auto* Bot=Cast<AShooterNPC>(GetPawn());
        const auto* M=GetWorld()->GetAuthGameMode<AShooterGameMode>();
        const FVector Center=Point.Location+FVector(0.,0.,Bot ? Bot->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 0.);
        // A valid Recast point can sit on the wrong side of a wall: validate before issuing the move.
        if(!Bot || !M || !M->CanReachActiveTerminalFrom(Center,Bot))
        { CompleteLeg(false,Now); return Route; }
    }

    FAIMoveRequest Request(Point.Location);
    Request.SetAcceptanceRadius(bDetour?32.f:Radius).SetReachTestIncludesGoalRadius(false)
        .SetReachTestIncludesAgentRadius(false).SetAllowPartialPath(false).SetProjectGoalLocation(false);
    const FPathFollowingRequestResult Result=MoveTo(Request);
    if(Result.Code==EPathFollowingRequestResult::RequestSuccessful && Result.MoveId.IsValid())
    {
        ActiveMove=Result.MoveId; Route=ERoute::Moving; ProgressAt=Here; LastProgress=Now; DetourUntil=Now+1.2;
    }
    else CompleteLeg(Result.Code==EPathFollowingRequestResult::AlreadyAtGoal,Now);
    return Route;
}

void ACrosslineBotController::UpdateTerminal(AShooterNPC& Bot,const AShooterGameMode& Mode,const FVector& At,double Now)
{
    const bool bAccess=Mode.CanReachActiveTerminalFrom(Bot.GetActorLocation(),&Bot);
    const auto Step=CBP::TerminalAction(bAccess,Route==ERoute::Arrived,Bot.GetVelocity().SizeSquared2D());
    const bool bWasHolding=bTerminalHeld;
    bTerminalHeld=Step==CBP::TerminalStep::Hold;
    if(bTerminalHeld || Step==CBP::TerminalStep::Settle)
    {
        CancelRoute();
        SetFocalPoint(At+FVector(0.,0.,65.),EAIFocusPriority::Gameplay);
        if(bTerminalHeld && !bWasHolding)
            UE_LOG(LogTemp,Display,TEXT("CROSSLINE_BOT_TERMINAL holding bot=%s"),*GetName());
        return;
    }
    if(Step==CBP::TerminalStep::RecheckArrival)
    {
        // Path completion is not permission to interact. A moved/blocked bot uses its remaining budget.
        CompleteLeg(false,Now);
    }
    NavigateTo(At,27.f,Now);
}

void ACrosslineBotController::Scan(AShooterNPC* B,double Now)
{
    if(SearchSince<0.)
    {
        CancelRoute(); SearchSince=Now; SearchHeading=B->GetActorRotation().Yaw;
        UE_LOG(LogTemp,Display,TEXT("CROSSLINE_BOT_SCAN source=%s bot=%s"),bFromSight ? TEXT("sight"):TEXT("sound"),*GetName());
    }
    const double Elapsed=Now-SearchSince;
    if(Elapsed>=2.05) { KnownUntil=0.; ClearFocus(EAIFocusPriority::Gameplay); SetCue(nullptr,{}); return; }
    const FRotator Look(0.,SearchHeading+CBP::SearchYaw(Elapsed,(Phase&1)?1:-1),0.);
    SetFocalPoint(B->GetPawnViewLocation()+Look.Vector()*400.,EAIFocusPriority::Gameplay);
    SetCue(TEXT("?"),FColor(110,205,242));
}

void ACrosslineBotController::Think()
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Crossline_BotThink);
    auto* B=Cast<AShooterNPC>(GetPawn());
    const auto* M=GetWorld()->GetAuthGameMode<AShooterGameMode>();
    auto* P=Cast<AShooterCharacter>(UGameplayStatics::GetPlayerPawn(this,0));
    const bool Active=CBP::RoundActive(M && M->CanFight(),B && B->CurrentHP>0);
    const bool Blind=Active && B->CrossIsBlind();
    const double Now=GetWorld()->GetTimeSeconds();
    FVector Eye=FVector::ZeroVector, TargetEye=FVector::ZeroVector, Terminal=FVector::ZeroVector;
    bool Visible=false;
    if(CBP::CanObserve(Active,Blind,P && !P->IsDead()))
    {
        Eye=B->GetPawnViewLocation(); TargetEye=P->GetPawnViewLocation();
        const FVector Diff=TargetEye-Eye;
        if(CBP::InView(true,bSawBefore,Diff.SizeSquared(),FVector::DotProduct(B->GetActorForwardVector(),Diff.GetSafeNormal()),Profile.SightRange))
        {
            FCollisionQueryParams Q; Q.AddIgnoredActor(B); Q.AddIgnoredActor(P);
            Visible=!GetWorld()->LineTraceTestByChannel(Eye,TargetEye,ECC_Visibility,Q)
                && !ACrosslineGadget::MistBlocksSight(GetWorld(),Eye,TargetEye);
        }
    }
    const bool HasTerminal=Active && !Blind && !Visible && M->GetActiveTerminal(Terminal);
    const auto Next=CBP::Select(Active,Blind,Visible,HasTerminal,CBP::MemoryLive(Now,KnownUntil));
    Change(Next);
    if(Next==CBP::Contact)
    {
        if(!bSawBefore) SeenSince=Now;
        bSawBefore=true; bFromSight=true; Memory=P->GetActorLocation(); KnownUntil=Now+4.5;
        SetFocalPoint(TargetEye,EAIFocusPriority::Gameplay);
        if(FVector::DistSquared2D(Eye,TargetEye)>FMath::Square(850.f)) NavigateTo(Memory,600.f,Now); else CancelRoute();
        const double Wait=CrossFirstSightDelay();
        const bool bReacting=Now-SeenSince<Wait;
        SetCue(bReacting?TEXT("!"):nullptr,FColor(255,190,102));
        if(B->CrossFiring() && Now>=BurstUntil) { B->StopShooting(); NextBurst=Now+CrossBurstRest(); }
        if(B->CrossFiring()) B->CrossUpdateAimSample(Memory,Profile.AimScale);
        if(!bReacting && Now>=NextBurst && !B->CrossFiring())
        { B->CrossUpdateAimSample(Memory,Profile.AimScale); B->StartShooting(nullptr); BurstUntil=Now+Profile.Burst; }
        return;
    }
    bSawBefore=false; ClearFocus(EAIFocusPriority::Gameplay);
    if(B && B->CrossFiring()) B->StopShooting();
    SetCue(Blind?TEXT("~"):nullptr,FColor(240,239,170));
    if(!Active || Blind) return;
    const FVector Here=B->GetActorLocation();
    if(Next==CBP::Terminal)
    {
        UpdateTerminal(*B,*M,Terminal,Now);
        return;
    }
    if(Next==CBP::Investigate)
    {
        if(FVector::DistSquared2D(Here,Memory)<=FMath::Square(125.f) || SearchSince>=0.)
        { Scan(B,Now); return; }
        const ERoute Status=NavigateTo(Memory,86.f,Now);
        if(Status==ERoute::Arrived || Status==ERoute::Exhausted) Scan(B,Now);
        return;
    }
    if(!bPatrolGoal && Now>=NextPatrol)
    {
        const uint32 Node=PatrolDeck.Next();
        const float Angle=Node*PI*.25f;
        PatrolGoal=AuthoredPatrol.IsEmpty() ? Home+FVector(FMath::Cos(Angle),FMath::Sin(Angle),0.)*450. : AuthoredPatrol[Node];
        bPatrolGoal=true;
    }
    if(bPatrolGoal)
    {
        const ERoute Status=NavigateTo(PatrolGoal,54.f,Now);
        if(Status==ERoute::Arrived || Status==ERoute::Exhausted)
        {
            CancelRoute(); bPatrolGoal=false;
            NextPatrol=Now+(Status==ERoute::Exhausted?.55:.42+.07*Phase);
        }
    }
}
