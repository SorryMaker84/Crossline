#pragma once

#include "Widgets/SLeafWidget.h"
#include "Rendering/DrawElements.h"

// HUD-space only: neither the view model nor any animation moves the reticle.
class SCrosslineReticle final : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SCrosslineReticle) {}
        SLATE_ATTRIBUTE(float, HitFeedback)
        SLATE_ATTRIBUTE(float, Shot)
        SLATE_ATTRIBUTE(float, Injury)
        SLATE_ATTRIBUTE(FVector2f, Bearing)
        SLATE_ATTRIBUTE(bool, Elimination)
    SLATE_END_ARGS()
    void Construct(const FArguments& Args)
    {
        Feedback=Args._HitFeedback;
        Shot=Args._Shot;
        Injury=Args._Injury;
        Bearing=Args._Bearing;
        // A leaf widget's raw attributes are sampled during paint. Keep timed cues alive in cached Slate trees.
        ForceVolatile(true);
        Elimination=Args._Elimination;
        SetVisibility(EVisibility::HitTestInvisible);
    }
    FVector2D ComputeDesiredSize(float) const override { return FVector2D(0.0,0.0); }
    int32 OnPaint(const FPaintArgs&,const FGeometry& G,const FSlateRect&,FSlateWindowElementList& Out,
        int32 Layer,const FWidgetStyle&,bool)const override
    {
        const FVector2f C=FVector2f(G.GetLocalSize())*.5f;
        if(C.X<20.f||C.Y<20.f)return Layer;
        const FPaintGeometry Paint=G.ToPaintGeometry();
        const float Pain=Injury.Get(0.f);
        if(Pain>0.f)
        {
            const FVector2f Direction=Bearing.Get(FVector2f::ZeroVector);
            const FLinearColor Tint(.57f,.013f,.004f);
            // Four feathered borders. No opaque overlay over the point of focus.
            for(EOrientation Axis:{Orient_Horizontal,Orient_Vertical})
            {
                const float Offset=Axis==Orient_Vertical ? Direction.X:Direction.Y;
                TArray<FSlateGradientStop> Stops;
                Stops.Emplace(FVector2f::ZeroVector,Tint.CopyWithNewOpacity(Pain*(.38f-.25f*Offset)));
                Stops.Emplace(C*.34f,Tint.CopyWithNewOpacity(0.f));
                Stops.Emplace(C*1.66f,Tint.CopyWithNewOpacity(0.f));
                Stops.Emplace(C*2.f,Tint.CopyWithNewOpacity(Pain*(.38f+.25f*Offset)));
                FSlateDrawElement::MakeGradient(Out,Layer,Paint,MoveTemp(Stops),Axis);
            }
            if(!Direction.IsNearlyZero())
            {
                const FVector2f Side(-Direction.Y,Direction.X);
                const float Radius=FMath::Clamp(C.Y*.25f,61.f,132.f)+7.f*(1.f-Pain);
                TArray<FVector2f> Arc;
                for(int32 I=-12;I<=12;++I)
                {
                    const float T=.039f*I;
                    Arc.Add(C+(Direction*FMath::Cos(T)+Side*FMath::Sin(T))*Radius);
                }
                FSlateDrawElement::MakeLines(Out,Layer+1,Paint,Arc,ESlateDrawEffect::None,FLinearColor(.04f,.005f,.005f,.82f*Pain),true,9.f);
                FSlateDrawElement::MakeLines(Out,Layer+2,Paint,MoveTemp(Arc),ESlateDrawEffect::None,FLinearColor(1.f,.05f,.015f,Pain),true,6.f);
                const FVector2f Tip=C+Direction*(Radius+11.f);
                TArray<FVector2f> Chevron{Tip-Side*8.f,Tip+Direction*6.f,Tip+Side*8.f};
                FSlateDrawElement::MakeLines(Out,Layer+2,Paint,MoveTemp(Chevron),ESlateDrawEffect::None,FLinearColor(1.f,.34f,.12f,Pain),true,3.f);
            }
        }
        const auto Draw=[&](FVector2f A,FVector2f B) {
            TArray<FVector2f> Outline{C+A,C+B};
            FSlateDrawElement::MakeLines(Out,Layer+1,Paint,Outline,ESlateDrawEffect::None,FLinearColor(.015f,.022f,.017f,.96f),true,4.f);
            FSlateDrawElement::MakeLines(Out,Layer+2,Paint,MoveTemp(Outline),ESlateDrawEffect::None,FLinearColor(.86f,1.f,.68f,1.f),true,1.8f);
        };
        const float Kick=Shot.Get(0.f);
        const float Gap=5.f+Kick*5.f;
        const float Span=Gap+7.f+Kick*2.f;
        Draw({-Span,0.f},{-Gap,0.f});
        Draw({Gap,0.f},{Span,0.f});
        Draw({0.f,-Span},{0.f,-Gap});
        Draw({0.f,Gap},{0.f,Span});
        const float Alpha=Feedback.Get(0.f);
        if(Alpha<=0.f) return Layer+2;
        const FLinearColor Color=(Elimination.Get(false)?FLinearColor(1.f,.42f,.065f):FLinearColor(.86f,1.f,.976f)).CopyWithNewOpacity(Alpha);
        for(float X : {-1.f,1.f})
            for(float Y : {-1.f,1.f})
            {
                const FVector2f Corner(X,Y);
                TArray<FVector2f> Stroke{C+Corner*9.f,C+Corner*(16.f+4.f*Alpha)};
                FSlateDrawElement::MakeLines(Out,Layer+3,Paint,Stroke,ESlateDrawEffect::None,FLinearColor(0.f,0.f,0.f,.92f*Alpha),true,5.7f);
                FSlateDrawElement::MakeLines(Out,Layer+4,Paint,MoveTemp(Stroke),ESlateDrawEffect::None,Color,true,3.f);
            }
        return Layer+4;
    }
private:
    TAttribute<float> Feedback,Shot,Injury;
    TAttribute<FVector2f> Bearing;
    TAttribute<bool> Elimination;
};
