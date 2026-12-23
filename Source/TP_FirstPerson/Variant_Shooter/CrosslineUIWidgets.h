#pragma once
#include "Rendering/DrawElements.h"
#include "Widgets/SLeafWidget.h"

namespace CrosslineUI
{
    inline const FLinearColor Coal(.003f,.006f,.012f), Carbon(.011f,.019f,.034f),
        Chalk(.96f,.958f,.94f), Fog(.52f,.63f,.77f), Moss(.31f,.85f,.76f),
        Caution(1.f,.45f,.21f), Signal(.31f,.68f,1.f), Edge(.062f,.098f,.15f),
        Tangerine(1.f,.184f,.048f);
    enum class EGraphic { Rifle, Sidearm, SiteSymbol };
}

// Keep the illustration and live-scene fallback readable across aspect ratios.
class SCrosslineFrontShade final : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SCrosslineFrontShade) {}
    SLATE_END_ARGS()
    void Construct(const FArguments&) {}
    FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }
    int32 OnPaint(const FPaintArgs&,const FGeometry& G,const FSlateRect&,FSlateWindowElementList& E,int32 L,const FWidgetStyle&,bool)const override
    {
        const FVector2f Size(G.GetLocalSize());
        auto Stop=[Size](float T,float Opacity){
            return FSlateGradientStop(Size*T,CrosslineUI::Coal.CopyWithNewOpacity(Opacity));
        };
        FSlateDrawElement::MakeGradient(E,L,G.ToPaintGeometry(),
            {Stop(0,.9f),Stop(.23f,.74f),Stop(.36f,.51f),Stop(.57f,.02f),Stop(1,0)},Orient_Vertical);
        FSlateDrawElement::MakeGradient(E,L+1,G.ToPaintGeometry(),
            {Stop(0,.08f),Stop(.36f,0),Stop(.58f,0),Stop(.85f,.46f),Stop(1,.94f)},Orient_Horizontal);
        return L+1;
    }
};

class SCrosslineMark final : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SCrosslineMark) {}
    SLATE_END_ARGS()
    void Construct(const FArguments&) { SetVisibility(EVisibility::HitTestInvisible); }
    FVector2D ComputeDesiredSize(float) const override { return FVector2D(88,62); }
    int32 OnPaint(const FPaintArgs&,const FGeometry& G,const FSlateRect&,FSlateWindowElementList& E,int32 L,const FWidgetStyle&,bool)const override
    {
        const FVector2f S(G.GetLocalSize());
        const float Unit=FMath::Min(S.X/88.f,S.Y/62.f);
        for(int i=0;i<3;++i)
        {
            const float X=(8.f+23.f*i)*Unit;
            TArray<FVector2f> Line{{X,S.Y},{X+S.Y*.36f,0.f}};
            FSlateDrawElement::MakeLines(E,L,G.ToPaintGeometry(),MoveTemp(Line),ESlateDrawEffect::None,CrosslineUI::Tangerine,true,12.f*Unit*G.GetAccumulatedLayoutTransform().GetScale());
        }
        return L;
    }
};

// Original categorical vector art (not a model preview or imported game asset).
class SCrosslineGraphic final:public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SCrosslineGraphic):_Kind(CrosslineUI::EGraphic::SiteSymbol),_Tone(CrosslineUI::Moss){}
        SLATE_ARGUMENT(CrosslineUI::EGraphic,Kind)
        SLATE_ATTRIBUTE(FLinearColor,Tone)
    SLATE_END_ARGS()
    void Construct(const FArguments& Args){Kind=Args._Kind;Tone=Args._Tone;SetVisibility(EVisibility::HitTestInvisible);}
    virtual FVector2D ComputeDesiredSize(float)const override{return FVector2D(240,100);}
    virtual int32 OnPaint(const FPaintArgs&,const FGeometry& G,const FSlateRect&,FSlateWindowElementList& E,int32 L,const FWidgetStyle&,bool)const override
    {
        const FVector2D S=G.GetLocalSize(); const auto C=Tone.Get(CrosslineUI::Moss);
        const float Sc=FMath::Min(S.X/240.,S.Y/100.), Ox=(S.X-240*Sc)*.5f, Oy=(S.Y-100*Sc)*.5f;
        const float MinLine=FMath::Max(1.f,1.6f*Sc);
        auto Draw=[&](std::initializer_list<FVector2f> Raw,FLinearColor Color,float Weight=1.f){
            TArray<FVector2f,TInlineAllocator<20>> P;for(auto V:Raw)P.Add(FVector2f(Ox+V.X*Sc,Oy+V.Y*Sc));
            TArray<FVector2f> Points(P.GetData(),P.Num());
            FSlateDrawElement::MakeLines(E,L,G.ToPaintGeometry(),Points,ESlateDrawEffect::None,Color,true,MinLine*Weight);
        };
        if(Kind==CrosslineUI::EGraphic::SiteSymbol)
        {
            for(int X=10;X<=230;X+=20)Draw({{float(X),10},{float(X),90}},CrosslineUI::Edge.CopyWithNewOpacity(.50f),.6f);
            for(int Y=10;Y<=90;Y+=20)Draw({{10,float(Y)},{230,float(Y)}},CrosslineUI::Edge.CopyWithNewOpacity(.50f),.6f);
        }
        if(Kind==CrosslineUI::EGraphic::Rifle)
        {
            Draw({{48,45},{56,40},{81,40},{88,35},{129,35},{135,39},{185,39},{185,43},{215,43},{215,48},{183,48},{177,52},{129,52},{131,65},{121,68},{115,53},{99,53},{95,65},{87,65},{87,51},{76,51},{59,54},{45,58},{45,47},{48,45}},C,1.45f);
            Draw({{55,45},{76,45},{70,50},{56,51}},C*.65f);
            Draw({{140,43},{174,43}},C*.55f); Draw({{103,41},{116,41},{116,46},{104,46}},C*.65f);
        }
        else if(Kind==CrosslineUI::EGraphic::Sidearm)
        {
            Draw({{75,53},{86,53},{84,66},{91,72},{114,72},{122,52},{150,52},{162,46},{162,35},{75,35},{71,40},{71,49},{75,53}},C,1.6f);
            Draw({{79,43},{157,43}},C*.55f);Draw({{117,53},{133,54},{129,62},{118,65}},C*.76f);
            for(int X=88;X<=99;X+=4) Draw({{float(X),46},{float(X+2),40}},C*.63f);
        }
        else
        {
            Draw({{63,57},{120,16},{179,56},{120,91},{63,57}},C,2.1f);
            Draw({{74,56},{120,24},{168,56},{120,84},{74,56}},CrosslineUI::Edge,1.25f);
            Draw({{100,60},{100,51},{107,45},{115,45},{115,65},{105,65}},C,1.85f);
            Draw({{123,45},{141,45},{131,55},{140,55},{133,65},{121,65}},C,1.85f);
            Draw({{13,25},{13,13},{27,13}},C,1.3f);Draw({{211,89},{226,89},{226,77}},C,1.3f);
        }
        return L;
    }
private:
    CrosslineUI::EGraphic Kind=CrosslineUI::EGraphic::SiteSymbol;
    TAttribute<FLinearColor> Tone;
};
