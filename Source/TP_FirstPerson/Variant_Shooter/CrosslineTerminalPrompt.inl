// In BuildOverlay: identify a nearby, actually visible floor terminal. This layer
// does not decide interaction, show opponents or replace the status/progress HUD.
{
    struct FTerminalAnchorFrame
    {
        uint64 Frame=MAX_uint64;
        bool bShown=false;
        int32 Meters=0;
        int32 Site=INDEX_NONE;
        TWeakPtr<SBorder> Badge;
        float Stem=14.f;
        FVector2D Origin=FVector2D::ZeroVector;
    };
    const auto Anchor=MakeShared<FTerminalAnchorFrame>();
    const TWeakPtr<SOverlay> WeakHUD=HUD;
    auto SampleTerminal=[this,WeakHUD,Anchor]()
    {
        if(Anchor->Frame==GFrameCounter)return;
        Anchor->Frame=GFrameCounter;
        Anchor->bShown=false;
        const auto Host=WeakHUD.Pin();
        auto* Pawn=Player();
        if(!Host || !CanFight()) return;
        if(bCrossScoreboard) return;
        if(!Pawn || Pawn->IsDead()) return;
        if(Match().bTerminalActive) return;
        if(CurrentSite<0 || CurrentSite>1 || !HasSite(CurrentSite)) return;
        auto* PC=Cast<APlayerController>(Pawn->GetController());
        if(!PC || !PC->IsLocalController()) return;
        const FVector Base=PositionOfSite(CurrentSite);
        const FVector Local=Pawn->GetActorLocation();
        const double ApproachRadius=1100.;
        if(FVector::DistSquared2D(Local,Base)>FMath::Square(ApproachRadius) || FMath::Abs(Local.Z-Base.Z)>210.) return;
        FVector Eye; FRotator View;
        PC->GetPlayerViewPoint(Eye,View);
        // Test the floor device itself, not an airborne label sticking over a wall.
        const FVector Target=Base+FVector(0.,0.,8.);
        const auto Readout=ObjectiveReadout();
        // Keep the bottom HUD as the sole interaction/progress surface.
        if(Readout!=ECrossSiteReadout::Approach) return;
        if(FVector::DotProduct(View.Vector(),Target-Eye)<=0.) return;
        FVector2D Pixel;
        int32 W=0,H=0; PC->GetViewportSize(W,H);
        const FVector2D Extent=Host->GetCachedGeometry().GetLocalSize();
        if(W<=0 || H<=0 || Extent.X<150. || Extent.Y<120.) return;
        const FVector AimPoint=Base+FVector(0.,0.,125.);
        const bool bProjected=PC->ProjectWorldLocationToScreen(AimPoint,Pixel,true);
        if(!bProjected) return;
        FVector2D Screen=bProjected?FVector2D(Pixel.X*Extent.X/W,Pixel.Y*Extent.Y/H):FVector2D::ZeroVector;
        const double MarginX=93.;
        const bool bInView=bProjected && Screen.X>=MarginX && Screen.X<=Extent.X-MarginX && Screen.Y>=95. && Screen.Y<=Extent.Y-60.;
        if(!bInView) return;
        FCollisionQueryParams Q(SCENE_QUERY_STAT(CrosslineTerminalLabelVisibility),false,Pawn);
        if(SiteMarkers[CurrentSite].IsValid())Q.AddIgnoredActor(SiteMarkers[CurrentSite].Get());
        if(ObjectiveBeacon.IsValid())Q.AddIgnoredActor(ObjectiveBeacon.Get());
        if(GetWorld()->LineTraceTestByChannel(Eye,Target,ECC_Visibility,Q)) return;
        Anchor->Site=CurrentSite;
        // Keep the projected badge clear of the reticle.
        if(GetWorld()->LineTraceTestByChannel(Eye,AimPoint,ECC_Visibility,Q)) return;
        Anchor->Meters=FMath::RoundToInt((Base-Local).Size2D()/100.f);
        Anchor->Origin=Screen-FVector2D(86.,64.);
        Anchor->Stem=14.f;
        const auto Badge=Anchor->Badge.Pin();
        const FVector2D Measured=Badge?FVector2D(Badge->GetDesiredSize()):FVector2D::ZeroVector;
        const FVector2D Size=Measured.X>0. && Measured.Y>0.?Measured:FVector2D(172.,54.);
        const FVector2D Center=Extent*.5, Guard(17.*Extent.X/W,17.*Extent.Y/H);
        const double Top=Anchor->Origin.Y, Left=Screen.X-Size.X*.5;
        const bool Over=Left<Center.X+Guard.X && Left+Size.X>Center.X-Guard.X && Top<Center.Y+Guard.Y && Top+Size.Y>Center.Y-Guard.Y;
        const double Lift=Over?FMath::Clamp(Top+Size.Y-(Center.Y-Guard.Y)+2.,0.,FMath::Min(104.,FMath::Max(0.,Top-8.))):0.;
        Anchor->Origin.Y-=Lift;
        const double Bottom=Anchor->Origin.Y+Size.Y;
        double Tip=Screen.Y;
        if(FMath::Abs(Screen.X-Center.X)<=Guard.X+1. && Bottom<=Center.Y-Guard.Y)
            Tip=FMath::Min(Tip,Center.Y-Guard.Y-1.);
        Anchor->Stem=float(FMath::Max(0.,Tip-Bottom));
        Anchor->bShown=true;
    };
    auto TerminalTone=[Anchor] {
        return Anchor->Site==0?FLinearColor(.42f,.85f,.77f):FLinearColor(1.f,.74f,.32f);
    };
    TSharedPtr<SBorder> CueBadge;
    HUD->AddSlot().HAlign(HAlign_Left).VAlign(VAlign_Top)
      .Padding(TAttribute<FMargin>::CreateLambda([Anchor,SampleTerminal]{SampleTerminal();return FMargin(Anchor->Origin.X,Anchor->Origin.Y,0.f,0.f);}))
      [SNew(SBox).WidthOverride(172).Visibility_Lambda([Anchor,SampleTerminal]{
          SampleTerminal();return Anchor->bShown?EVisibility::HitTestInvisible:EVisibility::Collapsed;
      })
       [SNew(SVerticalBox)
        +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
         [SAssignNew(CueBadge,SBorder).BorderImage(White()).BorderBackgroundColor(Carbon.CopyWithNewOpacity(.95f)).Padding(FMargin(10,5))
          [SNew(SHorizontalBox)
           +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Fill).Padding(0,0,8,0)
            [SNew(SBox).WidthOverride(3)[SNew(SBorder).BorderImage(White()).Padding(0)
              .BorderBackgroundColor_Lambda([TerminalTone]{return FSlateColor(TerminalTone());})]]
           +SHorizontalBox::Slot().AutoWidth()
            [SNew(SVerticalBox)
             +SVerticalBox::Slot().AutoHeight()
              [SNew(STextBlock).Font(Font(16,true)).ColorAndOpacity_Lambda([TerminalTone]{return FSlateColor(TerminalTone());})
               .Text_Lambda([Anchor]{return CX(Anchor->Site==0?TEXT("A  /  爆破点"):TEXT("B  /  爆破点"));})]
             +SVerticalBox::Slot().AutoHeight()
              [SNew(STextBlock).Font(Font(13,true)).ColorAndOpacity(Chalk).Text_Lambda([Anchor]{
                return CX(FString::Printf(TEXT("安放位置   %d m"),Anchor->Meters));})]]]]
        +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
         [SNew(SBox).WidthOverride(2).HeightOverride_Lambda([Anchor]{return FOptionalSize(Anchor->Stem);})
          [SNew(SBorder).BorderImage(White()).Padding(0).BorderBackgroundColor_Lambda([TerminalTone]{return FSlateColor(TerminalTone());})]]]];
    Anchor->Badge=CueBadge;
}
