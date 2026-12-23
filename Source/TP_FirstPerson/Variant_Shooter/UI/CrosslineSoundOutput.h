#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "AudioMixerBlueprintLibrary.h"
#include "CrosslineSoundOutput.generated.h"

// Output is owned by UE's mixer, not by Windows settings. Keep choices session-local.
UCLASS()
class UCrosslineSoundOutput final : public UWorldSubsystem
{
    GENERATED_BODY()
public:
    void Refresh();
    void Next();
    void Preview();
    bool CanCycle() const {return !Busy && Devices.Num()>1;}
    bool Ready() const {return !Busy && !Devices.IsEmpty();}
    FText Label() const {return FText::FromString(Title);}
    FText Message() const {return FText::FromString(Status);}
    virtual void Deinitialize() override;
private:
    UFUNCTION() void ReadDevices(const TArray<FAudioOutputDeviceInfo>& AvailableDevices);
    UFUNCTION() void ReadCurrent(const FString& CurrentDevice);
    void FinishQuery();
    UFUNCTION() void OnChange(const FSwapAudioOutputResult& SwapResult);
    void Query();
    void Timeout();
    TArray<FAudioOutputDeviceInfo> Devices;
    int32 Current=INDEX_NONE;
    FString Title=TEXT("未检测到输出设备"),Status,Requested;
    FTimerHandle TimeoutHandle,Poll;
    bool Busy=false;
};
