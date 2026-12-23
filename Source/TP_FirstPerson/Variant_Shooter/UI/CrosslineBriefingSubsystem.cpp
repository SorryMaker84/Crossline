#include "UI/CrosslineBriefingSubsystem.h"
#include "Animation/CrosslineViewAssets.h"
#include "ShooterGameMode.h"
#include "Engine/AssetManager.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StreamableManager.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Misc/App.h"
#include "TimerManager.h"
#include "Slate/DeferredCleanupSlateBrush.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBox.h"

void UCrosslineBriefingSubsystem::Attach(const TSharedRef<SBox>& Target)
{
    UnbindViewport();
    if (Pending) Pending->CancelHandle();
    Pending.Reset();
    Host=Target;
    bInstalled=false;
    WarmFirstView();
    const FSoftObjectPath Path(GetWorld()->GetMapName().EndsWith(TEXT("SaffronSquare"))
        ?TEXT("/Game/Crossline/Art/Briefing/T_SaffronSquare.T_SaffronSquare")
        :TEXT("/Game/Crossline/Art/Briefing/T_CrosslineDusk.T_CrosslineDusk"));
    Pending=UAssetManager::GetStreamableManager().RequestAsyncLoad(
        Path, FStreamableDelegate::CreateUObject(this,&UCrosslineBriefingSubsystem::FinishLoad));
    if (!Pending) UE_LOG(LogTemp,Warning,TEXT("Crossline: no briefing art handle, keeping live scene"));
}

void UCrosslineBriefingSubsystem::WarmFirstView()
{
    if (FirstView || GetWorld()->GetNetMode()!=NM_Standalone) return;
    // Hold one active handle across Pawn replacement. Input never waits for this delegate.
    FirstView=UAssetManager::GetStreamableManager().RequestAsyncLoad(
        CrosslineViewAssets::Paths(),FStreamableDelegate::CreateUObject(this,&UCrosslineBriefingSubsystem::ReportFirstView));
}

void UCrosslineBriefingSubsystem::ReportFirstView()
{
    if (!FirstView) return;
    const TArray<FSoftObjectPath> Paths=CrosslineViewAssets::Paths();
    int32 Count=0;
    for (const FSoftObjectPath& Path:Paths) if (IsValid(Path.ResolveObject())) ++Count;
    UE_LOG(LogTemp,Display,TEXT("CROSSLINE_FIRST_VIEW prefetch=on ready=%d/%d"),Count,Paths.Num());
}

void UCrosslineBriefingSubsystem::FinishLoad()
{
    check(IsInGameThread());
    const TSharedPtr<SBox> Target=Host.Pin();
    if (Target && Pending)
    {
        if (auto* Texture=Cast<UTexture2D>(Pending->GetLoadedAsset()))
        {
            // Keep the texture reachable while Slate owns the image, including deferred paint.
            // A first editor load can expose a square streaming placeholder while the
            // real texture builds. Give ScaleToFill the authored aspect from frame one.
            const auto Brush=FDeferredCleanupSlateBrush::CreateBrush(Texture,FVector2f(1672.f,941.f));
            Target->SetContent(SNew(SImage).Image_Lambda([Brush]{ return Brush->GetSlateBrush(); }));
            bInstalled=true;
            UE_LOG(LogTemp,Display,TEXT("CROSSLINE_BRIEFING_ASYNC asset=%s"),*Texture->GetName());
            UWorld* World=GetWorld();
            auto* Viewport=World->GetGameViewport();
            bool bOptimize=World->WorldType==EWorldType::Game && World->GetNetMode()==NM_Standalone
                && Viewport && Viewport->GetWorld()==World;
            if (bOptimize)
            {
                Cover=Texture;
                MenuViewport=Viewport;
                BeginDrawHandle=Viewport->OnBeginDraw().AddUObject(this,&UCrosslineBriefingSubsystem::BeginViewportDraw);
                EndDrawHandle=Viewport->OnEndDraw().AddUObject(this,&UCrosslineBriefingSubsystem::EndViewportDraw);
            }
        }
        else UE_LOG(LogTemp,Warning,TEXT("Crossline: missing briefing art, keeping live scene"));
    }
    Pending.Reset();
}

void UCrosslineBriefingSubsystem::BeginViewportDraw()
{
    // Check the phase *after* input, immediately before drawing. Only the full
    // screen menu covers the scene. Buy, pause, fallback and travel need it.
    UGameViewportClient* Viewport=MenuViewport.Get();
    UWorld* World=GetWorld();
    const auto* Mode=World ? World->GetAuthGameMode<AShooterGameMode>() : nullptr;
    const auto* Instance=World ? World->GetGameInstance() : nullptr;
    bool bCovered=Mode && Mode->IsFrontEnd() && Viewport && Viewport->GetWorld()==World
        && Instance && Instance->GetNumLocalPlayers()==1 && !Viewport->bDisableWorldRendering;
    if (bCovered)
    {
        // Async load completion alone does not guarantee a drawable texture or
        // a laid-out Slate host. Never wait for either on the game thread.
        auto* Texture=Cover.Get();
        const TSharedPtr<SBox> Box=Host.Pin();
        bCovered=Texture && Texture->GetResource() && !Texture->HasPendingInitOrStreaming()
            && Box && Box->GetCachedGeometry().GetLocalSize().X>0.f;
#if WITH_EDITOR
        bCovered=bCovered && !Texture->IsDefaultTexture();
#endif
    }
    if (bCovered)
    {
        Viewport->bDisableWorldRendering=true;
        bOwnsDrawOverride=true;
    }
    if (bCovered!=bWasCovered)
    {
        bWasCovered=bCovered;
        // Let Slate present the photo before any optional texture work.
        if (bCovered && !MistMask)
            World->GetTimerManager().SetTimerForNextTick(this,&UCrosslineBriefingSubsystem::WarmMistMask);
        UE_LOG(LogTemp,Display,TEXT("CROSSLINE_MENU_RENDER world=%s reason=%s"),
            bCovered?TEXT("off"):TEXT("on"),bCovered?TEXT("opaque_photo"):TEXT("scene"));
    }
}

void UCrosslineBriefingSubsystem::WarmMistMask()
{
    UWorld* World=GetWorld();
    const auto* Mode=World ? World->GetAuthGameMode<AShooterGameMode>() : nullptr;
    if (!MistMask && bWasCovered && Mode && Mode->IsFrontEnd() && FApp::CanEverRender())
        ResolveMistMask(true);
}

void UCrosslineBriefingSubsystem::EndViewportDraw()
{
    // Restore only our own override. A viewport outlives its world's subsystem.
    if (!bOwnsDrawOverride) return;
    if (auto* Viewport=MenuViewport.Get()) Viewport->bDisableWorldRendering=false;
    bOwnsDrawOverride=false;
}

void UCrosslineBriefingSubsystem::UnbindViewport()
{
    EndViewportDraw();
    if (auto* Viewport=MenuViewport.Get())
    {
        Viewport->OnBeginDraw().Remove(BeginDrawHandle);
        Viewport->OnEndDraw().Remove(EndDrawHandle);
    }
    BeginDrawHandle.Reset();
    EndDrawHandle.Reset();
    MenuViewport.Reset();
    Cover.Reset();
    bWasCovered=false;
}

void UCrosslineBriefingSubsystem::Deinitialize()
{
    UnbindViewport();
    MistMask=nullptr;
    if (FirstView) FirstView->CancelHandle();
    FirstView.Reset();
    if (Pending) Pending->CancelHandle();
    Pending.Reset();
    Host.Reset();
    bInstalled=false;
    Super::Deinitialize();
}
