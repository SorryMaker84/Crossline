#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "CrosslineBriefingSubsystem.generated.h"

class SBox;
class UGameViewportClient;
class UTexture2D;
struct FStreamableHandle;

// The optional menu photo belongs to one world. A missing photo must never block input.
UCLASS()
class TP_FIRSTPERSON_API UCrosslineBriefingSubsystem final : public UWorldSubsystem
{
    GENERATED_BODY()
public:
    void Attach(const TSharedRef<SBox>& Target);
    virtual void Deinitialize() override;
    bool HasPhoto() const { return bInstalled; }
    bool IsPending() const { return Pending.IsValid(); }
    UTexture2D* ResolveMistMask(bool bPrewarm=false);

private:
    void WarmMistMask();
    UPROPERTY(Transient)
    TObjectPtr<UTexture2D> MistMask;
    int32 MistMaskRequests=0;
    int32 MistMaskBuilds=0;
    void FinishLoad();
    void WarmFirstView();
    void ReportFirstView();
    void BeginViewportDraw();
    void EndViewportDraw();
    void UnbindViewport();
    TWeakObjectPtr<UGameViewportClient> MenuViewport;
    TWeakObjectPtr<UTexture2D> Cover;
    FDelegateHandle BeginDrawHandle, EndDrawHandle;
    bool bOwnsDrawOverride=false;
    bool bWasCovered=false;
    TSharedPtr<FStreamableHandle> FirstView;
    TWeakPtr<SBox> Host;
    TSharedPtr<FStreamableHandle> Pending;
    bool bInstalled=false;
};
