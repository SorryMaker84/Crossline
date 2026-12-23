    // Every live layer is explicitly hit-test invisible. Only actual modal buttons receive pointer input.
    auto Live=[this]{return CanFight()?EVisibility::HitTestInvisible:EVisibility::Collapsed;};
    auto Alive=[this]{
        const auto* P=Player();
        return CanFight() && P && !P->IsDead()?EVisibility::HitTestInvisible:EVisibility::Collapsed;
    };
    auto OutPending=[this]{
        const auto* P=Player();
        return CanFight() && Match().bTerminalActive && (!P || P->IsDead())
            ?EVisibility::HitTestInvisible:EVisibility::Collapsed;
    };
    auto Near=[this]{return CanFight() && FCrossRoundPresentation::ShowPrompt(ObjectiveReadout())
        ?EVisibility::HitTestInvisible:EVisibility::Collapsed;};
    auto Bearing=[this]{return CanFight() && ObjectiveReadout()==ECrossSiteReadout::Approach
        ?EVisibility::HitTestInvisible:EVisibility::Collapsed;};
    auto LiveScores=[this]{return CanFight() && bCrossScoreboard?EVisibility::HitTestInvisible:EVisibility::Collapsed;};
    auto IsHoldingUtility=[this]{
        const auto* P=Player(); return P && P->CrossSlotIndex()>=4 && P->CrossSlotIndex()<=6;
    };
    auto UtilityNotice=[this]{const auto* P=Player();return P?P->CrossUtilitySelectionNotice():FText::GetEmpty();};
    auto HasUtilityNotice=[UtilityNotice]{return !UtilityNotice().IsEmpty();};
    auto UtilityHint=[this]{
        const auto* P=Player(); if(!P)return FText::GetEmpty();
        if(P->CrossSelectedUtilityCharges()<=0)return CX(TEXT("已用完"));
        if(P->CrossUtilityKind()==ECrossUtilityKind::Mist)return CX(TEXT("左键投放  ·  遮挡视线 6 秒"));
        return CX(TEXT("左键投掷  ·  短延时生效"));
    };
    // These brushes outlive BuildOverlay. Vertical metrics for the Chinese labels and
    // the display digits differ, so align the two runs in their own slots.
    static const FSlateRoundedBoxBrush HUDPlate(FLinearColor::White,6.f);
    static const FSlateRoundedBoxBrush HUDKey(FLinearColor::White,3.f);
    static const FLinearColor HUDRed(1.f,.16f,.11f);
    static const FLinearColor HUDLoss(.99f,.61f,.30f); // Keep recent damage amber even at critical HP.
    // Neutral brush tints let Slate use the exact state colors rather than
    // multiplying them by the theme's blue fill. Loss and current HP stack.
    static const FProgressBarStyle HUDFill=[]{
        FProgressBarStyle S=FCoreStyle::Get().GetWidgetStyle<FProgressBarStyle>(TEXT("ProgressBar"));
        S.SetBackgroundImage(FSlateNoResource());
        S.SetFillImage(FSlateColorBrush(FLinearColor::White));
        return S;
    }();
    static const FProgressBarStyle HUDTrack=[]{
        FProgressBarStyle S=HUDFill;
        S.SetBackgroundImage(FSlateColorBrush(Edge));
        return S;
    }();
    auto HUDNumber=[](int32 Size){return FCoreStyle::GetDefaultFontStyle("Bold",Size);};
    auto UtilityInventory=SNew(SHorizontalBox);
    constexpr ECrossUtilityKind UtilityKinds[]={ECrossUtilityKind::Flash,ECrossUtilityKind::Pulse,ECrossUtilityKind::Fire,ECrossUtilityKind::Mist};
    constexpr const TCHAR* UtilityKeys[]={TEXT("4 闪"),TEXT("5 冲"),TEXT("6 燃"),TEXT("8 雾")};
    static_assert(UE_ARRAY_COUNT(UtilityKeys)==UE_ARRAY_COUNT(UtilityKinds));
    for(int32 I=0;I<UE_ARRAY_COUNT(UtilityKinds);++I)
    {
        const auto Kind=UtilityKinds[I]; const TCHAR* Key=UtilityKeys[I];
        UtilityInventory->AddSlot().AutoWidth().Padding(I?5.f:0.f,0,0,0)
        [SNew(SBorder).BorderImage(&HUDKey).Padding(FMargin(5,3))
         .BorderBackgroundColor_Lambda([this,Kind,IsHoldingUtility]{
             const auto* P=Player();
             const bool IsSelected=IsHoldingUtility() && P && P->CrossUtilityKind()==Kind;
             return FSlateColor(IsSelected?Tangerine:FLinearColor::White.CopyWithNewOpacity(.10f));
         })
         [SNew(STextBlock).Font(Font(12,true))
          .ColorAndOpacity_Lambda([this,Kind,IsHoldingUtility]{
              const auto* P=Player();
              if(IsHoldingUtility() && P && P->CrossUtilityKind()==Kind)return FSlateColor(Coal);
              return FSlateColor(P && P->CrossUtilityCharges(Kind)>0?Chalk:Fog);
          })
          .Text_Lambda([this,Kind,Key]{
              const auto* P=Player();
              return CX(FString::Printf(TEXT("%s  %d"),Key,P?FMath::Max(0,P->CrossUtilityCharges(Kind)):0));
          })]];
    }
    auto Readout=[this,IsHoldingUtility] {
        const auto* P=Player(); if(!P)return FText::GetEmpty();
        if(const auto* G=P->CrossGun()) return CX(FString::Printf(TEXT("%02d"),G->GetBulletCount()));
        return CX(IsHoldingUtility()?FString::FromInt(FMath::Max(0,P->CrossSelectedUtilityCharges())):FString(TEXT("—")));
    };
    auto Reserve=[this] {
        const auto* P=Player(); if(!P)return FText::GetEmpty();
        if(const auto* G=P->CrossGun()) return CX(FString::Printf(TEXT("/  %02d"),G->CrossReserve()));
        return FText::GetEmpty();
    };
    auto Equipment=[this]{
        const auto* P=Player(); if(!P)return FText::GetEmpty();
        switch(P->CrossSlotIndex())
        {
        case 1:return CX(TEXT("01   步枪"));
        case 2:return CX(TEXT("02   手枪"));
        case 3:return CX(TEXT("03   近战"));
        case 4: case 5: case 6:return ACrosslineGadget::DisplayName(P->CrossUtilityKind());
        default:return FText::GetEmpty();
        }
    };
    auto ClockText=[this]{const int32 T=FMath::CeilToInt(Match().Left(Now()));return CX(FString::Printf(TEXT("%02d:%02d"),T/60,T%60));};
    auto Score=[this](bool PlayerTeam){return CX(FString::Printf(TEXT("%d"),PlayerTeam?Match().Wins:Match().Losses));};
    const bool bOldScore288=
        false;
    auto TeamScore288=[Score,bOldScore288,HUDNumber](bool bMine)->TSharedRef<SWidget>
    {
        const FLinearColor Ink=bMine?Signal:Caution;
        auto Digits=SNew(STextBlock).Font(HUDNumber(27)).ColorAndOpacity(Ink)
            .Text_Lambda([Score,bMine]{return Score(bMine);});
        if(bOldScore288)return Digits;
        return SNew(SVerticalBox)
            +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
              [Line(bMine?TEXT("我方"):TEXT("对手"),13,Chalk,true)]
            +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Digits];
    };
    auto TeamPlate=[TeamScore288](bool bMine){
        return SNew(SBox).WidthOverride(70)
         [SNew(SBorder).BorderImage(&HUDPlate).BorderBackgroundColor(Carbon.CopyWithNewOpacity(.91f))
          .HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(FMargin(5,4))[TeamScore288(bMine)]];
    };
    auto BarS=[](FLinearColor C){return SNew(SBox).HeightOverride(2)[SNew(SBorder).BorderImage(White()).BorderBackgroundColor(C)];};
    auto HUD=SNew(SOverlay).Visibility_Lambda(Live);
    HUD->AddSlot().VAlign(VAlign_Top).HAlign(HAlign_Center).Padding(0,20)
    [SNew(SVerticalBox)
      +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
      [SNew(SHorizontalBox)
       +SHorizontalBox::Slot().AutoWidth()[TeamPlate(true)]
       +SHorizontalBox::Slot().AutoWidth().Padding(4,0)
       [SNew(SBox).WidthOverride(128)
        [SNew(SBorder).BorderImage(&HUDPlate).BorderBackgroundColor(Coal.CopyWithNewOpacity(.93f))
         .HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(FMargin(6,4))
         [SNew(SVerticalBox)
          +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
           [SNew(STextBlock).Font(Font(13,true)).ColorAndOpacity(Fog)
            .Text_Lambda([this]{return CX(Match().bTerminalActive?TEXT("引爆倒计时"):TEXT("回合剩余"));})]
          +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
           [SNew(STextBlock).Font(HUDNumber(27)).Text_Lambda(ClockText)
            .ColorAndOpacity_Lambda([this]{return FSlateColor(Match().Left(Now())<10. || Match().bTerminalActive?Caution:Chalk);})]]]]
       +SHorizontalBox::Slot().AutoWidth()[TeamPlate(false)]]
      +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0,4,0,0)
      [SNew(SBorder).BorderImage(&HUDPlate).BorderBackgroundColor(Coal.CopyWithNewOpacity(.8f)).Padding(FMargin(13,3))
       [SNew(STextBlock).Font(Font(14,true)).ColorAndOpacity(Chalk)
        .Text_Lambda([this]{return CX(FString::Printf(TEXT("第 %02d 回合   ·   对手剩余 %d"),Match().Round,LiveBots));})]]
      +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0,7,0,0)
      [SNew(SBorder).Visibility_Lambda(OutPending).BorderImage(&HUDPlate)
        .BorderBackgroundColor(Coal.CopyWithNewOpacity(.93f)).Padding(FMargin(12,5))
        [Line(TEXT("已出局 · 爆破倒计时继续"),17,Caution,true)]]
    ];
    HUD->AddSlot().VAlign(VAlign_Top).HAlign(HAlign_Left).Padding(24,20)
    [SNew(SBorder).Visibility_Lambda(Bearing).BorderImage(&HUDPlate).BorderBackgroundColor(Coal.CopyWithNewOpacity(.80f)).Padding(FMargin(14,9))
      [SNew(SVerticalBox)
        +SVerticalBox::Slot().AutoHeight()
         [SNew(SHorizontalBox)
          +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,8,0)
           [SNew(SBox).WidthOverride(5).HeightOverride(16)[SNew(SBorder).BorderImage(&HUDKey).BorderBackgroundColor(Tangerine)]]
          +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Line(TEXT("爆破点方位"),13,Chalk,true)]
          +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(12,0,0,0)
           [SNew(STextBlock).Font(Font(12,true)).ColorAndOpacity(Signal)
            .Visibility_Lambda([]{return CrosslineTabOverlay::UsesLiveMap()
                ? EVisibility::HitTestInvisible : EVisibility::Collapsed;})
            .Text(CX(TEXT("按住 Tab 看地图")))]]
        +SVerticalBox::Slot().AutoHeight().Padding(0,5)
         [SNew(STextBlock).Font(Font(14,true)).ColorAndOpacity(Chalk).Text_Lambda([this]{return ObjectiveLabel();})]
        +SVerticalBox::Slot().AutoHeight()
         [Line(TEXT("沿同字母路牌进场 · 按住 E 安放"),12,Fog,true)]]];
    HUD->AddSlot().VAlign(VAlign_Bottom).HAlign(HAlign_Center).Padding(0,0,0,82)
    [SNew(SBorder).Visibility_Lambda(Near).BorderImage(&HUDPlate).BorderBackgroundColor(Coal.CopyWithNewOpacity(.91f)).Padding(FMargin(17,8))
      [SNew(SVerticalBox)
        +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
         [SNew(STextBlock).Font(Font(15,true)).ColorAndOpacity_Lambda([this]{return FSlateColor(FCrossRoundPresentation::IsWarning(ObjectiveReadout())?Caution:Match().bTerminalActive?Moss:Chalk);}).Text_Lambda([this]{return ObjectiveLabel();})]
        +SVerticalBox::Slot().AutoHeight()
         [SNew(SBox).HeightOverride(11).Padding(FMargin(0,5,0,0))
          .Visibility_Lambda([this]{const auto R=ObjectiveReadout();
              return R==ECrossSiteReadout::Capturing || R==ECrossSiteReadout::UnderDisarm?EVisibility::HitTestInvisible:EVisibility::Collapsed;})
          [SNew(SProgressBar).Style(&HUDTrack)
          .FillColorAndOpacity_Lambda([this]{return FSlateColor(DisarmHeld>0?Caution:Moss);})
          .Percent_Lambda([this]{return TOptional<float>(FMath::Clamp(Match().bTerminalActive?DisarmHeld/FCrossRound::DisarmSeconds:Held/FCrossRound::ArmSeconds,0.f,1.f));})]]]];
    const bool bStatusRailWide =
        true;
    const bool bStatusRail =
        true;
    const auto ArmorReadout=SNew(STextBlock).Font(Font(14,true)).ColorAndOpacity(Signal)
        .Visibility_Lambda([this]{return Wallet().HasArmorReceipt(Match().Round)?EVisibility::HitTestInvisible:EVisibility::Collapsed;})
        .Text_Lambda([this]{return CX(FString::Printf(TEXT("护甲  %s"),*FText::AsNumber(Wallet().ArmorLeft).ToString()));});
    // Separate chip keeps the health rail width and baseline fixed while it is visible.
    HUD->AddSlot().VAlign(VAlign_Bottom).HAlign(HAlign_Left).Padding(bStatusRail?(bStatusRailWide?201.f:169.f):98.f,22.f)
    [SNew(SBorder).Visibility_Lambda([this]{
        const auto* P=Player();
        return CanFight() && !bCrossScoreboard && P && !P->IsDead() && HealthSeenPawn160.Get()==P &&
            HealthSeenRound160==Match().Round && HealthLoss160>0 && Now()<HealthLossUntil160
            ?EVisibility::HitTestInvisible:EVisibility::Collapsed;
     }).BorderImage(&HUDKey).BorderBackgroundColor(Coal.CopyWithNewOpacity(.93f)).Padding(FMargin(9,5))
     [SNew(STextBlock).Font(Font(14,true)).ColorAndOpacity(HUDRed).Text_Lambda([this]{
         return CX(FString::Printf(TEXT("\u53d7\u51fb -%d"),HealthLoss160));
     })]];
    auto SprintReadout = SNew(STextBlock).Font(Font(11, true)).ColorAndOpacity(Fog)
        .Text_Lambda([this]{
            const auto* Pawn = Player();
            if (!Pawn) return FText::GetEmpty();
            const auto* Sprint = Pawn->GetCrossSprint();
            const int32 Percent = FMath::RoundToInt(Sprint->GetStaminaFraction() * 100.f);
            return CX(FString::Printf(TEXT("体力 %d%% · %s"), Percent,
                Sprint->IsSprinting() ? TEXT("冲刺中") : (Sprint->IsExhausted() || Percent<=5) ? TEXT("\u6062\u590d\u4e2d") : TEXT("V 冲刺")));
        });
    if(bStatusRail)
    {
        auto Health=[this]{const auto* P=Player(); return P?P->CrossHP():0;};
        auto HealthFraction=[this]{const auto* P=Player(); return P?P->CrossHealthFraction():0.f;};
        const bool bTrail270 =
            true;
        auto Upper270=[this,bTrail270,HealthFraction]{
            const auto* P=Player();
            const float Current=HealthFraction();
            const bool bShow=bTrail270 && CanFight() && !bCrossScoreboard && P && !P->IsDead() &&
                HealthSeenPawn160.Get()==P && HealthSeenRound160==Match().Round && HealthLoss160>0 && Now()<HealthLossUntil160;
            return TOptional<float>(bShow?FMath::Max(Current,HealthBeforeLoss270):0.f);
        };
        auto HealthInk=[HealthFraction]{return FSlateColor(HealthFraction()<=.25f?HUDRed:Chalk);};
        auto HealthTint=[HealthFraction]{return FSlateColor(HealthFraction()<=.25f?HUDRed:Moss);};
        auto CrossArm=[HealthTint](float W,float H){
            return SNew(SBox).WidthOverride(W).HeightOverride(H)
              [SNew(SBorder).BorderImage(White()).BorderBackgroundColor_Lambda(HealthTint).Padding(0)];
        };
        HUD->AddSlot().VAlign(VAlign_Bottom).HAlign(HAlign_Left).Padding(24,20)
        [SNew(SBox).Visibility_Lambda(Alive).WidthOverride(bStatusRailWide?170:138)
         [SNew(SBorder).BorderImage(&HUDPlate).BorderBackgroundColor(Coal.CopyWithNewOpacity(.87f)).Padding(FMargin(10,6))
          [SNew(SVerticalBox)
           +SVerticalBox::Slot().AutoHeight()
            [SNew(SHorizontalBox)
             +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
              [SNew(SOverlay).Visibility(bStatusRailWide?EVisibility::HitTestInvisible:EVisibility::Collapsed)
               +SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[CrossArm(18,6)]
               +SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[CrossArm(6,18)]]
             +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).Padding(bStatusRailWide?7:0,0,0,0)
                 [Line(TEXT("生命值"),bStatusRailWide?13:12,Chalk,true)]
             +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
                 [SNew(STextBlock).Font(HUDNumber(bStatusRailWide?29:26)).ColorAndOpacity_Lambda(HealthInk)
                    .Text_Lambda([Health]{return CX(FString::FromInt(Health()));})]]
           +SVerticalBox::Slot().AutoHeight().Padding(0,4,0,0)
             [SNew(SBox).HeightOverride(4)
              [SNew(SOverlay)
               +SOverlay::Slot()
               [SNew(SProgressBar).Style(&HUDTrack).FillColorAndOpacity(HUDLoss).Percent_Lambda(Upper270)]
               +SOverlay::Slot()
               [SNew(SProgressBar).Style(&HUDFill)
                 .FillColorAndOpacity_Lambda(HealthTint)
                 .Percent_Lambda([HealthFraction]{return TOptional<float>(HealthFraction());})]]]
           +SVerticalBox::Slot().AutoHeight()[ArmorReadout]
           +SVerticalBox::Slot().AutoHeight().Padding(0,4,0,0)[SprintReadout]]]];
    }
    else
    HUD->AddSlot().VAlign(VAlign_Bottom).HAlign(HAlign_Left).Padding(20,18)
    [SNew(SVerticalBox).Visibility_Lambda(Alive)
      +SVerticalBox::Slot().AutoHeight()[Line(TEXT("生命"),11,Chalk,true)]
      +SVerticalBox::Slot().AutoHeight()
       [SNew(STextBlock).Font(Font(28,true)).ColorAndOpacity_Lambda([this]{return FSlateColor(Player() && Player()->CrossHP()<=25?Caution:Chalk);})
        .Text_Lambda([this]{return CX(FString::Printf(TEXT("%d"),Player()?Player()->CrossHP():0));})]
      +SVerticalBox::Slot().AutoHeight()[ArmorReadout]
      +SVerticalBox::Slot().AutoHeight().Padding(0,4,0,0)[SprintReadout]];
    HUD->AddSlot().VAlign(VAlign_Bottom).HAlign(HAlign_Right).Padding(24,20)
    [SNew(SBorder).Visibility_Lambda(Alive).BorderImage(&HUDPlate)
        .BorderBackgroundColor(bStatusRail?Coal.CopyWithNewOpacity(.87f):FLinearColor::Transparent)
        .Padding(bStatusRailWide?FMargin(12,7):bStatusRail?FMargin(10,6):FMargin(0))
     [SNew(SVerticalBox)
      +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
        [SNew(STextBlock).Font(Font(bStatusRailWide?14:bStatusRail?13:11,true)).ColorAndOpacity(Chalk)
         .Text_Lambda([Equipment,bStatusRail,this]{
             return bStatusRail && Player() && Player()->CrossGun()
                  ? CX(Equipment().ToString()+TEXT("   \u00b7   \u5f39\u5323 / \u5907\u5f39")) : Equipment();
         })]
      +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
      [SNew(SHorizontalBox)
        +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,8,0)
        [SNew(STextBlock).Visibility_Lambda([this]{
            const auto* P=Player();
            return P&&P->CrossIsReloading()?EVisibility::HitTestInvisible:EVisibility::Collapsed;
         }).Font(Font(13,true)).ColorAndOpacity(Caution).Text(CX(TEXT("\u6362\u5f39\u4e2d")))]
        +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Bottom)[SNew(STextBlock).Font(HUDNumber(32)).ColorAndOpacity(Chalk).Text_Lambda(Readout)]
        +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Bottom).Padding(8,0,0,5)[SNew(STextBlock).Font(HUDNumber(17)).ColorAndOpacity(Fog).Text_Lambda(Reserve)]]
      +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right).Padding(0,1,0,0)
       [SNew(SOverlay)
        +SOverlay::Slot().HAlign(HAlign_Right)
        [SNew(STextBlock).Visibility_Lambda([IsHoldingUtility,HasUtilityNotice]{return IsHoldingUtility()&&!HasUtilityNotice()?EVisibility::HitTestInvisible:EVisibility::Collapsed;})
         .Font(Font(11)).ColorAndOpacity(Fog).Text_Lambda(UtilityHint)]
        +SOverlay::Slot().HAlign(HAlign_Right)
        [SNew(SBorder).Visibility_Lambda([HasUtilityNotice]{return HasUtilityNotice()?EVisibility::HitTestInvisible:EVisibility::Collapsed;})
         .BorderImage(&HUDKey).BorderBackgroundColor(Coal.CopyWithNewOpacity(.94f)).Padding(FMargin(6,2))
         [SNew(STextBlock).Font(Font(14,true)).ColorAndOpacity(Caution).Text_Lambda(UtilityNotice)]]]
      +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right).Padding(0,4,0,0)[UtilityInventory]]];
#include "CrosslineTerminalPrompt.inl"
    HUD->AddSlot()[SNew(SBox).Visibility_Lambda(Alive)[SNew(SCrosslineReticle)
        .HitFeedback_Lambda([this]{return float(FMath::Clamp((HitMarkerUntil-Now())/.19,0.,1.));})
        .Shot_Lambda([this]{return float(FMath::Clamp(1.-(Now()-ShotPulseAt)/.145,0.,1.));})
        .Injury_Lambda([this]{return FMath::Clamp(.66f+LastDamageAmount*.014f,.66f,1.f)*float(FMath::Clamp((DamagePulseAt+.70-Now())/.56,0.,1.));})
        .Bearing_Lambda([this]{
            const auto* P=Player();
            if(!P || !bDirectionalDamage)return FVector2f::ZeroVector;
            const FVector Dir=(LastDamageSource-P->GetActorLocation()).GetSafeNormal2D();
            const auto Yaw=FRotator(0.,P->GetControlRotation().Yaw,0.).Vector();
            return FVector2f(float(Yaw.X*Dir.Y-Yaw.Y*Dir.X),float(-FVector::DotProduct(Yaw,Dir)));
        })
        .Elimination_Lambda([this]{return bEliminationMarker;})]];
    HUD->AddSlot().HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(0,105,0,0)
    [SNew(STextBlock).Font(Font(16,true)).ShadowOffset(FVector2D(1.5,1.5)).ShadowColorAndOpacity(FLinearColor::Black)
        .Visibility_Lambda([this,Alive]{return Now()-HitPulseAt<(bEliminationMarker?.84:.48)?Alive():EVisibility::Collapsed;})
        .ColorAndOpacity_Lambda([this]{
            const float A=float(FMath::Clamp((HitPulseAt+(bEliminationMarker?.84:.48)-Now())/.18,0.,1.));
            return FSlateColor((bEliminationMarker?FLinearColor(1.f,.51f,.12f):FLinearColor(.70f,1.f,.94f)).CopyWithNewOpacity(A));
        })
        .Text_Lambda([this]{return CX(bEliminationMarker?FString(TEXT("击败")):
            FString::Printf(TEXT("命中   %d"),FMath::CeilToInt(LastHitAmount)));})];
    Root->AddSlot()[HUD];
    Root->AddSlot()[SNew(SBorder).Visibility_Lambda(Alive).BorderImage(White())
        .BorderBackgroundColor_Lambda([this]{return FSlateColor(GetCrossFlashTint242(Player()?Player()->CrossFlashAlpha():0.f));})];
    const auto ScorePanel=SNew(SBox).WidthOverride(410)
      [SNew(SBorder).BorderImage(&HUDPlate).BorderBackgroundColor(Coal.CopyWithNewOpacity(.96f)).Padding(22)
        [SNew(SVerticalBox)
          +SVerticalBox::Slot().AutoHeight()[Line(TEXT("对局战绩"),20,Chalk,true)]
          +SVerticalBox::Slot().AutoHeight().Padding(0,12,0,10)[BarS(Tangerine)]
          +SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Font(Font(18,true)).ColorAndOpacity(Chalk).Text_Lambda([this]{return CX(FString::Printf(TEXT("我方 %d  :  %d 对手     /     回合 %02d"),Match().Wins,Match().Losses,Match().Round));})]
          +SVerticalBox::Slot().AutoHeight().Padding(0,8)[SNew(STextBlock).Font(Font(15)).ColorAndOpacity(Moss).Text_Lambda([this]{return CX(FString::Printf(TEXT("资金 %d   /   对手剩余 %d"),Wallet().Credits,LiveBots));})]
          +SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Font(Font(14)).ColorAndOpacity(Fog).Text_Lambda([this]{return RoundStrip();})]
          +SVerticalBox::Slot().AutoHeight().Padding(0,9,0,0)[Line(TEXT("W 胜  /  L 负     ·     松开 Tab 返回"),11,Fog)]]];

    const bool bLiveMap=CrosslineTabOverlay::UsesLiveMap();
    if(bLiveMap)
    {
        const auto ActiveMapSite=[this]()->int32{
            return Match().Phase==ECrossPhase::Live && Match().bTerminalActive && HasSite(CurrentSite)?CurrentSite:INDEX_NONE;
        };

        const auto LocalMapPose=[this]()->TOptional<FVector>{
            const auto* P=Player();
            const auto* PC=P?Cast<APlayerController>(P->GetController()):nullptr;
            if(!P||P->IsDead()||!PC||!PC->IsLocalController())return {};
            const FVector L=P->GetActorLocation();
            return FVector(L.X,L.Y,PC->GetControlRotation().Yaw);
        };
        // Recover readable text on compact viewports without changing the other HUD layers.
        // The outer fit caps the zoom if height or platform DPI leaves less room.
        Root->AddSlot().Padding(16)
         [SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
          .Visibility_Lambda(LiveScores)
          [SNew(SDPIScaler).DPIScale_Lambda([]{
              const auto* Client=GEngine?GEngine->GameViewport.Get():nullptr;
              const int32 Width=Client&&Client->Viewport?Client->Viewport->GetSizeXY().X:0;
              if(Width<=0)return 1.f;
              return FMath::GetMappedRangeValueClamped(FVector2f(800.f,1024.f),FVector2f(1.25f,1.f),float(Width));
           })
           [SNew(SHorizontalBox)
          +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,12,0)
           [SNew(SBorder).BorderImage(&HUDPlate).BorderBackgroundColor(Coal.CopyWithNewOpacity(.97f)).Padding(18)
            [SNew(SVerticalBox)
             +SVerticalBox::Slot().AutoHeight()
               [SNew(SHorizontalBox)
                +SHorizontalBox::Slot().FillWidth(1)[Line(IsSaffron()?TEXT("赤砂集市 · 局内导览"):TEXT("07 \u53f7\u8f6c\u8fd0\u7ad9 \u00b7 \u5c40\u5185\u5bfc\u89c8"),22,Chalk,true)]
                +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(12,0,0,0)
                 [SNew(STextBlock).Font(Font(16,true)).ColorAndOpacity(Caution)
                   .Text_Lambda([ActiveMapSite]{const int32 Site=ActiveMapSite();return Site==INDEX_NONE?FText::GetEmpty():
                       CX(Site==0?TEXT("装置已安放在 A 点"):TEXT("装置已安放在 B 点"));})]]
             +SVerticalBox::Slot().AutoHeight().Padding(0,9,0,8)
              [IsSaffron()?StaticCastSharedRef<SWidget>(SNew(SCrosslineSaffronMap).LocalMapPose_Lambda(LocalMapPose).ActiveSite_Lambda(ActiveMapSite))
                          :StaticCastSharedRef<SWidget>(SNew(SCrosslineLiveMap).LocalMapPose_Lambda(LocalMapPose).ActiveSite_Lambda(ActiveMapSite))]
             +SVerticalBox::Slot().AutoHeight()
              [SNew(STextBlock).Font(Font(14)).ColorAndOpacity(Fog).Text_Lambda([this,LocalMapPose]{
                 if(LocalMapPose().IsSet())return CX(IsSaffron()?TEXT("白色箭头表示你的位置和朝向   ·   浅色为水庭高台"):TEXT("\u767d\u8272\u7bad\u5934\uff1a\u4f60\u7684\u4f4d\u7f6e\u548c\u671d\u5411   \u00b7   \u865a\u7ebf\u4ec5\u4f9b\u53c2\u8003"));
                 const auto* P=Player();
                 return P&&P->IsDead()?CX(TEXT("\u5df2\u51fa\u5c40 \u00b7 \u4e0d\u518d\u663e\u793a\u4f4d\u7f6e")):CX(TEXT("\u5f53\u524d\u65e0\u4f4d\u7f6e\u4fe1\u606f"));
               })]]]
          +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ScorePanel]]]];
    }
    else
        Root->AddSlot().HAlign(HAlign_Center).VAlign(VAlign_Center)
          [SNew(SBox).Visibility_Lambda(LiveScores)[ScorePanel]];
