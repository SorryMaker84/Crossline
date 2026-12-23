#pragma once

#include "CoreMinimal.h"

// The prefetcher and the fallback loader must agree on both halves of each pose.
namespace CrosslineViewAssets
{
    inline constexpr const TCHAR* Arms=TEXT("/Game/XL_FPSPack/Player/Mesh/Skins/Base_Skin/SK_Base_Skin.SK_Base_Skin");
    inline constexpr const TCHAR* Prop=TEXT("/Game/XL_FPSPack/Weapons/MCX-VIRTUS/SK_MCX-VIRTUS.SK_MCX-VIRTUS");
    inline constexpr const TCHAR* Actions[]={TEXT("Idle"),TEXT("Reload"),TEXT("Reload_Empty")};

    inline FString Clip(const TCHAR* Lane,const TCHAR* Action)
    {
        const FString Name=FString::Printf(TEXT("%s_MCX-VIRTUS_%s"),Lane,Action);
        return FString::Printf(TEXT("/Game/XL_FPSPack/Weapons/MCX-VIRTUS/Animation/%s/%s.%s"),Lane,*Name,*Name);
    }

    inline TArray<FSoftObjectPath> Paths()
    {
        TArray<FSoftObjectPath> Result;
        Result.Emplace(Arms);
        Result.Emplace(Prop);
        for(const TCHAR* Action:Actions)
        {
            Result.Emplace(Clip(TEXT("Player"),Action));
            Result.Emplace(Clip(TEXT("Weapon"),Action));
        }
        return Result;
    }
}
