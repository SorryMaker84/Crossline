#include "UI/CrosslineLedgerWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Font.h"
#include "Engine/World.h"
#include "Framework/CrosslineMatchState.h"
#include "GameFramework/PlayerController.h"
#include "Styling/CoreStyle.h"

TSharedRef<SWidget> UCrosslineLedgerWidget::RebuildWidget()
{
    if (WidgetTree && !WidgetTree->RootWidget)
    {
        Rows=WidgetTree->ConstructWidget<UVerticalBox>();
        WidgetTree->RootWidget=Rows;
    }
    return Super::RebuildWidget();
}

void UCrosslineLedgerWidget::NativeConstruct()
{
    Super::NativeConstruct();
    SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    Observed=GetWorld()->GetGameState<ACrosslineGameState>();
    if (Observed.IsValid())
        Observed->OnRoundUpdated.AddUniqueDynamic(this,&UCrosslineLedgerWidget::RefreshLedger);
    RefreshLedger();
}

void UCrosslineLedgerWidget::NativeDestruct()
{
    if (Observed.IsValid())
        Observed->OnRoundUpdated.RemoveDynamic(this,&UCrosslineLedgerWidget::RefreshLedger);
    Observed.Reset();
    Super::NativeDestruct();
}

UTextBlock* UCrosslineLedgerWidget::MakeText(const FString& Value,int32 Size,const FLinearColor& Color,bool bCentered)
{
    UTextBlock* Label=WidgetTree->ConstructWidget<UTextBlock>();
    Label->SetText(FText::FromString(Value));
    Label->SetColorAndOpacity(FSlateColor(Color));
    Label->SetFont(Typeface ? FSlateFontInfo(Typeface.Get(),Size) : FCoreStyle::GetDefaultFontStyle("Regular",Size));
    if (bCentered) Label->SetJustification(ETextJustify::Center);
    return Label;
}

void UCrosslineLedgerWidget::RefreshLedger()
{
    if (!Rows) return;
    if (DisplayedRounds)
    {
        Rows->ClearChildren();
        DisplayedRounds=DisplayedClosing=0;
    }
    if (!Observed.IsValid() || Observed->GetMatch().Phase!=ECrossPhase::Match) return;
    const APlayerController* OwnerPC=GetOwningPlayer();
    const auto* PS=OwnerPC ? OwnerPC->GetPlayerState<ACrosslinePlayerState>() : nullptr;
    if (!PS) return;
    const auto& Timeline=Observed->GetMatch();
    const auto& Account=PS->GetWallet();
    const int32 Count=FMath::Clamp(Timeline.Round,0,FCrossMatch::MaxRounds);
    if (!Count) return;

    const FLinearColor Muted(.47f,.55f,.65f), Sky(.22f,.62f,1.f), Ember(1.f,.29f,.105f), Paper(.96f,.95f,.91f);
    int32 Expenses=0, Awards=0;
    for (int32 I=0; I<Count; ++I)
    {
        Expenses+=Account.Ledger[I].Spent;
        Awards+=Account.Ledger[I].Award;
    }
    auto* Heading=WidgetTree->ConstructWidget<UHorizontalBox>();
    Heading->AddChildToHorizontalBox(MakeText(TEXT("每回合余额"),19,Paper))->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    Heading->AddChildToHorizontalBox(MakeText(
        FString::Printf(TEXT("开局  %d     总支出  %d     实际入账  +%d"),Account.Ledger[0].Opening,Expenses,Awards),16,Muted))->SetVerticalAlignment(VAlign_Center);
    Rows->AddChildToVerticalBox(Heading)->SetPadding(FMargin(4,0,4,12));

    auto* Bars=WidgetTree->ConstructWidget<UHorizontalBox>();
    for (int32 I=0; I<Count; ++I)
    {
        const FCrossEconomyReceipt& Receipt=Account.Ledger[I];
        const bool bWon=FCrossMatch::IsWin(Timeline.History[I]);
        const FLinearColor Accent=bWon ? Sky : Ember;
        auto* Column=WidgetTree->ConstructWidget<UVerticalBox>();
        auto* SlotInChart=Bars->AddChildToHorizontalBox(Column);
        SlotInChart->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        SlotInChart->SetPadding(FMargin(3,0));
        SlotInChart->SetVerticalAlignment(VAlign_Bottom);
        auto* Amount=MakeText(FString::FromInt(Receipt.Closing),19,Paper,true);
        Amount->SetFont(FCoreStyle::GetDefaultFontStyle("Bold",19));
        Column->AddChildToVerticalBox(Amount);
        // Fixed-width ink keeps four-round results as airy as the seven-round view.
        // The bright top edge stays inside the bar so the height still measures balance.
        auto* Bar=WidgetTree->ConstructWidget<USizeBox>();
        const float BarHeight=FMath::Max(3.f,96.f*Receipt.Closing/FCrossWallet::CreditCap);
        Bar->SetWidthOverride(66.f);
        Bar->SetHeightOverride(BarHeight);
        auto* Edge=WidgetTree->ConstructWidget<UBorder>();
        Edge->SetPadding(FMargin(0,FMath::Min(BarHeight,5.f),0,0));
        Edge->SetBrushColor(Accent);
        if (BarHeight>5.f)
        {
            auto* Fill=WidgetTree->ConstructWidget<UBorder>();
            Fill->SetPadding(FMargin(0));
            Fill->SetBrushColor(FLinearColor(Accent.R*.22f,Accent.G*.27f,Accent.B*.35f));
            Edge->AddChild(Fill);
        }
        Bar->AddChild(Edge);
        auto* BarSlot=Column->AddChildToVerticalBox(Bar);
        BarSlot->SetHorizontalAlignment(HAlign_Center);
        BarSlot->SetPadding(FMargin(0,7,0,6));
        Column->AddChildToVerticalBox(MakeText(
            FString::Printf(TEXT("%02d  %s"),I+1,bWon?TEXT("胜"):TEXT("负")),17,Accent,true));
    }
    auto* Plot=WidgetTree->ConstructWidget<USizeBox>();
    Plot->SetHeightOverride(176.f);
    Plot->AddChild(Bars);
    Rows->AddChildToVerticalBox(Plot);
    DisplayedRounds=Count;
    DisplayedClosing=Account.Ledger[Count-1].Closing;
}
