#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CrosslinePlantedDevice.generated.h"

class UMaterialInstanceDynamic;
class USoundAttenuation;
class UStaticMeshComponent;

/** Transfer 07 competition clock. The actor origin is the ground under the case. */
UCLASS()
class TP_FIRSTPERSON_API ACrosslinePlantedDevice : public AActor
{
    GENERATED_BODY()

public:
    ACrosslinePlantedDevice();
    void BeginCountdown(float Seconds);
    void Resolve(bool bDetonated);

protected:
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
    enum class EClockSound : uint8 { Beat, TimeUp, Disarmed };

    void UpdateCountdownDisplay();
    void SetDigits(int32 Seconds);
    void Pulse();
    void DimLamp();
    void SetLamp(const FLinearColor& Color);
    void PlayClockSound(EClockSound Cue);
    void ClearClockTimers();

    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Digits;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> TopLamp;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> FrontLamp;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> LampMaterial;
    UPROPERTY() TObjectPtr<USoundAttenuation> ClockAttenuation;

    double DisplayDeadline = 0.;
    float InitialSeconds = 0.f;
    bool bStarted = false;
    bool bResolved = false;
    FTimerHandle DigitTimer;
    FTimerHandle PulseTimer;
    FTimerHandle DimTimer;
};
