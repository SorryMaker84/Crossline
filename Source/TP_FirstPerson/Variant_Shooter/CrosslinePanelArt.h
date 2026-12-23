#pragma once
#include "Widgets/SLeafWidget.h"
#include "Rendering/DrawElements.h"

// Original vector terminal illustration, not a map or in-world navigation data.
// A single widget, no tick, texture or packaged art dependency.
class SCrosslinePanelArt final : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SCrosslinePanelArt) {}
    SLATE_END_ARGS()
    void Construct(const FArguments&) { SetVisibility(EVisibility::HitTestInvisible); }
    virtual FVector2D ComputeDesiredSize(float) const override {return FVector2D(320,132);}
    virtual int32 OnPaint(const FPaintArgs&,const FGeometry& G,const FSlateRect&,FSlateWindowElementList& E,int32 L,
                           const FWidgetStyle& Style,bool) const override
    {
        const FVector2D S=G.GetLocalSize(); const float W=S.X/320.f,H=S.Y/132.f;
        const auto Ink=FLinearColor(.14f,.36f,.39f), Neon=FLinearColor(.19f,.91f,.76f), Dim=FLinearColor(.08f,.18f,.22f);
        auto Path=[&](std::initializer_list<FVector2f> Raw,FLinearColor C,float Stroke=1.f){
            TArray<FVector2f> Points; Points.Reserve(static_cast<int32>(Raw.size()));
            for(auto P:Raw)Points.Add(FVector2f(P.X*W,P.Y*H));
            FSlateDrawElement::MakeLines(E,L,G.ToPaintGeometry(),Points,ESlateDrawEffect::None,C*Style.GetColorAndOpacityTint(),true,Stroke);
        };
        for(int32 X=0;X<320;X+=20) Path({{(float)X,0},{(float)X,132}},Dim);
        for(int32 Y=0;Y<132;Y+=20) Path({{0,(float)Y},{320,(float)Y}},Dim);
        // Outer chassis, recessed screen and signal tower. All lines are graphic, not photorealistic.
        Path({{71,90},{160,49},{249,89},{160,127},{71,90}},Ink,1.8f);
        Path({{79,85},{160,48},{241,84},{160,119},{79,85}},Neon,1.6f);
        Path({{107,75},{108,47},{158,23},{211,46},{211,77},{160,101},{107,75}},Ink,2.f);
        Path({{108,47},{160,70},{211,46}},Neon,2.f); Path({{160,70},{160,100}},Ink,2.f);
        Path({{119,45},{158,28},{199,46},{160,63},{119,45}},Neon);
        Path({{131,44},{158,33},{186,46},{160,57},{131,44}},Ink);
        Path({{144,43},{158,37},{172,45},{160,50},{144,43}},Neon,2.f);
        for(int32 I=0;I<5;++I){float X=116.f+I*6,Y=55.f+I*2.7f; Path({{X,Y},{X,Y+9}},Neon,2.f);}
        Path({{185,79},{185,68},{196,63}},Ink,2.f);
        Path({{56,39},{80,39},{95,52}},Ink);Path({{222,69},{241,58},{268,58}},Neon);
        Path({{10,25},{10,10},{25,10}},Neon,2.f); Path({{295,121},{310,121},{310,106}},Neon,2.f);
        return L;
    }
};
