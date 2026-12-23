// BuildOverlay scope. Presentation only; the round ledger remains authoritative.
const auto Receipt119=[this]{
    return Match().Round>=1 && Match().Round<=FCrossRound::MaxRounds?Wallet().Ledger[Match().Round-1]:FCrossEconomyReceipt{};
};
const FLinearColor RecapSky(.22f,.62f,1.f), RecapEmber(1.f,.29f,.105f);
const auto Metric119=[](TAttribute<FText> Label,TAttribute<FText> Value,FLinearColor Tint,bool bNumber)->TSharedRef<SWidget>{
    return SNew(SBox).Padding(FMargin(22,15))
    [SNew(SVerticalBox)
     +SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Font(Font(16)).ColorAndOpacity(Fog).Text(Label)]
     +SVerticalBox::Slot().AutoHeight().Padding(0,6,0,0)
      [SNew(STextBlock).Font(bNumber?FCoreStyle::GetDefaultFontStyle("Bold",32):Font(19,true))
        .ColorAndOpacity(Tint).Text(Value).AutoWrapText(true)]];
};
const auto Divider119=[](){
    return SNew(SBox).WidthOverride(1)[SNew(SBorder).BorderImage(White()).BorderBackgroundColor(Edge)];
};
// The countdown and hold action share the original deadline. Only the brush changes.
static const FSlateBrush RecapTrack119=[]{
    FSlateBrush Track=*White();
    Track.TintColor=Edge;
    return Track;
}();
Root->AddSlot().Padding(20)[SNew(SBox).Visibility_Lambda([Present]{return Present(ECrossPhase::Recap);})
[CXShell(SNew(SBorder).BorderImage(CXPanel()).BorderBackgroundColor(Carbon).Padding(FMargin(32,26))
 [SNew(SVerticalBox)
  +SVerticalBox::Slot().AutoHeight()[SNew(SHorizontalBox)
    +SHorizontalBox::Slot().FillWidth(1)
     [SNew(SVerticalBox)
      +SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Font(Font(15,true)).ColorAndOpacity(RecapEmber)
        .Text_Lambda([this]{return CX(FString::Printf(TEXT("回合战报    /    ROUND  %02d"),Match().Round));})]
      +SVerticalBox::Slot().AutoHeight().Padding(0,5,0,4)
       [SNew(STextBlock).Font(Font(38,true)).ColorAndOpacity(Chalk).Text_Lambda([this]{return Headline();})]]
    +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Line(TEXT("我方"),17,Fog)]
    +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(18,0)
     [SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold",44)).ColorAndOpacity(RecapSky)
       .Text_Lambda([this]{return CX(FString::FromInt(Match().Wins));})]
    +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Line(TEXT(":"),26,Fog)]
    +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(18,0)
     [SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold",44)).ColorAndOpacity(RecapEmber)
       .Text_Lambda([this]{return CX(FString::FromInt(Match().Losses));})]
    +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Line(TEXT("对手"),17,Fog)]]
  +SVerticalBox::Slot().AutoHeight().Padding(0,1,0,5)[SNew(STextBlock).Font(Font(16,true)).ColorAndOpacity(Moss)
      .Text_Lambda([this]{return Career?CX(Career->Report()):FText::GetEmpty();})]
  +SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Font(Font(18)).ColorAndOpacity(Fog).AutoWrapText(true).Text_Lambda([this]{const TCHAR* S=Match().bTerminalActive && HasSite(CurrentSite)?ArenaSiteName(CurrentSite):TEXT("");return CX(FString(S)+(*S?TEXT("   /   "):TEXT(""))+CrosslineSettledReason222(Match().Reason,Match().bTerminalActive,bTerminalWonEarly222));})]
  +SVerticalBox::Slot().AutoHeight().Padding(0,20,0,16)
   [SNew(SBorder).BorderImage(White()).BorderBackgroundColor(Coal).Padding(0)
   [SNew(SHorizontalBox)
    +SHorizontalBox::Slot().FillWidth(.30f)[Metric119(TAttribute<FText>::CreateLambda([Receipt119]{const auto E=Receipt119();return CX(E.Award<E.ScheduledAward?TEXT("回合收入 · 封顶"):TEXT("回合收入"));}),TAttribute<FText>::CreateLambda([Receipt119]{return CX(FString::Printf(TEXT("+%d"),Receipt119().Award));}),RecapSky,true)]
    +SHorizontalBox::Slot().AutoWidth().Padding(0,18)[Divider119()]
    +SHorizontalBox::Slot().FillWidth(.27f)[Metric119(CX(TEXT("当前余额")),TAttribute<FText>::CreateLambda([Receipt119]{return CX(FString::FromInt(Receipt119().Closing));}),Chalk,true)]
    +SHorizontalBox::Slot().AutoWidth().Padding(0,18)[Divider119()]
    +SHorizontalBox::Slot().FillWidth(.43f)[Metric119(
        TAttribute<FText>::CreateLambda([this]{return CX(Match().Complete()?TEXT("装备结算"):TEXT("下回合装备"));}),
        TAttribute<FText>::CreateLambda([this,Receipt119]{
            const auto E=Receipt119();
            if(Match().Complete())return CX(TEXT("对局结束"));
            if(E.bCarriesRifle)return CX(TEXT("保留步枪"));
            const int Missing=FCrossRound::RiflePrice-E.Closing;
            const FString Availability=Missing>0?FString::Printf(TEXT("步枪差 %d"),Missing):FString(TEXT("可购步枪"));
            return CX(FString(E.bHadRifle?TEXT("步枪丢失 · 手枪开局"):TEXT("手枪开局"))+TEXT("\n")+Availability);
        }),Chalk,false)]]]
  +SVerticalBox::Slot().AutoHeight()[SNew(SHorizontalBox)
    +SHorizontalBox::Slot().FillWidth(1).Padding(0,0,16,0)
     [SNew(SVerticalBox)
      +SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Font(Font(16)).ColorAndOpacity(Chalk).AutoWrapText(true).Text_Lambda([this]{
          return ShotsFired ? CX(FString::Printf(TEXT("枪械命中  %d / %d 发      有效伤害  %d      击败  %d"), ShotsHit,ShotsFired,FMath::RoundToInt(GunDamage),GunEliminations))
                            : CX(TEXT("本回合未开枪"));
      })]
      +SVerticalBox::Slot().AutoHeight()[SNew(SBox).Padding(0,7,0,0)
          .Visibility_Lambda([Receipt119]{return Receipt119().ArmorSpent?EVisibility::HitTestInvisible:EVisibility::Collapsed;})
          [SNew(STextBlock).Font(Font(15)).ColorAndOpacity(Fog).AutoWrapText(true)
            .Text_Lambda([Receipt119]{return CX(ArmorReceipt(Receipt119()));})]]]
    +SHorizontalBox::Slot().AutoWidth()[SNew(STextBlock).Font(Font(15)).ColorAndOpacity(Fog)
      .Justification(ETextJustify::Right).Text_Lambda([this]{return RoundStrip();})]]
  +SVerticalBox::Slot().FillHeight(1)[SNullWidget::NullWidget]
  +SVerticalBox::Slot().AutoHeight().Padding(0,20,0,0)[SNew(STextBlock).Font(Font(16)).ColorAndOpacity(Chalk).Text_Lambda([this]{
    const FString Status = bRecapHold?FString(TEXT("已停留 · 按 Enter 继续")):FString::Printf(TEXT("%d 秒后%s"),FMath::CeilToInt(Match().Left(Now())),Match().Complete()?TEXT("查看最终比分"):TEXT("进入下一回合"));
    const TCHAR* Stake = CrosslineRecapPolicy::NextRoundStake(Match());
    return CX(*Stake ? FString::Printf(TEXT("下回合：%s   /   %s"), Stake, *Status) : Status);
  })]
  +SVerticalBox::Slot().AutoHeight().Padding(0,9,0,0)
    [SNew(SBox).HeightOverride(4)
     [SNew(SProgressBar).BackgroundImage(&RecapTrack119).FillImage(White()).FillColorAndOpacity(Button)
      .Visibility_Lambda([this]{return bRecapHold?EVisibility::Hidden:EVisibility::HitTestInvisible;})
      .Percent_Lambda([this]{
          return TOptional<float>(static_cast<float>(FMath::Clamp(Match().Left(Now())/FCrossRound::RecapSeconds,0.,1.)));
      })]]
  +SVerticalBox::Slot().AutoHeight().Padding(0,14,0,0)[SNew(SHorizontalBox)
    +SHorizontalBox::Slot().FillWidth(1)
     [SNew(SButton).ButtonStyle(CXButtonStyle()).IsFocusable(false).ButtonColorAndOpacity(Button)
       .HAlign(HAlign_Center).VAlign(VAlign_Center).ContentPadding(FMargin(22,12)).OnClicked(Next)
       [SNew(STextBlock).Font(Font(18,true)).ColorAndOpacity(Coal).Text_Lambda([this]{return CX(Match().Complete()?TEXT("查看最终比分   /   Enter"):TEXT("进入下一回合   /   Enter"));})]]
    +SHorizontalBox::Slot().AutoWidth().Padding(12,0,0,0)
     [SNew(SButton).ButtonStyle(CXButtonStyle()).IsFocusable(false).IsEnabled_Lambda([this]{return !bRecapHold;})
       .HAlign(HAlign_Center).VAlign(VAlign_Center).ButtonColorAndOpacity(Secondary).ContentPadding(FMargin(34,12))
       .OnClicked_Lambda([this]{HoldRecap();return FReply::Handled();})
       [SNew(STextBlock).Font(Font(17,true)).ColorAndOpacity(Chalk).Text_Lambda([this]{return CX(bRecapHold?TEXT("已停留"):TEXT("停留查看   /   H"));})]]]]
 ,900,556,true)]];
