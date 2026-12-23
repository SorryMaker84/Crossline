    auto Quit=FOnClicked::CreateLambda([this]{RequestMenuQuit();return FReply::Handled();});
    auto GoMenu=FOnClicked::CreateLambda([this]{BackToMenu();return FReply::Handled();});
    auto LookControls=[this,Secondary]()->TSharedRef<SWidget>
    {
        const auto StepButton=[this,Secondary](int32 Direction)
        {
            const bool Increase=Direction>0;
            return SNew(SBox).WidthOverride(46).MinDesiredHeight(32)
                [SNew(SButton).ButtonStyle(CXButtonStyle()).IsFocusable(false).HAlign(HAlign_Center).VAlign(VAlign_Center)
                 .ContentPadding(FMargin(6,2)).ButtonColorAndOpacity(Secondary)
                 .ToolTipText(CX(Increase?TEXT("\u63d0\u9ad8\u7075\u654f\u5ea6 0.05"):TEXT("\u964d\u4f4e\u7075\u654f\u5ea6 0.05")))
                 .OnClicked_Lambda([this,Direction]{AdjustPausedLook(Direction);return FReply::Handled();})
                 [SNew(STextBlock).Text(CX(Increase?TEXT("+"):TEXT("\u2212")))
                  .Font(FCoreStyle::GetDefaultFontStyle("Bold",24)).ColorAndOpacity(Chalk)]];
        };
        return SNew(SVerticalBox)
            +SVerticalBox::Slot().AutoHeight()
             [SNew(SHorizontalBox)
               +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Line(TEXT("鼠标灵敏度"),15,Chalk,true)]
               +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,10,0)
                [SNew(STextBlock).Font(Font(15,true)).ColorAndOpacity(Moss).Text_Lambda([this]{
                 return CX(FString::Printf(TEXT("%.2f×"),CrossSensitivity));})]
               +SHorizontalBox::Slot().AutoWidth()
                 [SNew(SButton).ButtonStyle(CXButtonStyle()).IsFocusable(false).ContentPadding(FMargin(8,3)).ButtonColorAndOpacity(Secondary)
                  .OnClicked_Lambda([this]{ResetCrossLookFromUI();return FReply::Handled();})[Line(TEXT("重置 / Home"),12,Chalk)]]]
            +SVerticalBox::Slot().AutoHeight().Padding(0,5,0,0)
             [SNew(SHorizontalBox)
                +SHorizontalBox::Slot().AutoWidth()[StepButton(-1)]
                +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).Padding(8,0)
                 [SNew(SSlider).IsFocusable(false).SliderBarColor(Edge).SliderHandleColor(Moss)
                     .Value_Lambda([this]{return FMath::Clamp((CrossSensitivity-CrossLookMin)/(CrossLookMax-CrossLookMin),0.f,1.f);})
                     .OnMouseCaptureEnd_Lambda([this]{CommitCrossLook();})
                     .OnValueChanged_Lambda([this](float S){PreviewCrossLook(FMath::Lerp(CrossLookMin,CrossLookMax,S));})]
                +SHorizontalBox::Slot().AutoWidth()[StepButton(+1)]]
            +SVerticalBox::Slot().AutoHeight().Padding(0,8,0,0)
             [SNew(SBox).MinDesiredHeight(36)
              [SNew(SButton).ButtonStyle(CXButtonStyle()).IsFocusable(false).HAlign(HAlign_Fill).VAlign(VAlign_Center)
               .ContentPadding(FMargin(10,5)).ButtonColorAndOpacity(Secondary)
               .ToolTipText(CX(TEXT("\u5f00\u542f\u540e\u7528\u6697\u7070\u53e0\u5c42\u4ee3\u66ff\u9ad8\u4eae\u767d\u5c4f\uff0c\u4e0d\u6539\u53d8\u6e38\u620f\u6548\u679c\u7684\u6301\u7eed\u65f6\u95f4\u3002")))
               .OnClicked_Lambda([this]{ToggleDimFlash242();return FReply::Handled();})
               [SNew(SHorizontalBox)
                +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
                 [Line(TEXT("\u4f4e\u4eae\u95ea\u5c4f"),16,Chalk,true)]
                +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
                 [SNew(STextBlock).Font(Font(15,true))
                  .ColorAndOpacity_Lambda([this]{return FSlateColor(bDimFlash242?Moss:Fog);})
                  .Text_Lambda([this]{return CX(bDimFlash242?TEXT("\u5df2\u5f00\u542f  /  L"):TEXT("\u5df2\u5173\u95ed  /  L"));})]]]]
            +SVerticalBox::Slot().AutoHeight()
             [SNew(SBox).Visibility_Lambda([this]{return bDimFlashSaveFailed242?EVisibility::Visible:EVisibility::Collapsed;})
              [SNew(SButton).ButtonStyle(CXButtonStyle()).IsFocusable(false).ContentPadding(FMargin(5,2)).ButtonColorAndOpacity(Secondary)
               .OnClicked_Lambda([this]{RetryCrossLookFromUI();return FReply::Handled();})
               [Line(TEXT("\u95ea\u5c4f\u8bbe\u7f6e\u672a\u4fdd\u5b58 / R \u91cd\u8bd5"),12,Caution)]]]
            +SVerticalBox::Slot().AutoHeight().Padding(0,3,0,0)
             [SNew(SOverlay)
              +SOverlay::Slot()[SNew(SBox).Visibility_Lambda([this]{return bCrossLookSaveFailed?EVisibility::Collapsed:EVisibility::HitTestInvisible;})[Line(TEXT("← / → 每次 0.05×    ·    范围 0.20–3.00×"),12,Fog)]]
              +SOverlay::Slot()[SNew(SHorizontalBox).Visibility_Lambda([this]{return bCrossLookSaveFailed?EVisibility::Visible:EVisibility::Collapsed;})
                +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Line(TEXT("本次已生效，未能保存"),13,Caution,true)]
                +SHorizontalBox::Slot().AutoWidth().Padding(8,0,0,0)[SNew(SButton).ButtonStyle(CXButtonStyle()).IsFocusable(false).ContentPadding(FMargin(6,2))
                  .OnClicked_Lambda([this]{
                    RetryCrossLookFromUI();
                    return FReply::Handled();
                  })[Line(TEXT("重试保存 / R"),12,Chalk)]]]];
    };
#include "CrosslineMenuBriefingStage.inl"
    using EQualityChoice=CrosslineQuality::EPreset;
    const TWeakObjectPtr<UCrosslineSoundOutput> Output=GetWorld()->GetSubsystem<UCrosslineSoundOutput>();
    const auto QualityResult=MakeShared<TOptional<bool>>();
    const auto QualityCard=[this,QualityResult,Secondary](EQualityChoice Choice)->TSharedRef<SWidget>
    {
        const bool bFast=Choice==EQualityChoice::Smooth;
        const auto Selected=[Choice]{return CrosslineQuality::Current()==Choice;};
        return SNew(SButton).ButtonStyle(CXButtonStyle()).IsFocusable(false)
            .HAlign(HAlign_Fill).ContentPadding(FMargin(16,11))
            .ButtonColorAndOpacity_Lambda([Selected,Secondary]{
                return FSlateColor(Selected()?FLinearColor(.042f,.124f,.128f):Secondary);})
            .OnClicked_Lambda([this,QualityResult,Choice]{
                if(IsMenuLookSettingsOpen()) *QualityResult=CrosslineQuality::Apply(*this,Choice);
                return FReply::Handled();})
            [SNew(SVerticalBox)
             +SVerticalBox::Slot().AutoHeight()
              [SNew(SHorizontalBox)
               +SHorizontalBox::Slot().FillWidth(1)
                [Line(bFast?TEXT("流畅"):TEXT("高画质"),18,Chalk,true)]
               +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
                [SNew(STextBlock).Font(Font(13,true)).ColorAndOpacity(Moss)
                 .Text_Lambda([Selected]{return Selected()?CX(TEXT("使用中")):FText::GetEmpty();})]]
             +SVerticalBox::Slot().AutoHeight().Padding(0,5,0,0)
              [Line(bFast?TEXT("简化阴影与反射，降低负载"):TEXT("精细阴影与反射，保留细节"),13,Chalk)]];
    };
    Root->AddSlot().Padding(20)
    [SNew(SBox).Visibility_Lambda([this]{return IsMenuLookSettingsOpen()?EVisibility::Visible:EVisibility::Collapsed;})
     [CXShell(SNew(SBorder).BorderImage(CXPanel()).BorderBackgroundColor(Carbon).Padding(32)
       [SNew(SVerticalBox)
        +SVerticalBox::Slot().AutoHeight()[CXType(TEXT("CROSSLINE   /   SETTINGS"),14,Tangerine,108)]
        +SVerticalBox::Slot().AutoHeight().Padding(0,5)[Line(TEXT("游戏设置"),32,Chalk,true)]
        +SVerticalBox::Slot().AutoHeight()[Line(TEXT("拖动滑块或按左右方向键调整灵敏度。"),15,Fog)]
        +SVerticalBox::Slot().AutoHeight().Padding(0,15,0,0)[SNew(SBox).Padding(0,0,0,17)[LookControls()]]
        +SVerticalBox::Slot().AutoHeight()[BarS(Edge)]
        +SVerticalBox::Slot().AutoHeight().Padding(0,15,0,9)
         [SNew(SHorizontalBox)
          +SHorizontalBox::Slot().FillWidth(1)[Line(TEXT("画面质量"),16,Chalk,true)]
          +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
           [SNew(STextBlock).Font(Font(13))
             .ColorAndOpacity_Lambda([QualityResult]{
                 return FSlateColor(QualityResult->Get(true)?Fog:Caution);})
             .Text_Lambda([QualityResult]{
                 if(QualityResult->IsSet())
                     return CX(QualityResult->GetValue()?TEXT("已应用并保存"):TEXT("设置受限或未保存，点击重试"));
                 return CX(CrosslineQuality::Current()==EQualityChoice::Custom?
                     TEXT("当前为自定义设置，点击切换并保存"):TEXT("点击切换并保存，分辨率不变"));})]]
        +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,21)
         [SNew(SHorizontalBox)
          +SHorizontalBox::Slot().FillWidth(1).Padding(0,0,5,0)[QualityCard(EQualityChoice::Fidelity)]
          +SHorizontalBox::Slot().FillWidth(1).Padding(5,0,0,0)[QualityCard(EQualityChoice::Smooth)]]
        +SVerticalBox::Slot().FillHeight(1)[SNullWidget::NullWidget]
        +SVerticalBox::Slot().AutoHeight()[BarS(Edge)]
        +SVerticalBox::Slot().AutoHeight().Padding(0,10,0,8)
        [SNew(SHorizontalBox)
         +SHorizontalBox::Slot().FillWidth(1)[Line(TEXT("声音输出"),16,Chalk,true)]
         +SHorizontalBox::Slot().AutoWidth()[SNew(STextBlock).Font(Font(13)).ColorAndOpacity(Fog)
           .Text_Lambda([Output]{return Output.IsValid()?Output->Message():FText::GetEmpty();})]]
        +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,18)
        [SNew(SHorizontalBox)
         +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
          [SNew(STextBlock).Font(Font(15)).ColorAndOpacity(Chalk).OverflowPolicy(ETextOverflowPolicy::Ellipsis)
           .Text_Lambda([Output]{return Output.IsValid()?Output->Label():FText::GetEmpty();})]
         +SHorizontalBox::Slot().AutoWidth().Padding(5,0)
          [SNew(SButton).IsFocusable(false).ButtonStyle(CXButtonStyle()).ButtonColorAndOpacity(Secondary).ContentPadding(FMargin(12,6))
           .IsEnabled_Lambda([Output]{return Output.IsValid() && Output->CanCycle();})
           .OnClicked_Lambda([Output]{if(Output.IsValid())Output->Next();return FReply::Handled();})[Line(TEXT("切换设备"),14,Chalk,true)]]
         +SHorizontalBox::Slot().AutoWidth()
          [SNew(SButton).IsFocusable(false).ButtonStyle(CXButtonStyle()).ButtonColorAndOpacity(Secondary).ContentPadding(FMargin(12,6))
           .IsEnabled_Lambda([Output]{return Output.IsValid() && Output->Ready();})
           .OnClicked_Lambda([Output]{if(Output.IsValid())Output->Preview();return FReply::Handled();})[Line(TEXT("试听"),14,Moss,true)]]]
        +SVerticalBox::Slot().AutoHeight()[CXAction(TEXT("返回主菜单    /    Esc 或 Enter"),Button,
          FOnClicked::CreateLambda([this]{CloseMenuLookSettings();return FReply::Handled();}))]]
       ,624,656,true)]];
    auto Card=[this](bool Rifle)->TSharedRef<SWidget>
    {
        auto Chosen=[this,Rifle]{return Wallet().bRifle==Rifle;};
        auto Available=[this,Rifle]{return !Rifle || Wallet().CanBuyRifle();};
        auto Tint=[Chosen,Available]{return Chosen()?Caution:Available()?Chalk:Fog;};
        return SNew(SButton).ButtonStyle(CXButtonStyle()).IsFocusable(false).ButtonColorAndOpacity_Lambda([Chosen,Available]{
          return FSlateColor(Chosen()?FLinearColor(.091f,.047f,.042f):Available()?FLinearColor(.028f,.053f,.092f):FLinearColor(.017f,.026f,.042f));})
          .HAlign(HAlign_Fill).ContentPadding(FMargin(24,18))
          .OnClicked_Lambda([this,Rifle]{if(Rifle)BuyRifle();else BuyPistol();return FReply::Handled();})
          [SNew(SVerticalBox)
            +SVerticalBox::Slot().AutoHeight()
             [SNew(SHorizontalBox)
               +SHorizontalBox::Slot().FillWidth(1)[Line(Rifle?TEXT("[1]  步枪"):TEXT("[2]  手枪"),24,Chalk,true)]
               +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
                 [SNew(STextBlock).Font(Font(17,true)).ColorAndOpacity_Lambda([Tint]{return FSlateColor(Tint());}).Text_Lambda([this,Chosen,Available]{
                   if(!Available())return CX(FString::Printf(TEXT("还差 %d"),FCrossRound::RiflePrice-Wallet().Credits));
                   return CX(Chosen()?TEXT("出场首持"):TEXT("可选择"));})]]
            +SVerticalBox::Slot().AutoHeight().Padding(0,4)
             [SNew(SBox).HeightOverride(126)[SNew(SCrosslineGraphic).Kind(Rifle?EGraphic::Rifle:EGraphic::Sidearm).Tone_Lambda(Tint)]]
            +SVerticalBox::Slot().AutoHeight().Padding(0,4)
             [SNew(STextBlock).Font(Font(18,true)).ColorAndOpacity(Chalk).Text_Lambda([this,Rifle]{
               if(Rifle) return Wallet().bOwnsRifle?CX(TEXT("已拥有 · 免费切换")):CX(FString::Printf(TEXT("购买 %d"),FCrossRound::RiflePrice));
               if(Wallet().bPurchasedThisFreeze && Wallet().bRifle)return CX(FString::Printf(TEXT("退回新购步枪 +%d"),FCrossRound::RiflePrice));
               return CX(Wallet().bOwnsRifle?TEXT("免费 · 保留已拥有步枪"):TEXT("免费 · 默认配发"));
             })]];
    };
    Root->AddSlot().Padding(22)
    [SNew(SBox).Visibility_Lambda([Present]{return Present(ECrossPhase::Buy);})
     [CXShell(SNew(SVerticalBox)
       +SVerticalBox::Slot().AutoHeight()[CXType(IsSaffron()?TEXT("SAFFRON    /    LOADOUT"):TEXT("TRANSFER 07    /    LOADOUT"),15,Tangerine,112)]
       +SVerticalBox::Slot().AutoHeight().Padding(0,6,0,8)
        [SNew(SHorizontalBox)
         +SHorizontalBox::Slot().FillWidth(1)[Line(TEXT("补给部署"),38,Chalk,true)]
         +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
           [SNew(STextBlock).Font(Font(26,true)).ColorAndOpacity(Chalk).Text_Lambda([this]{return CX(FString::Printf(TEXT("余额  %d"),Wallet().Credits));})]]
       +SVerticalBox::Slot().AutoHeight().Padding(0,2,0,10)
        [SNew(SHorizontalBox)
          +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
           [SNew(STextBlock).Font(Font(18)).ColorAndOpacity(Fog).Text_Lambda([this]{return CX(FString::Printf(TEXT("回合 %02d    /    %d 秒后进入对局"),Match().Round,FMath::CeilToInt(Match().Left(Now()))));})]
          +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
           [Line(TEXT("1 / 2 选枪    ·    7 买护甲    ·    Esc 暂停"),16,Fog)]]
       +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,9)
        [SNew(SBox).Visibility_Lambda([this]{return Match().Round==1?EVisibility::HitTestInvisible:EVisibility::Collapsed;})[Line(TEXT("进攻方  /  全灭守方，或在 A 或 B 点安放装置并守到引爆"),17,Signal)]]

       +SVerticalBox::Slot().AutoHeight()[BarS(Edge)]
       +SVerticalBox::Slot().AutoHeight().Padding(0,14,0,0)
        [SNew(SHorizontalBox)
         +SHorizontalBox::Slot().FillWidth(1).Padding(0,0,7,0)[Card(true)]
         +SHorizontalBox::Slot().FillWidth(1).Padding(7,0,0,0)[Card(false)]]
       +SVerticalBox::Slot().AutoHeight().Padding(0,14,0,0)
        [SNew(SButton).ButtonStyle(CXButtonStyle()).IsFocusable(false).ButtonColorAndOpacity(Secondary).ContentPadding(FMargin(22,16))
         .OnClicked_Lambda([this]{BuyArmor();return FReply::Handled();})
         [SNew(STextBlock).Font(Font(17,true)).ColorAndOpacity(Chalk).Text_Lambda([this]{
             const auto& A=Match().ArmorOffer;
             const FString Price=Wallet().HasArmorReceipt(Match().Round)?FString(TEXT("已装备")):FString::Printf(TEXT("购买 %d"),A.Price);
             return CX(FString::Printf(TEXT("[7]  护甲   %s    ·    %d 点，每次吸收 %d%% 伤害    ·    仅本回合"),
                 *Price,A.Capacity,A.AbsorptionPercent));})]]
       +SVerticalBox::Slot().AutoHeight().Padding(1,11,0,0)
        [Line(TEXT("每回合各 1 份    ·    [4] 闪光弹    [5] 冲击雷    [6] 燃烧区    [8] 雾幕  /  遮挡视线，无伤害"),15,Fog)]
       +SVerticalBox::Slot().AutoHeight().Padding(1,9,0,7)
        [SNew(STextBlock).Font(Font(17,true)).ColorAndOpacity_Lambda([this]{return FSlateColor(
            Wallet().LastPurchase==ECrossPurchase::Insufficient || Wallet().LastPurchase==ECrossPurchase::ArmorInsufficient?Caution:Chalk);})
         .Text_Lambda([this]{if(Wallet().LastPurchase==ECrossPurchase::Insufficient)
             return CX(FString::Printf(TEXT("还差 %d，当前装备和资金不变。"),FCrossRound::RiflePrice-Wallet().Credits));
           if(Wallet().LastPurchase==ECrossPurchase::ArmorInsufficient)return CX(FString::Printf(TEXT("购买护甲还差 %d。"),Match().ArmorOffer.Price-Wallet().Credits));
           if(Wallet().LastPurchase==ECrossPurchase::ArmorEquipped)return CX(FString::Printf(TEXT("护甲已装备，已扣除 %d。"),Match().ArmorOffer.Price));
           if(Wallet().LastPurchase==ECrossPurchase::Refunded)return CX(TEXT("本回合购入的步枪已退回，余额已更新。"));
           if(Wallet().LastPurchase==ECrossPurchase::Stowed)return CX(TEXT("已切到手枪；保留带入本回合的步枪。"));
           if(Wallet().LastPurchase==ECrossPurchase::Equipped)return CX(FString::Printf(TEXT("购买成功，已扣除 %d。"),FCrossRound::RiflePrice));
           if(Wallet().LastPurchase==ECrossPurchase::AlreadySelected)return CX(TEXT("已选中，未重复扣费。"));
           if(Wallet().LastPurchase==ECrossPurchase::Reequipped)return CX(TEXT("已切回装备，无需重复支付。"));
           return CX(Wallet().bRifle?TEXT("当前出场装备：步枪"):TEXT("当前出场装备：手枪"));})]
       +SVerticalBox::Slot().FillHeight(1)[SNullWidget::NullWidget]
       +SVerticalBox::Slot().AutoHeight()[CXAction(TEXT("结束部署    /    Enter"),Button,Next)]
       ,1040,630,true)]];

    {
#include "CrosslineRoundRecap.inl"
    }
    // The Slate parent holds the SObjectWidget returned by TakeWidget for the life of this overlay.
    auto* LedgerPC=GetWorld()->GetFirstPlayerController();
    auto* LedgerPanel=LedgerPC ? CreateWidget<UCrosslineLedgerWidget>(LedgerPC,UCrosslineLedgerWidget::StaticClass()) : nullptr;
    if (LedgerPanel) LedgerPanel->UseFont(OverlayFont);
    const TSharedRef<SWidget> LedgerContent=LedgerPanel ? LedgerPanel->TakeWidget() : SNullWidget::NullWidget;
    auto Result=[this]{return !bPaused && Match().Phase==ECrossPhase::Match?EVisibility::Visible:EVisibility::Collapsed;};
    Root->AddSlot().Padding(20)
    [SNew(SBox).Visibility_Lambda(Result)
     [CXShell(SNew(SBorder).BorderImage(CXPanel()).BorderBackgroundColor(Carbon).Padding(FMargin(32,26))
       [SNew(SVerticalBox)
         +SVerticalBox::Slot().AutoHeight()
          [SNew(STextBlock).Font(Font(16,true)).ColorAndOpacity(Tangerine).Text_Lambda([this]{return CX(Match().Phase==ECrossPhase::Match?TEXT("最终战报  /  MATCH"):TEXT("回合战报  /  ROUND"));})]
         +SVerticalBox::Slot().AutoHeight().Padding(0,5)
          [SNew(STextBlock).Font(Font(38,true)).ColorAndOpacity(Chalk).Text_Lambda([this]{return Headline();})]
         +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,4)[SNew(STextBlock).Font(Font(15,true)).ColorAndOpacity(Moss)
            .Text_Lambda([this]{return Career?CX(Career->Report()):FText::GetEmpty();})]
         +SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Font(Font(16)).ColorAndOpacity(Chalk).Text_Lambda([this]{return DetailLabel();})]
         +SVerticalBox::Slot().AutoHeight().Padding(0,9)[BarS(Edge)]
         +SVerticalBox::Slot().AutoHeight()
          [SNew(STextBlock).Font(Font(22,true)).ColorAndOpacity(Signal).Text_Lambda([this]{if(Match().Phase==ECrossPhase::Match)return CX(FString::Printf(TEXT("最终比分    %d : %d    /    共 %d 回合"),Match().Wins,Match().Losses,Match().Round));return CX(FString::Printf(TEXT("我方    %d   :   %d    对手"),Match().Wins,Match().Losses));})]
         +SVerticalBox::Slot().AutoHeight().Padding(0,4)
          [SNew(STextBlock).Visibility_Lambda([this,bHasPanel=LedgerPanel!=nullptr]{
              return bHasPanel && Match().Phase==ECrossPhase::Match?EVisibility::Collapsed:EVisibility::Visible;
          }).Font(Font(15,true)).ColorAndOpacity(Chalk).Text_Lambda([this]{return RoundStrip();})]
         +SVerticalBox::Slot().AutoHeight().Padding(0,15,0,22)
          [SNew(SBorder).BorderImage(White()).BorderBackgroundColor(Coal).Padding(FMargin(18,16))
            .Visibility_Lambda([Present]{return Present(ECrossPhase::Match);})[LedgerContent]]
         +SVerticalBox::Slot().FillHeight(1)[SNullWidget::NullWidget]
         +SVerticalBox::Slot().AutoHeight()
          [SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(1)
             [SNew(SButton).ButtonStyle(CXButtonStyle()).IsFocusable(false).ButtonColorAndOpacity(Button).HAlign(HAlign_Center).ContentPadding(FMargin(16,13)).OnClicked(Next)
               [SNew(STextBlock).Font(Font(18,true)).ColorAndOpacity(Coal).Text_Lambda([this]{return CX(Match().Phase==ECrossPhase::Match?TEXT("再来一场  /  Enter"):Match().Complete()?TEXT("最终比分  /  Enter"):TEXT("下一回合  /  Enter"));})]]
            +SHorizontalBox::Slot().AutoWidth().Padding(7,0,0,0)
             [SNew(SBox).Visibility_Lambda([Present]{return Present(ECrossPhase::Recap);})
              [SNew(SButton).ButtonStyle(CXButtonStyle()).IsFocusable(false).IsEnabled_Lambda([this]{return !bRecapHold;})
                .ButtonColorAndOpacity(Secondary).ContentPadding(FMargin(12,8)).OnClicked_Lambda([this]{
                    HoldRecap();
                    return FReply::Handled();
                })[SNew(STextBlock).Font(Font(16,true)).Text_Lambda([this]{return CX(bRecapHold?TEXT("已停留"):TEXT("停留查看 / H"));})]]]
            +SHorizontalBox::Slot().AutoWidth().Padding(7,0,0,0)
             [SNew(SBox).Visibility_Lambda([Present]{return Present(ECrossPhase::Match);})[CXAction(TEXT("返回主界面  /  Esc"),Secondary,GoMenu)]]]]
      ,900,612,true)]];
    Root->AddSlot().Padding(20)
    [SNew(SBox).Visibility_Lambda([this]{return bPaused?EVisibility::Visible:EVisibility::Collapsed;})
     [CXShell(SNew(SBorder).BorderImage(CXPanel()).BorderBackgroundColor(Carbon).Padding(32)
      [SNew(SVerticalBox)
         +SVerticalBox::Slot().AutoHeight()[CXType(TEXT("CROSSLINE   /   PAUSE"),14,Tangerine,108)]
         +SVerticalBox::Slot().AutoHeight().Padding(0,5)[SNew(STextBlock).Font(Font(32,true)).ColorAndOpacity(Chalk).Text_Lambda([this]{return Headline();})]
         +SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).AutoWrapText(true).Font(Font(15)).ColorAndOpacity(Fog).Text_Lambda([this]{return DetailLabel();})]
         +SVerticalBox::Slot().AutoHeight().Padding(0,15,0,0)
          [SNew(SBox).Visibility_Lambda([this]{return bConfirmAbandon?EVisibility::Collapsed:EVisibility::Visible;})
           [SNew(SBox).Padding(0,0,0,17)[LookControls()]]]
         +SVerticalBox::Slot().FillHeight(1)[SNullWidget::NullWidget]
         +SVerticalBox::Slot().AutoHeight()[SNew(SButton).ButtonStyle(CXButtonStyle()).IsFocusable(false).ButtonColorAndOpacity(Button).HAlign(HAlign_Center).ContentPadding(FMargin(16,13)).OnClicked(Next)
           [SNew(STextBlock).Font(Font(18,true)).ColorAndOpacity(Coal)
            .Text_Lambda([this]{return CX(bConfirmAbandon?TEXT("取消  /  Esc 或 Enter"):TEXT("继续游戏  /  Esc 或 Enter"));})]]
         +SVerticalBox::Slot().AutoHeight().Padding(0,8,0,0)
           [SNew(SButton).ButtonStyle(CXButtonStyle()).IsFocusable(false).ContentPadding(FMargin(14,8))
             .ButtonColorAndOpacity_Lambda([this,Secondary,Danger]{return FSlateColor(bConfirmAbandon?Danger:Secondary);})
             .OnClicked_Lambda([this]{RequestAbandon();return FReply::Handled();})
             [SNew(STextBlock).Font(Font(16)).Text_Lambda([this]{return CX(bConfirmAbandon?TEXT("确认离开本场  /  Y"):TEXT("返回主界面  /  Del"));})]]]
      ,566,430,true)]];
