#include "NetworkLab/CrosslineRelay.h"

#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Font.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

namespace CrosslineRelay
{
    class FLabel final : public FCanvasTextItem
    {
    public:
        using FCanvasTextItem::FCanvasTextItem;
        using FCanvasTextItem::GetTextSize;
    };
}

void ACrosslineRelayHUD::DrawHUD()
{
    if (!Canvas || Canvas->SizeX <= 0 || Canvas->SizeY <= 0) return;
    auto* PC = Cast<ACrosslineRelayController>(GetOwningPlayerController());
    auto* Member = PC ? PC->GetPlayerState<ACrosslineRelayPlayer>() : nullptr;
    auto* Match = GetWorld()->GetGameState<ACrosslineRelayState>();
    if (!Member || !Match) return;
    if (!LabelFont) LabelFont = LoadObject<UFont>(nullptr, TEXT("/Game/UI/Fonts/F_RaidChinese.F_RaidChinese"));

    const float Scale = FMath::Min(Canvas->SizeX / 1100.f, Canvas->SizeY / 650.f);
    const float Ox = .5f * (Canvas->SizeX - Scale * 1100.f);
    const float Oy = .5f * (Canvas->SizeY - Scale * 650.f);
    const FLinearColor Base(.003f, .008f, .018f), Floor(.008f, .025f, .045f), Grid(.028f, .067f, .10f);
    const FLinearColor Mint(.09f, .94f, .68f), Amber(1.f, .46f, .068f), Text(.84f, .94f, 1.f);
    const FLinearColor Dim(.34f, .52f, .64f), Error(1.f, .20f, .23f);
    const FLinearColor Mine = Member->Lane == 1 ? Mint : Amber;
    auto Rect = [&](float X, float Y, float W, float H, FLinearColor Color)
    {
        DrawRect(Color, Ox + X * Scale, Oy + Y * Scale, W * Scale, H * Scale);
    };
    auto Label = [&](const FString& Value, float X, float Y, float H, FLinearColor Color, float Anchor = 0.f)
    {
        if (!LabelFont) return;
        // Request glyphs at the final pixel size. Scaling the small legacy atlas blurs the score.
        const FSlateFontInfo Face(LabelFont.Get(), FMath::Max(7.f, FMath::RoundToFloat(.57f * H * Scale)));
        CrosslineRelay::FLabel Item(FVector2D::ZeroVector, FText::FromString(Value), Face, Color);
        const FVector2D Size = Item.GetTextSize(1.f);
        Item.Position.X = FMath::RoundToDouble(Ox + X * Scale - Size.X * Anchor);
        Item.Position.Y = FMath::RoundToDouble(Oy + (Y + .5f * H) * Scale - Size.Y * .5);
        Canvas->DrawItem(Item);
    };
    auto Ring = [&](float X, float Y, float R, FLinearColor Color, float Weight)
    {
        // A one-pixel falloff avoids the jagged ends of separate thick Canvas lines.
        const FVector2D Center(Ox + X * Scale, Oy + Y * Scale);
        const float Outer = (R + .5f * Weight) * Scale;
        const float Inner = FMath::Max(0.f, (R - .5f * Weight) * Scale);
        const float Feather = FMath::Min(1.25f, (Outer - Inner) * .65f);
        const float Lo = Inner > 0.f ? Inner + .5f * Feather : 0.f;
        const float Hi = Outer - .5f * Feather;
        const int32 Segments = R >= 65.f ? 96 : 40;
        TArray<FCanvasUVTri> Tris;
        Tris.Reserve(Segments * 6);
        FVector2D Prev(1., 0.);
        for (int32 Index = 1; Index <= Segments; ++Index)
        {
            const float Angle = (2.f * UE_PI / Segments) * Index;
            const FVector2D Next(FMath::Cos(Angle), FMath::Sin(Angle));
            auto Band = [&](float A, float B, FLinearColor Ca, FLinearColor Cb)
            {
                auto& First = Tris.AddDefaulted_GetRef();
                First.V0_Pos = Center + Prev * A;
                First.V1_Pos = Center + Prev * B;
                First.V2_Pos = Center + Next * B;
                First.V0_UV = First.V1_UV = First.V2_UV = FVector2D::ZeroVector;
                First.V0_Color = Ca;
                First.V1_Color = First.V2_Color = Cb;
                if (A == 0.f) return;
                auto& Second = Tris.AddDefaulted_GetRef();
                Second.V0_Pos = Center + Prev * A;
                Second.V1_Pos = Center + Next * B;
                Second.V2_Pos = Center + Next * A;
                Second.V0_UV = Second.V1_UV = Second.V2_UV = FVector2D::ZeroVector;
                Second.V0_Color = Second.V2_Color = Ca;
                Second.V1_Color = Cb;
            };
            if (Inner > 0.f) Band(Lo - Feather, Lo, Floor, Color);
            Band(Lo, Hi, Color, Color);
            Band(Hi, Hi + Feather, Color, Floor);
            Prev = Next;
        }
        Canvas->K2_DrawTriangle(nullptr, MoveTemp(Tris));
    };

    const auto& Board = Match->Board;
    const int32 Remaining = FMath::Clamp(FMath::CeilToInt(Board.Deadline - Match->GetServerWorldTimeSeconds()), 0, 60);
    const bool bLive = Board.Phase == ERelayPhase::Racing;
    DrawRect(Base, 0.f, 0.f, Canvas->SizeX, Canvas->SizeY);
    Rect(70, 32, 5, 48, Mine);
    Label(TEXT("CROSSLINE   /   RELAY"), 90, 29, 21, Text);
    Label(Member->Lane == 1 ? TEXT("你是 01   ·   薄荷绿") : TEXT("你是 02   ·   琥珀橙"), 90, 57, 18, Mine);
    Label(FString::Printf(TEXT("%02d"), Board.Mint), 520, 24, 49, Mint, 1);
    Label(TEXT("/"), 550, 34, 32, Dim, .5f);
    Label(FString::Printf(TEXT("%02d"), Board.Amber), 580, 24, 49, Amber);
    Label(FString::Printf(TEXT("%02d:%02d"), Remaining / 60, Remaining % 60), 1030, 20, 39, Text, 1);
    Label(FString::Printf(TEXT("PING   %.0f ms"), Member->GetPingInMilliseconds()), 1030, 62, 16, Dim, 1);

    constexpr float Unit = .4f;
    constexpr float X0 = 550.f, Y0 = 311.f;
    constexpr float W = CrosslineRelay::HalfLength * Unit, H = CrosslineRelay::HalfWidth * Unit;
    Rect(X0 - W - 2, Y0 - H - 2, 2 * W + 4, 2 * H + 4, Grid);
    Rect(X0 - W, Y0 - H, 2 * W, 2 * H, Floor);
    for (int I = -9; I <= 9; ++I) Rect(X0 + I * 48, Y0 - H, 1, 2 * H, Grid);
    for (int I = -4; I <= 4; ++I) Rect(X0 - W, Y0 + I * 48, 2 * W, 1, Grid);
    for (int I = -8; I <= 8; ++I) Rect(X0 - 1, Y0 + I * 24 - 6, 2, 12, Dim);
    Ring(X0, Y0, 73, Dim, 1.5f);
    const double Now = GetWorld()->GetTimeSeconds();
    for (int Side : {-1, 1})
    {
        const float X = X0 + Side * 860.f * Unit;
        const bool bCurrent = bLive && Board.Gate().Y * Side > 0.;
        const auto GateColor = PC->bPending ? Mine : Text;
        Ring(X, Y0, CrosslineRelay::Radius * Unit, bCurrent ? GateColor : Grid, bCurrent ? 4.f : 2.f);
        if (bCurrent)
        {
            Ring(X, Y0, 88.f + 5.f * FMath::Sin(float(Now) * 4.f), Dim, 1.f);
            Label(TEXT("抵达后按 E"), X, Y0 - 125.f, 19, Text, .5f);
        }
        Label(Side > 0 ? TEXT("B") : TEXT("A"), X, Y0 - 24.f, 46, bCurrent ? GateColor : Dim, .5f);
    }
    for (auto* Item : TActorRange<ACrosslineRelayRunner>(GetWorld()))
    {
        const auto* Player = Item->GetPlayerState<ACrosslineRelayPlayer>();
        if (!Player || !Player->Lane) continue;
        const auto Position = Item->GetActorLocation();
        const float X = X0 + Unit * float(Position.Y), Y = Y0 - Unit * float(Position.X);
        const FLinearColor Tint = Player->Lane == 1 ? Mint : Amber;
        const auto Velocity = Item->GetVelocity();
        if (Player->bSprinting)
            DrawLine(Ox + X * Scale, Oy + Y * Scale, Ox + (X - .06f * Velocity.Y) * Scale,
                Oy + (Y + .06f * Velocity.X) * Scale, Tint, 4.f * Scale);
        if (Player == Member) Ring(X, Y, 23.f, Text, 1.5f);
        Ring(X, Y, 8.5f, Tint, 17.f);
        const float TagY = Y < 150.f ? Y + 28.f : Y - 49.f;
        Rect(X - 16.f, TagY, 32.f, 21.f, Base);
        Label(Player->Lane == 1 ? TEXT("01") : TEXT("02"), X, TagY + 1.f, 18, Tint, .5f);
    }
    if (!bLive)
    {
        Rect(240, 250, 620, 122, Base);
        const bool bWait = Board.Phase == ERelayPhase::Waiting;
        const FString Winner = Board.Mint == Board.Amber ? TEXT("平局") :
            (Board.Mint > Board.Amber ? TEXT("薄荷绿 获胜") : TEXT("琥珀橙 获胜"));
        Label(bWait ? TEXT("等待另一名选手") : Winner, 550, 272, 32, Text, .5f);
        Label(bWait ? TEXT("双方就绪后开始 60 秒接力赛") : TEXT("倒计时结束后自动开始下一场"), 550, 323, 19, Dim, .5f);
    }
    Rect(70, 553, 215, 7, Grid);
    Rect(70, 553, 2.15f * FMath::Min<int32>(100, Member->Reserve), 7, Member->bExhausted ? Error : Mine);
    Label(Member->bExhausted ? TEXT("体力恢复中") : TEXT("体力"), 70, 574, 19, Mine);
    Label(FString::Printf(TEXT("%u"), Member->Reserve), 285, 574, 19, Text, 1);
    Label(TEXT("WASD  移动       V  冲刺       E  接力"), 550, 578, 21, Text, .5f);
    Label(TEXT("先进入亮圈并接力得 1 分，下一圈在对侧"), 550, 610, 16, Dim, .5f);
    const bool bReceipt = Now - PC->DecisionAt < 1.5;
    const bool bOK = PC->LastDecision == ERelayDecision::Accepted;
    const FString Notice = PC->bPending ? TEXT("等待确认") : !bReceipt ? TEXT("服务端裁决") :
        bOK ? TEXT("接力成功  +1") : PC->LastDecision == ERelayDecision::TooFar ? TEXT("未进入亮圈") : TEXT("请求已失效");
    Label(Notice, 1030, 549, 22, !PC->bPending && bReceipt && !bOK ? Error : Text, 1);
    Label(FString::Printf(TEXT("RPC   %.0f ms"), PC->TripMs), 1030, 582, 17, Dim, 1);

}
