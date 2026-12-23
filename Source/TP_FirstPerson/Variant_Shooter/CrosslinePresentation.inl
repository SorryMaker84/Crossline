// Included by ShooterGameMode.cpp in place of its previous BuildOverlay definition.
#include <charconv>
#include "Brushes/SlateRoundedBoxBrush.h"
#include "CrosslineUIWidgets.h"
#include "CrosslineReticle.h"
#include "CrosslineMapCard.h"
#include "CrosslineSaffronMap.h"
#include "CrosslineLiveMap.h"
#include "UI/CrosslineLedgerWidget.h"
#include "UI/CrosslineBriefingSubsystem.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Notifications/SProgressBar.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SDPIScaler.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/SOverlay.h"

namespace
{
    constexpr float CrossLookMin=.20f, CrossLookMax=3.0f;
    FText CX(const FString& Value){return FText::FromString(Value);}
    FText CX(const TCHAR* Value){return FText::FromString(Value);}
    const FButtonStyle* CXButtonStyle()
    {
        static const FButtonStyle Style=FButtonStyle()
            .SetNormal(FSlateRoundedBoxBrush(FLinearColor::White,5.f))
            .SetHovered(FSlateRoundedBoxBrush(FLinearColor(1.55f,1.55f,1.55f),5.f,FLinearColor(1,1,1,.58f),1.5f))
            .SetPressed(FSlateRoundedBoxBrush(FLinearColor(.76f,.76f,.76f),5.f))
            .SetNormalPadding(FMargin(0)).SetPressedPadding(FMargin(0,1,0,0));
        return &Style;
    }
    const FSlateBrush* CXPanel()
    {
        static const FSlateRoundedBoxBrush Shape(FLinearColor::White,10.f,FLinearColor(1.f,1.f,1.f,.13f),1.f);
        return &Shape;
    }
    TSharedRef<STextBlock> CXType(const TCHAR* Label,int Size,FLinearColor Color,int Spacing=0,const char* Face="Bold")
    {
        auto Typeface=FCoreStyle::GetDefaultFontStyle(FName(Face),Size);
        Typeface.LetterSpacing=Spacing;
        return SNew(STextBlock).Text(CX(Label)).ColorAndOpacity(Color).Font(Typeface);
    }
    TSharedRef<SWidget> CXAction(const TCHAR* Label,FLinearColor Tint,FOnClicked Activate)
    {
        const FLinearColor Ink=Tint.Equals(CrosslineUI::Tangerine)?CrosslineUI::Coal:CrosslineUI::Chalk;
        return SNew(SButton).ButtonStyle(CXButtonStyle()).IsFocusable(false).HAlign(HAlign_Center)
            .ButtonColorAndOpacity(Tint).ContentPadding(FMargin(20,13))
            .OnClicked(MoveTemp(Activate))[Line(Label,18,Ink,true)];
    }
    TSharedRef<SWidget> CXShell(TSharedRef<SWidget> Child,float Width,float Height,bool bGrowWithContent=false)
    {
        return SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
          [SNew(SBox).WidthOverride(Width).MinDesiredHeight(Height)
            .HeightOverride(bGrowWithContent?FOptionalSize():FOptionalSize(Height))[Child]];
    }
}

// Local presentation preference, not a round property or a gameplay save.
void AShooterGameMode::LoadCrossLook()
{
    bDimFlash242=false; bDimFlashSaveFailed242=false;
    if(GConfig && !GGameUserSettingsIni.IsEmpty())
        GConfig->GetBool(TEXT("Crossline.Presentation"),TEXT("DimFlash"),bDimFlash242,GGameUserSettingsIni);
    CrossSensitivity=1.f;
    bCrossLookDirty=false;
    bCrossLookSaveFailed=false;
    FString Text;
    if (!GConfig || GGameUserSettingsIni.IsEmpty() || !GConfig->GetString(TEXT("Crossline.Input"),TEXT("MouseSensitivity"),Text,GGameUserSettingsIni)) return;
    Text.TrimStartAndEndInline();
    const FTCHARToUTF8 Encoded(*Text);
    const char* First=reinterpret_cast<const char*>(Encoded.Get());
    const char* Last=First+Encoded.Length();
    double Parsed=0.;
    const auto Result=std::from_chars(First,Last,Parsed);
    if (Result.ec==std::errc{} && Result.ptr==Last && FMath::IsFinite(Parsed))
        CrossSensitivity=static_cast<float>(FMath::Clamp(Parsed,static_cast<double>(CrossLookMin),static_cast<double>(CrossLookMax)));
}

void AShooterGameMode::SaveDimFlash242()
{
    bDimFlashSaveFailed242=true;
    if(!GConfig || GGameUserSettingsIni.IsEmpty() || GConfig->AreFileOperationsDisabled()) return;
    GConfig->SetBool(TEXT("Crossline.Presentation"),TEXT("DimFlash"),bDimFlash242,GGameUserSettingsIni);
    bDimFlashSaveFailed242=!GConfig->Flush(false,GGameUserSettingsIni);
}
void AShooterGameMode::ToggleDimFlash242()
{
    if(!(IsMenuLookSettingsOpen() || (bPaused && !bConfirmAbandon)))return;
    bDimFlash242=!bDimFlash242;
    SaveDimFlash242();
}

void AShooterGameMode::PreviewCrossLook(float Value)
{
    if (!FMath::IsFinite(Value)) return;
    const float NewValue=FMath::Clamp(Value,CrossLookMin,CrossLookMax);
    if (NewValue!=CrossSensitivity) bCrossLookDirty=true;
    CrossSensitivity=NewValue;
    if(auto* P=Player()) P->SetCrossLookSensitivity(NewValue);
}

void AShooterGameMode::CommitCrossLook()
{
    if (!bCrossLookDirty) return;
    if (GConfig && !GGameUserSettingsIni.IsEmpty() && !GConfig->AreFileOperationsDisabled())
    {
        GConfig->SetFloat(TEXT("Crossline.Input"),TEXT("MouseSensitivity"),CrossSensitivity,GGameUserSettingsIni);
        if (GConfig->Flush(false,GGameUserSettingsIni))
        {
            bCrossLookDirty=false;
            bCrossLookSaveFailed=false;
            return;
        }
    }
    if (!bCrossLookSaveFailed) UE_LOG(LogTemp,Warning,TEXT("Crossline: unable to save mouse sensitivity"));
    bCrossLookSaveFailed=true; // Keep the live value and allow the same value to be retried.
}

#if defined(_MSC_VER)
#pragma optimize("", off)
#endif
void AShooterGameMode::BuildOverlay()
{
    using namespace CrosslineUI;
    auto Root=SNew(SOverlay);
    auto Present=[this](ECrossPhase Phase){return !bPaused && Match().Phase==Phase?EVisibility::Visible:EVisibility::Collapsed;};
    auto Next=FOnClicked::CreateLambda([this]{Confirm();return FReply::Handled();});
    auto OverlayShade=[this]{return !CanFight()?EVisibility::Visible:EVisibility::Collapsed;};
    const FLinearColor Button=Tangerine, Secondary(.038f,.061f,.101f), Danger(.45f,.052f,.04f);
#include "CrosslineHUD.inl"
    if (auto* Briefing = GetWorld()->GetSubsystem<UCrosslineBriefingSubsystem>())
    {
        const TSharedRef<SBox> PhotoHost=SNew(SBox);
        Root->AddSlot()
        [SNew(SScaleBox).Stretch(EStretch::ScaleToFill).Clipping(EWidgetClipping::ClipToBounds)
         .HAlign(HAlign_Center).VAlign(VAlign_Center)
         .Visibility_Lambda([this]{
             return Match().Phase == ECrossPhase::Menu ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
         })
         [PhotoHost]];
        Briefing->Attach(PhotoHost);
    }
    Root->AddSlot()
    [SNew(SBorder).Visibility_Lambda(OverlayShade).BorderImage(White()).BorderBackgroundColor_Lambda([this]{
      return FSlateColor(Coal.CopyWithNewOpacity(Match().Phase==ECrossPhase::Menu?(IsMenuLookSettingsOpen()?.7f:0.f):bPaused?.69f:.8f));})];
    Root->AddSlot()
    [SNew(SCrosslineFrontShade).Visibility_Lambda([this]{
        return Match().Phase==ECrossPhase::Menu && !IsMenuLookSettingsOpen()?EVisibility::HitTestInvisible:EVisibility::Collapsed;
    })];
#include "CrosslineScreens.inl"
    Overlay=Root;
    GEngine->GameViewport->AddViewportWidgetContent(Overlay.ToSharedRef(),20);
}
#if defined(_MSC_VER)
#pragma optimize("", on)
#endif
