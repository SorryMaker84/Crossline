#pragma once
#include "Widgets/SLeafWidget.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "CrosslineBriefingData.h"

namespace CrosslineTabOverlay
{
    inline bool UsesLiveMap()
    {
        return true;
    }
    inline const TCHAR* BriefingHint()
    {
        return UsesLiveMap() ? TEXT("R 装填    E 安放    按住 Tab 看地图")
                             : TEXT("R 装填    E 安放    按住 Tab 看战报");
    }
}

// Transfer07 Tab map. The geometry comes from the shipped briefing diagram,
// not live navigation. Only the local player's visible pose may be added.
class SCrosslineLiveMap final : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SCrosslineLiveMap) {}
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
        using namespace CrosslineBriefingData;
        constexpr float L=13.f, Top=32.f, W=254.405f, H=184.325f;
        const FVector2f Size(G.GetLocalSize());
        const float S=FMath::Min(Size.X/W,Size.Y/H);
        if(S<=0.01f)return Layer;
        const FVector2f Origin=.5f*(Size-FVector2f(W,H)*S);
        const auto Tint=Style.GetColorAndOpacityTint();
        const auto Paint=[&](FVector2f P,FVector2f Dim)
        {return G.ToPaintGeometry(Dim,FSlateLayoutTransform(S,Origin+(P-FVector2f(L,Top))*S));};
        const auto Area=Paint(FVector2f(L,Top),FVector2f(W,H));
        const auto* Brush=FCoreStyle::Get().GetBrush("WhiteBrush");
        for(const auto& R:Ops)
        {
            const auto Col=FLinearColor::FromSRGBColor(FColor(uint8(R.Color>>16),uint8(R.Color>>8),uint8(R.Color),255))*Tint;
            const FVector2f Pos(R.X,R.Y);
            if(R.Draw==EDraw::Line)
            {
                TArray<FVector2f> Path;
                for(int32 I=0;I<int32(R.Y);++I)
                {
                    const auto& P=Points[int32(R.X)+I];
                    if(P.X<L-.01f||P.X>L+W+.01f||P.Y<Top-.01f||P.Y>Top+H+.01f){Path.Reset();break;}
                    Path.Emplace(P.X-L,P.Y-Top);
                }
                // The static briefing's closed white insertion triangle must not
                // compete with the live white arrow (same spawn for some rounds).
                if(R.Color==0xE6EBE1 && Path.Num()==4 && Path[0].Equals(Path[3],.01f))continue;
                if(Path.Num()>1)FSlateDrawElement::MakeLines(E,Layer,Area,MoveTemp(Path),ESlateDrawEffect::None,Col,true,
                    FMath::Max(.65f,R.Z*S*G.GetAccumulatedLayoutTransform().GetScale()));
            }
            else if(R.X>=L && R.Y>=Top && R.X<L+W && R.Y<Top+H)
            {
                if(R.Draw==EDraw::Box)
                    FSlateDrawElement::MakeBox(E,Layer,Paint(Pos,FVector2f(R.Z,R.W)),Brush,ESlateDrawEffect::None,Col);
                else if(R.Draw==EDraw::Text)
                    FSlateDrawElement::MakeText(E,Layer,Paint(Pos,FVector2f(L+W-R.X,18)),FString(R.Text),
                        FCoreStyle::GetDefaultFontStyle(R.W>0.5f?"Bold":"Regular",FMath::RoundToInt(R.Z)),ESlateDrawEffect::None,Col);
            }
        }
        const int32 Site=Active.Get(INDEX_NONE);
        if(Site==0 || Site==1)
        {
            // Frame the existing schematic A/B badge, not a live world-position guess.
            const FVector2f TopLeft=FVector2f(184.857f,(Site==0?58.953f:170.278f))-FVector2f(L+3.f,Top+3.f);
            constexpr float Edge=24.f;
            TArray<FVector2f> Frame={TopLeft,TopLeft+FVector2f(Edge,0),TopLeft+FVector2f(Edge,Edge),
                TopLeft+FVector2f(0,Edge),TopLeft};
            FSlateDrawElement::MakeLines(E,Layer+1,Area,Frame,ESlateDrawEffect::None,FLinearColor(.012f,.021f,.027f,1.f)*Tint,true,5.f);
            FSlateDrawElement::MakeLines(E,Layer+2,Area,MoveTemp(Frame),ESlateDrawEffect::None,
                FLinearColor::FromSRGBColor(FColor(255,232,171))*Tint,true,2.5f);
        }

        const auto P=Pose.Get();
        if(!P.IsSet() || P->ContainsNaN() || FMath::Abs(P->X)>3485. || FMath::Abs(P->Y)>2525.)return (Site==0 || Site==1)?Layer+2:Layer;
        FVector2f At(float((P->X+3485.)*.0365),float((P->Y+2525.)*.0365));
        // Keep the arrow inside the diagram even near its border; do not infer any other locations.
        At.X=FMath::Clamp(At.X,8.f,W-8.f); At.Y=FMath::Clamp(At.Y,8.f,H-8.f);
        const float Yaw=FMath::DegreesToRadians(float(P->Z));
        const FVector2f Fwd(FMath::Cos(Yaw),FMath::Sin(Yaw)), Side(-Fwd.Y,Fwd.X);
        const FVector2f Tip=At+Fwd*7.f, Tail=At-Fwd*4.f;
        TArray<FVector2f> Arrow={Tip,Tail+Side*4.f,At-Fwd*.5f,Tail-Side*4.f,Tip};
        FSlateDrawElement::MakeLines(E,Layer+3,Area,Arrow,ESlateDrawEffect::None,FLinearColor(.015f,.020f,.025f,1.f)*Tint,true,4.f);
        FSlateDrawElement::MakeLines(E,Layer+4,Area,MoveTemp(Arrow),ESlateDrawEffect::None,FLinearColor(.92f,.96f,1.f,1.f)*Tint,true,2.f);
        return Layer+4;
    }
private:
    TAttribute<int32> Active;
    TAttribute<TOptional<FVector>> Pose;
};
