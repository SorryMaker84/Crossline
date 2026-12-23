#include "UI/CrosslineQuality.h"

#include "Engine/World.h"
#include "Framework/CrosslineMatchState.h"
#include "GameFramework/GameUserSettings.h"
#include "HAL/IConsoleManager.h"
#include "Misc/ConfigCacheIni.h"
#include "Scalability.h"
#include "ShooterGameMode.h"

namespace CrosslineQuality
{
    namespace
    {
        using FLevels = Scalability::FQualityLevels;
        struct FGroup
        {
            const TCHAR* Name;
            int32 FLevels::*Field;
            int32 Smooth;
        };

        // Original Windows profile uses Epic (3). Keep GI and exposure active
        // in both modes. Never change screen percentage, AA or texture detail.
        constexpr FGroup Groups[] = {
            {TEXT("sg.ShadowQuality"), &FLevels::ShadowQuality, 1},
            {TEXT("sg.GlobalIlluminationQuality"), &FLevels::GlobalIlluminationQuality, 2},
            {TEXT("sg.ReflectionQuality"), &FLevels::ReflectionQuality, 1},
            {TEXT("sg.PostProcessQuality"), &FLevels::PostProcessQuality, 2},
            {TEXT("sg.EffectsQuality"), &FLevels::EffectsQuality, 2},
        };

        EPreset Identify(const FLevels& Levels)
        {
            bool bOriginal=true, bSmooth=true;
            for(const auto& Group:Groups)
            {
                bOriginal &= Levels.*Group.Field==3;
                bSmooth &= Levels.*Group.Field==Group.Smooth;
            }
            return bOriginal?EPreset::Fidelity:bSmooth?EPreset::Smooth:EPreset::Custom;
        }
    }

    EPreset Current()
    {
        return Identify(Scalability::GetQualityLevels());
    }

    bool Apply(AShooterGameMode& Mode, EPreset Choice)
    {
        const UWorld* World=Mode.GetWorld();
        const auto* State=World?World->GetGameState<ACrosslineGameState>():nullptr;
        auto* Settings=UGameUserSettings::GetGameUserSettings();
        if(!State || World->WorldType!=EWorldType::Game || World->GetNetMode()!=NM_Standalone ||
           World->GetAuthGameMode()!=&Mode || State->GetMatch().Phase!=ECrossPhase::Menu ||
           (Choice!=EPreset::Fidelity && Choice!=EPreset::Smooth) ||
           !Settings || !GConfig || GConfig->AreFileOperationsDisabled() || GGameUserSettingsIni.IsEmpty())
        {
            UE_LOG(LogTemp,Display,TEXT("CROSSLINE_QUALITY applied=0 saved=0 reason=unavailable"));
            return false;
        }

        const FLevels Before=Scalability::GetQualityLevels();
        FLevels Requested=Before;
        for(const auto& Group:Groups)
        {
            const auto* Variable=IConsoleManager::Get().FindConsoleVariable(Group.Name);
            if(!Variable || (Variable->GetFlags() & ECVF_SetByMask)>ECVF_SetByScalability)
            {
                UE_LOG(LogTemp,Display,TEXT("CROSSLINE_QUALITY applied=0 saved=0 reason=override group=%s"),Group.Name);
                return false;
            }
            Requested.*Group.Field=Choice==EPreset::Smooth?Group.Smooth:3;
        }

        // ApplyNonResolutionSettings would also reset the frame cap and VSync.
        // Use the same scalability API without forcing over console priorities.
        Scalability::SetQualityLevels(Requested);
        const FLevels Active=Scalability::GetQualityLevels();
        if(Identify(Active)!=Choice)
        {
            Scalability::SetQualityLevels(Before);
            UE_LOG(LogTemp,Display,TEXT("CROSSLINE_QUALITY applied=0 saved=0 reason=readback"));
            return false;
        }

        // Keep the GameUserSettings cache coherent. Only persist these five
        // keys in the section loaded by UE before game startup.
        for(const auto& Group:Groups)
        {
            Settings->ScalabilityQuality.*Group.Field=Active.*Group.Field;
            GConfig->SetInt(TEXT("ScalabilityGroups"),Group.Name,Active.*Group.Field,GGameUserSettingsIni);
        }
        const bool bSaved=GConfig->Flush(false,GGameUserSettingsIni);
        UE_LOG(LogTemp,Display,TEXT("CROSSLINE_QUALITY applied=1 saved=%d preset=%s shadows=%d gi=%d reflection=%d post=%d effects=%d"),
            bSaved,Choice==EPreset::Smooth?TEXT("Smooth"):TEXT("Fidelity"),Active.ShadowQuality,
            Active.GlobalIlluminationQuality,Active.ReflectionQuality,Active.PostProcessQuality,Active.EffectsQuality);
        return bSaved;
    }
}
