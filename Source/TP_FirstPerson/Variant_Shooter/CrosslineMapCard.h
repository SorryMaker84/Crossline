#pragma once
#include "Widgets/SLeafWidget.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "CrosslineBriefingData.h"

// Static Transfer07 overview; UI-only, no runtime gameplay/navigation or texture dependency.
class SCrosslineMapCard final : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SCrosslineMapCard) {}
    SLATE_END_ARGS()
    void Construct(const FArguments&) { SetVisibility(EVisibility::HitTestInvisible); SetClipping(EWidgetClipping::ClipToBounds); }
    FVector2D ComputeDesiredSize(float) const override 
    { return FVector2D(254.405,184.325); }

    int32 OnPaint(const FPaintArgs&,const FGeometry& G,const FSlateRect&,
                  FSlateWindowElementList& Elements,int32 Layer,const FWidgetStyle& Style,bool) const override
    {
        using namespace CrosslineBriefingData;
        const FVector2f Size(G.GetLocalSize());
        // Same authored plot bounds as the live Tab map. The legend belongs to Slate.
        const FVector2f Plot(254.405f,184.325f), Start(13.f,32.f);
        const float S=FMath::Min(Size.X/Plot.X,Size.Y/Plot.Y);
        if(S<=0.01f)return Layer;
        const FVector2f Origin=.5f*(Size-Plot*S)-Start*S;
        const FSlateBrush* Brush=FCoreStyle::Get().GetBrush("WhiteBrush");
        const FPaintGeometry Area=G.ToPaintGeometry(FVector2f(Width,Height),FSlateLayoutTransform(S,Origin));
        const auto Tint=Style.GetColorAndOpacityTint();
        for(const auto& Row:Ops)
        {
            if(Row.Draw!=EDraw::Line && (Row.X<Start.X || Row.X>=Start.X+Plot.X || Row.Y<Start.Y || Row.Y>=Start.Y+Plot.Y))continue;
            const uint32 Hue = Row.Color==0x151F21?0x101B2B:Row.Color==0x243236?0x263649:
                Row.Color==0x384643?0x37475C:Row.Color==0x495A54?0x52657A:Row.Color;
            const FLinearColor C=FLinearColor::FromSRGBColor(FColor(uint8(Hue>>16),uint8(Hue>>8),uint8(Hue),255))*Tint;
            const FVector2f Position=Origin+S*FVector2f(Row.X,Row.Y);
            switch(Row.Draw)
            {
            case EDraw::Box:
                FSlateDrawElement::MakeBox(Elements,Layer,
                    G.ToPaintGeometry(FVector2f(Row.Z,Row.W),FSlateLayoutTransform(S,Position)),Brush,ESlateDrawEffect::None,C);
                break;
            case EDraw::Line:
                {
                    const int32 Base=int32(Row.X), Count=int32(Row.Y);
                    TArray<FVector2f> Line;Line.Reserve(Count);
                    for(int32 I=0;I<Count;++I) Line.Emplace(Points[Base+I].X,Points[Base+I].Y);
                    // Offsets and width are design units; retain aspect ratio and compensate device scaling.
                    const float Thickness=FMath::Max(.6f,Row.Z*S*G.GetAccumulatedLayoutTransform().GetScale());
                    FSlateDrawElement::MakeLines(Elements,Layer,Area,MoveTemp(Line),ESlateDrawEffect::None,C,true,Thickness);
                }
                break;
            case EDraw::Text:
                FSlateDrawElement::MakeText(Elements,Layer,
                    G.ToPaintGeometry(FVector2f(Width-Row.X,FMath::CeilToFloat(Row.Z*1.6f)),FSlateLayoutTransform(S,Position)),
                    FString(Row.Text),FCoreStyle::GetDefaultFontStyle(Row.W>0.5f?"Bold":"Regular",FMath::RoundToInt(Row.Z)),
                    ESlateDrawEffect::None,C);
                break;
            }
        }
        return Layer;
    }
};
