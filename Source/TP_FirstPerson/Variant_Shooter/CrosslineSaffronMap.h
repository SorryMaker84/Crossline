#pragma once
#include "Widgets/SLeafWidget.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
// Clock arcade, spice street, water court. Menu and live view share one plan.
class SCrosslineSaffronMap final : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SCrosslineSaffronMap) {}
        SLATE_ATTRIBUTE(int32, ActiveSite)
        SLATE_ATTRIBUTE(TOptional<FVector>, LocalMapPose) // world X, Y, yaw
    SLATE_END_ARGS()
    void Construct(const FArguments& Args)
    {
        Pose=Args._LocalMapPose; Active=Args._ActiveSite;
        SetVisibility(EVisibility::HitTestInvisible);
        SetClipping(EWidgetClipping::ClipToBoundsAlways);
        ForceVolatile(true);
    }
    FVector2D ComputeDesiredSize(float) const override { return FVector2D(420,304); }
    int32 OnPaint(const FPaintArgs&,const FGeometry& G,const FSlateRect&,
        FSlateWindowElementList& E,int32 Layer,const FWidgetStyle& Style,bool) const override
    {
        constexpr float W=360.f,H=256.f;
        const FVector2f Size(G.GetLocalSize());
        const float S=FMath::Min(Size.X/W,Size.Y/H);
        if(S<=.01f)return Layer;
        const FVector2f Origin=.5f*(Size-FVector2f(W,H)*S);
        const auto Tint=Style.GetColorAndOpacityTint();
        const auto Paint=[&](FVector2f P,FVector2f Dim)
        {return G.ToPaintGeometry(Dim,FSlateLayoutTransform(S,Origin+P*S));};
        const auto Area=Paint(FVector2f::ZeroVector,FVector2f(W,H));
        const auto* Brush=FCoreStyle::Get().GetBrush("WhiteBrush");
        auto Color=[Tint](uint8 R,uint8 Green,uint8 B){return FLinearColor::FromSRGBColor(FColor(R,Green,B))*Tint;};
        const auto Ink=Color(20,29,37), Ivory=Color(246,236,209), Spice=Color(255,171,83), Jade=Color(106,226,211);
        auto XY=[](float X,float Y){return FVector2f(180.f+X*.04f,128.f+Y*.04f);};
        auto Rect=[&](int32 Z,FVector2f C,FVector2f D,FLinearColor Hue)
        { FSlateDrawElement::MakeBox(E,Layer+Z,Paint(C-D*.5f,D),Brush,ESlateDrawEffect::None,Hue); };
        Rect(0,{180,128},{360,256},Color(94,90,81));
        struct FFootprint { int32 X,Y,Wid,Dep,Kind; };
        static constexpr FFootprint Items[]={
#include "CrosslineSaffronPlan.inl"
        };
        for (const FFootprint& R:Items)
        {
            const FVector2f C=XY(R.X,R.Y),D(.04f*R.Wid,.04f*R.Dep);
            Rect(1,C,D,R.Kind==4?Color(134,138,129):R.Kind==2?Color(49,57,60):Ink);
        }
        const int32 Site=Active.Get(INDEX_NONE);
        for(int32 J=0;J<3;++J)
        {
            const FVector2f C=J==0?XY(2140,-2180):J==1?XY(2330,2100):XY(-1560,0);
            if(Site==J) Rect(2,C,{31,31},Ivory);
            Rect(3,C,{26,26},Ink);
            Rect(4,C,{22,22},J==0?Jade:J==1?Spice:Ivory);
            FSlateDrawElement::MakeText(E,Layer+5,Paint(C-FVector2f(6,10),{22,22}),
                FString(J==0?TEXT("A"):J==1?TEXT("B"):TEXT("M")),FCoreStyle::GetDefaultFontStyle("Bold",12),ESlateDrawEffect::None,Ink);
        }
        const auto P=Pose.Get(TOptional<FVector>());
        if(!P.IsSet() || P->ContainsNaN() || FMath::Abs(P->X)>4500. || FMath::Abs(P->Y)>3200.)return Layer+5;
        FVector2f At=XY(P->X,P->Y);
        // Keep the arrow inside the diagram even near its border; do not infer any other locations.
        At.X=FMath::Clamp(At.X,8.f,W-8.f); At.Y=FMath::Clamp(At.Y,8.f,H-8.f);
        const float Yaw=FMath::DegreesToRadians(float(P->Z));
        const FVector2f Fwd(FMath::Cos(Yaw),FMath::Sin(Yaw)), Side(-Fwd.Y,Fwd.X);
        const FVector2f Tip=At+Fwd*7.f, Tail=At-Fwd*4.f;
        TArray<FVector2f> Arrow={Tip,Tail+Side*4.f,At-Fwd*.5f,Tail-Side*4.f,Tip};
        FSlateDrawElement::MakeLines(E,Layer+6,Area,Arrow,ESlateDrawEffect::None,FLinearColor(.015f,.020f,.025f,1.f)*Tint,true,4.f);
        FSlateDrawElement::MakeLines(E,Layer+7,Area,MoveTemp(Arrow),ESlateDrawEffect::None,FLinearColor(.92f,.96f,1.f,1.f)*Tint,true,2.f);
        return Layer+7;
    }
private:
    TAttribute<int32> Active;
    TAttribute<TOptional<FVector>> Pose;
};
