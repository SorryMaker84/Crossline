#include "UI/CrosslineSoundOutput.h"
#include "CrosslineRoundAudio.h"
#include "Engine/World.h"
#include "TimerManager.h"

void UCrosslineSoundOutput::Refresh()
{
    if(Busy)return;
    if(!GetWorld()->bAllowAudioPlayback || GetWorld()->WorldType!=EWorldType::Game)
    {
        Status=TEXT("请在独立游戏中开启声音");
        return;
    }
    Busy=true;
    Status=TEXT("查找设备中");
    GetWorld()->GetTimerManager().SetTimer(TimeoutHandle,this,&UCrosslineSoundOutput::Timeout,4.f,false);
    Query();
}
void UCrosslineSoundOutput::Query()
{
    FOnAudioOutputDevicesObtained Callback;
    Callback.BindDynamic(this,&UCrosslineSoundOutput::ReadDevices);
    UAudioMixerBlueprintLibrary::GetAvailableAudioOutputDevices(this,Callback);
}
void UCrosslineSoundOutput::ReadDevices(const TArray<FAudioOutputDeviceInfo>& AvailableDevices)
{
    if(!Busy)return;
    Devices=AvailableDevices;
    Current=Devices.IndexOfByPredicate([](const FAudioOutputDeviceInfo& D){return D.bIsCurrentDevice!=0;});
    // UE 5.8's Windows device cache can return an unmarked list.
    if(Current==INDEX_NONE && !Devices.IsEmpty())
    {
        FOnMainAudioOutputDeviceObtained Callback;
        Callback.BindDynamic(this,&UCrosslineSoundOutput::ReadCurrent);
        UAudioMixerBlueprintLibrary::GetCurrentAudioOutputDeviceName(this,Callback);
        return;
    }
    FinishQuery();
}
void UCrosslineSoundOutput::ReadCurrent(const FString& CurrentDevice)
{
    if(!Busy)return;
    Current=Devices.IndexOfByPredicate([&](const FAudioOutputDeviceInfo& D){return D.Name==CurrentDevice;});
    FinishQuery();
}
void UCrosslineSoundOutput::FinishQuery()
{
    if(!Requested.IsEmpty() && (!Devices.IsValidIndex(Current) || Devices[Current].DeviceId!=Requested))
    {
        GetWorld()->GetTimerManager().SetTimer(Poll,this,&UCrosslineSoundOutput::Query,.25f,false);
        return;
    }
    Busy=false;
    const bool Switched=!Requested.IsEmpty();
    Requested.Reset();
    GetWorld()->GetTimerManager().ClearTimer(TimeoutHandle);
    Title=Devices.IsValidIndex(Current)?Devices[Current].Name:Devices.IsEmpty()?TEXT("没有可用的输出设备"):TEXT("系统默认设备");
    Status=Devices.Num()>1?TEXT("仅本次运行，切换后可试听"):TEXT("仅检测到一个输出设备");
    UE_LOG(LogTemp,Display,TEXT("CROSSLINE_OUTPUT devices=%d current=%d switched=%d"),Devices.Num(),Current,Switched);
}
void UCrosslineSoundOutput::Next()
{
    if(!CanCycle())return;
    Busy=true;
    Status=TEXT("正在切换");
    Requested=Devices[(Current+1)%Devices.Num()].DeviceId;
    GetWorld()->GetTimerManager().SetTimer(TimeoutHandle,this,&UCrosslineSoundOutput::Timeout,4.f,false);
    FOnCompletedDeviceSwap Callback;
    Callback.BindDynamic(this,&UCrosslineSoundOutput::OnChange);
    UAudioMixerBlueprintLibrary::SwapAudioOutputDevice(this,Requested,Callback);
}
void UCrosslineSoundOutput::OnChange(const FSwapAudioOutputResult& SwapResult)
{
    if(!Busy || Requested!=SwapResult.RequestedDeviceId)return;
    if(SwapResult.Result==ESwapAudioOutputDeviceResultState::Failure){Timeout();return;}
    // Request acceptance doesn't prove that the mixer opened the new output.
    GetWorld()->GetTimerManager().SetTimer(Poll,this,&UCrosslineSoundOutput::Query,.25f,false);
}
void UCrosslineSoundOutput::Preview()
{
    if(!Ready())return;
    CrosslineRoundAudio::PlayContact(this,CrosslineRoundAudio::EContact::Elimination);
    Status=TEXT("试听中 · 击败提示音");
}
void UCrosslineSoundOutput::Timeout()
{
    GetWorld()->GetTimerManager().ClearTimer(Poll);
    GetWorld()->GetTimerManager().ClearTimer(TimeoutHandle);
    Busy=false;
    Requested.Reset();
    Status=TEXT("未确认设备，请重新打开设置");
}
void UCrosslineSoundOutput::Deinitialize()
{
    Busy=false;
    GetWorld()->GetTimerManager().ClearTimer(Poll);
    GetWorld()->GetTimerManager().ClearTimer(TimeoutHandle);
    Super::Deinitialize();
}
