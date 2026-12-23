#pragma once

#include "Engine/DeveloperSettings.h"
#include "CrosslineSprintSettings.generated.h"

/** Movement tuning for the playable Crossline character, editable under Project Settings > Game. */
UCLASS(Config=Game, DefaultConfig, meta=(DisplayName="Crossline Sprint"))
class TP_FIRSTPERSON_API UCrosslineSprintSettings : public UDeveloperSettings
{
    GENERATED_BODY()

public:
    virtual FName GetCategoryName() const override { return TEXT("Game"); }

    UPROPERTY(Config, EditAnywhere, Category="Movement", meta=(ClampMin="1", Units="cm/s"))
    float SprintSpeed = 440.f;

    UPROPERTY(Config, EditAnywhere, Category="Stamina", meta=(ClampMin="1"))
    float MaxStamina = 100.f;

    UPROPERTY(Config, EditAnywhere, Category="Stamina", meta=(ClampMin="0.1", ToolTip="Stamina spent per second while sprinting."))
    float DrainPerSecond = 25.f;

    UPROPERTY(Config, EditAnywhere, Category="Stamina", meta=(ClampMin="0.1", ToolTip="Stamina restored per second while resting."))
    float RecoveryPerSecond = 20.f;
};
