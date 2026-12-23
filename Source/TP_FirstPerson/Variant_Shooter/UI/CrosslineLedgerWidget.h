#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "CrosslineLedgerWidget.generated.h"

class ACrosslineGameState;
class UFont;
class UVerticalBox;
class UTextBlock;

// Native UMG child hosted inside the final Slate card. No polling or binding on Tick.
UCLASS()
class TP_FIRSTPERSON_API UCrosslineLedgerWidget final : public UUserWidget
{
    GENERATED_BODY()
public:
    void UseFont(UFont* InFont) { Typeface=InFont; }
    int32 GetDisplayedRounds() const { return DisplayedRounds; }
    int32 GetDisplayedClosing() const { return DisplayedClosing; }
protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;
private:
    UFUNCTION() void RefreshLedger();
    UTextBlock* MakeText(const FString& Value, int32 Size, const FLinearColor& Color, bool bCentered=false);
    UPROPERTY(Transient) TObjectPtr<UFont> Typeface;
    UPROPERTY(Transient) TObjectPtr<UVerticalBox> Rows;
    TWeakObjectPtr<ACrosslineGameState> Observed;
    int32 DisplayedRounds=0;
    int32 DisplayedClosing=0;
};
