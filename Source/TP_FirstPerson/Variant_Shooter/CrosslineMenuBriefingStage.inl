    // Movement hints and map remain visible without putting a dialog over the terminal.
    auto DifficultyButton=[this,Secondary](bool bPractice)->TSharedRef<SWidget>
    {
        return SNew(SBox).WidthOverride(179).HeightOverride(48)
         [SNew(SButton).IsFocusable(false).ButtonStyle(CXButtonStyle()).ContentPadding(0)
            .HAlign(HAlign_Center).VAlign(VAlign_Center)
            .ButtonColorAndOpacity_Lambda([this,bPractice,Secondary]{
                return FSlateColor(IsPracticeDifficulty()==bPractice?Chalk:Secondary.CopyWithNewOpacity(.88f));
            })
            .OnClicked_Lambda([this,bPractice]{SetPracticeDifficulty(bPractice);return FReply::Handled();})
            [SNew(STextBlock).Font(Font(18,true)).Text(CX(bPractice?TEXT("练习"):TEXT("标准")))
                .ColorAndOpacity_Lambda([this,bPractice]{return FSlateColor(IsPracticeDifficulty()==bPractice?Coal:Chalk);})]];
    };
    auto FrontAction=[Button,Secondary](const TCHAR* Caption,const TCHAR* Key,FOnClicked Action,bool bMain=false)->TSharedRef<SWidget>
    {
        const FLinearColor Ink=bMain?Coal:Chalk;
        static const FSlateRoundedBoxBrush KeyPlate(FLinearColor::White,4.f);
        return SNew(SBox).HeightOverride(bMain?86.f:68.f)
         [SNew(SButton).IsFocusable(false).ButtonStyle(CXButtonStyle()).ContentPadding(FMargin(28,0))
            .HAlign(HAlign_Fill).VAlign(VAlign_Center).OnClicked(MoveTemp(Action))
            .ButtonColorAndOpacity(bMain?Button:Secondary.CopyWithNewOpacity(.64f))
            [SNew(SHorizontalBox)
             +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
              [Line(Caption,bMain?26:21,Ink,true)]
             +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
              [SNew(SBorder).BorderImage(&KeyPlate).BorderBackgroundColor(Ink.CopyWithNewOpacity(bMain?.14f:.1f))
                .Padding(FMargin(13,5))[CXType(Key,15,Ink,24)]]]];
    };
    const auto StartAction=FrontAction(TEXT("开始对局"),TEXT("Enter"),Next,true);
    const auto SettingsAction=FrontAction(TEXT("游戏设置"),TEXT("I"),FOnClicked::CreateLambda([this]{
        OpenMenuLookSettings();return FReply::Handled();
    }));
    const auto ExitAction=FrontAction(TEXT("退出游戏"),TEXT("Ctrl + Q"),Quit);
    const bool bSun=IsSaffron();
    const auto ChooseArena=[this,bSun,Secondary,Button](bool bDesert)->TSharedRef<SWidget>
    {
        const bool bCurrent=bDesert==bSun;
        return SNew(SBox).WidthOverride(179).HeightOverride(48)
         [SNew(SButton).IsFocusable(false).ButtonStyle(CXButtonStyle()).ContentPadding(0)
          .HAlign(HAlign_Center).VAlign(VAlign_Center)
          .ButtonColorAndOpacity(bCurrent?Button:Secondary.CopyWithNewOpacity(.87f))
          .OnClicked_Lambda([this,bCurrent]{if(!bCurrent)ChangeArena();return FReply::Handled();})
          [Line(bDesert?TEXT("赤砂集市"):TEXT("07 号转运站"),19,bCurrent?Coal:Chalk,true)]];
    };
    auto FormatButton=[this,Secondary](bool bShort)->TSharedRef<SWidget>
    {
        return SNew(SBox).WidthOverride(179).HeightOverride(48)
         [SNew(SButton).IsFocusable(false).ButtonStyle(CXButtonStyle()).ContentPadding(0)
            .HAlign(HAlign_Center).VAlign(VAlign_Center)
            .ButtonColorAndOpacity_Lambda([this,bShort,Secondary]{
                return FSlateColor(bQuickMatch==bShort?Chalk:Secondary.CopyWithNewOpacity(.88f));})
            .OnClicked_Lambda([this,bShort]{SelectFormat(bShort);return FReply::Handled();})
            [SNew(STextBlock).Font(Font(16,true)).Text(CX(bShort?TEXT("速赛  三局两胜"):TEXT("经典  七局四胜")))
             .ColorAndOpacity_Lambda([this,bShort]{return FSlateColor(bQuickMatch==bShort?Coal:Chalk);})]];
    };
    const auto FrontMenu=SNew(SBox).WidthOverride(542)
     [SNew(SVerticalBox)
      +SVerticalBox::Slot().AutoHeight()
       [SNew(SHorizontalBox)
        +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(SCrosslineMark)]
        +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(14,0,0,0)
         [CXType(TEXT("CROSSLINE"),73,Chalk,-32,"BoldItalic")]]
      +SVerticalBox::Slot().AutoHeight().Padding(4,8,0,0)
       [SNew(SHorizontalBox)
        +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Line(TEXT("爆破模式"),27,Chalk,true)]
        +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(22,2,0,0)
         [SNew(STextBlock).Font(Font(18)).ColorAndOpacity(Fog).Text_Lambda([this]{return CX(bQuickMatch?TEXT("单人离线    /    先赢 2 回合"):TEXT("单人离线    /    先赢 4 回合"));})]]
      +SVerticalBox::Slot().AutoHeight().Padding(4,24,0,0)
       [Line(TEXT("消灭全部守方，或守住装置直到引爆。"),19,Chalk)]
      +SVerticalBox::Slot().AutoHeight().Padding(4,3,0,0)
       [Line(TEXT("在 A 或 B 点按住 E 安放装置。"),18,Fog)]
      +SVerticalBox::Slot().AutoHeight().Padding(3,33,0,0)
       [SNew(SHorizontalBox)
        +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Line(TEXT("切换地图   M"),18,Fog)]
        +SHorizontalBox::Slot().AutoWidth()[ChooseArena(false)]
        +SHorizontalBox::Slot().AutoWidth().Padding(8,0,0,0)[ChooseArena(true)]]
      +SVerticalBox::Slot().AutoHeight().Padding(3,10,0,0)
       [SNew(SHorizontalBox)
        +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Line(TEXT("比赛赛制"),18,Fog)]
        +SHorizontalBox::Slot().AutoWidth()[FormatButton(false)]
        +SHorizontalBox::Slot().AutoWidth().Padding(8,0,0,0)[FormatButton(true)]]
      +SVerticalBox::Slot().AutoHeight().Padding(3,10,0,18)
       [SNew(SHorizontalBox)
        +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Line(TEXT("守方强度"),18,Fog)]
        +SHorizontalBox::Slot().AutoWidth()[DifficultyButton(false)]
        +SHorizontalBox::Slot().AutoWidth().Padding(8,0,0,0)[DifficultyButton(true)]]
      +SVerticalBox::Slot().AutoHeight()[StartAction]
      +SVerticalBox::Slot().AutoHeight().Padding(0,12,0,0)[SettingsAction]
      +SVerticalBox::Slot().AutoHeight().Padding(0,10,0,0)[ExitAction]
      +SVerticalBox::Slot().AutoHeight().Padding(0,12,0,0)
       [SNew(STextBlock).Font(Font(16)).ColorAndOpacity(Caution)
         .Visibility_Lambda([this]{return bCrossLookSaveFailed||bDimFlashSaveFailed242?EVisibility::Visible:EVisibility::Collapsed;})
         .Text_Lambda([this]{return CX(bDimFlashSaveFailed242?(bCrossLookSaveFailed?TEXT("更改未保存"):TEXT("低亮闪光未保存")):TEXT("灵敏度未保存"));})]];
    const auto AreaKey=[](const TCHAR* Key,const TCHAR* Name,FLinearColor Color){
        return SNew(SHorizontalBox)
         +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
          [SNew(SBox).WidthOverride(35)[CXType(Key,20,Color)]]
         +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Line(Name,17,Chalk)];
    };
    const auto BadgeRow=[this](int32 I)
    {
        auto Hue=[this,I] {return FSlateColor(Career->Card(I).bEarned?Moss:Fog);};
        return SNew(SHorizontalBox)
          +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
            [SNew(SBox).WidthOverride(113)[SNew(STextBlock).Font(Font(17,true)).ColorAndOpacity_Lambda(Hue)
                .Text_Lambda([this,I]{return CX(Career->Card(I).Title);})]]
          +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
            [SNew(STextBlock).Font(Font(15)).ColorAndOpacity(Chalk)
                .Text_Lambda([this,I]{return CX(Career->Card(I).Hint);})]
          +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
            [SNew(STextBlock).Font(Font(16,true)).ColorAndOpacity_Lambda(Hue)
                .Text_Lambda([this,I]{const auto& C=Career->Card(I);
                    return CX(C.bEarned?FString(TEXT("达成")):FString::Printf(TEXT("%d / %d"),C.Count,C.Goal));})];
    };
    const auto Medals=SNew(SBorder).Padding(FMargin(23,18)).BorderImage(CXPanel()).BorderBackgroundColor(Coal.CopyWithNewOpacity(.94f))
     [SNew(SVerticalBox)
       +SVerticalBox::Slot().AutoHeight()[SNew(SHorizontalBox)
        +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Line(TEXT("赛场勋章"),19,Chalk,true)]
        +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
         [SNew(STextBlock).Font(Font(16)).ColorAndOpacity(Caution).Text_Lambda([this]{return CX(Career->Summary());})]]
       +SVerticalBox::Slot().AutoHeight().Padding(0,8,0,9)[BarS(Chalk.CopyWithNewOpacity(.15f))]
       +SVerticalBox::Slot().AutoHeight()
        [SNew(SVerticalBox).Visibility_Lambda([this]{return Career->IsReady()?EVisibility::HitTestInvisible:EVisibility::Collapsed;})
         +SVerticalBox::Slot().AutoHeight()[BadgeRow(0)]
         +SVerticalBox::Slot().AutoHeight().Padding(0,7)[BadgeRow(1)]
         +SVerticalBox::Slot().AutoHeight()[BadgeRow(2)]]
       +SVerticalBox::Slot().AutoHeight().Padding(0,10,0,0)[Line(TEXT("按地图、赛制与守方强度分别记录"),14,Fog)]];
    const auto FrontMap=SNew(SBorder).Padding(FMargin(21,15,24,21)).BorderImage(CXPanel()).BorderBackgroundColor(Coal.CopyWithNewOpacity(.83f))
     [SNew(SVerticalBox)
      +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,13)
       [SNew(SHorizontalBox)
        +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Line(bSun?TEXT("赤砂集市"):TEXT("07 号转运站"),21,Chalk,true)]
        +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[CXType(bSun?TEXT("SAFFRON   SQUARE"):TEXT("TRANSFER  07"),13,Fog,138)]]
      +SVerticalBox::Slot().AutoHeight()
       [SNew(SHorizontalBox)
        +SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(290).HeightOverride(210)[bSun?StaticCastSharedRef<SWidget>(SNew(SCrosslineSaffronMap)):StaticCastSharedRef<SWidget>(SNew(SCrosslineMapCard))]]
        +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(23,0,0,0)
         [SNew(SVerticalBox)
          +SVerticalBox::Slot().AutoHeight()[AreaKey(TEXT("A"),bSun?TEXT("香料街"):TEXT("集装箱区"),Moss)]
          +SVerticalBox::Slot().AutoHeight().Padding(0,25)[AreaKey(TEXT("M"),bSun?TEXT("钟楼"):TEXT("中路"),Chalk)]
          +SVerticalBox::Slot().AutoHeight()[AreaKey(TEXT("B"),bSun?TEXT("水庭"):TEXT("泵站"),Caution)]]]];
    Root->AddSlot()
    [SNew(SScaleBox).Stretch(EStretch::ScaleToFit)
       .Visibility_Lambda([this,Present]{return IsMenuLookSettingsOpen()?EVisibility::Collapsed:Present(ECrossPhase::Menu);})
       [SNew(SBox).WidthOverride(1920).HeightOverride(1080).Padding(FMargin(116,40,106,48))
        [SNew(SVerticalBox)
         +SVerticalBox::Slot().FillHeight(1)
          [SNew(SHorizontalBox)
           +SHorizontalBox::Slot().FillWidth(1).HAlign(HAlign_Left).VAlign(VAlign_Center)[FrontMenu]
           +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Bottom).Padding(0,0,0,40)[SNew(SBox).WidthOverride(514)[SNew(SVerticalBox)
               +SVerticalBox::Slot().AutoHeight()[FrontMap]
               +SVerticalBox::Slot().AutoHeight().Padding(0,12,0,0)[Medals]]]]
         +SVerticalBox::Slot().AutoHeight()[BarS(Chalk.CopyWithNewOpacity(.21f))]
         +SVerticalBox::Slot().AutoHeight().Padding(0,20,0,0)
          [SNew(SHorizontalBox)
           +SHorizontalBox::Slot().FillWidth(1)[Line(TEXT("WASD  移动       按住 V  冲刺       左 Shift  静步       左 Ctrl  蹲下"),17,Fog)]
           +SHorizontalBox::Slot().AutoWidth()[Line(CrosslineTabOverlay::BriefingHint(),17,Fog)]]]]];
