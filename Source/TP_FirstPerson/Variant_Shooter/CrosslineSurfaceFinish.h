#pragma once
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInterface.h"
#include "UObject/SoftObjectPtr.h"

// Optional visual only. Call once after the FIRST PERSON mesh assigned, never on Tick or third-person mesh.
// Remove the call to revert; authored UE and template assets remain untouched.
namespace CrosslineSurfaceFinish
{
inline bool Apply(USkeletalMeshComponent* View)
{
    if(!View || !IsValid(View->GetSkeletalMeshAsset()))return false;
    const FName MeshName=View->GetSkeletalMeshAsset()->GetFName();
    static const FName Rifle(TEXT("SKM_Rifle")),Pistol(TEXT("SKM_Pistol"));
    static const FName OriginalRifle(TEXT("M_Rifle")),OriginalPistol(TEXT("MI_Weapon_Pistol"));
    const bool RifleSkin=MeshName==Rifle;
    if(!RifleSkin && MeshName!=Pistol)return false;

    static TSoftObjectPtr<UMaterialInterface> RifleCoating(FSoftObjectPath(TEXT("/Game/Crossline/SurfaceFinish/M_CL_Transfer_Rifle.M_CL_Transfer_Rifle")));
    static TSoftObjectPtr<UMaterialInterface> PistolCoating(FSoftObjectPath(TEXT("/Game/Crossline/SurfaceFinish/M_CL_Transfer_Pistol.M_CL_Transfer_Pistol")));
    const FName AlreadySet=RifleSkin?FName(TEXT("M_CL_Transfer_Rifle")):FName(TEXT("M_CL_Transfer_Pistol"));
    const FName Role=RifleSkin?OriginalRifle:OriginalPistol;
    int32 MatIndex=INDEX_NONE;
    for(int32 Slot=0;Slot<View->GetNumMaterials();++Slot)
    {
        const auto* Existing=View->GetMaterial(Slot);
        if(!Existing)continue;
        if(Existing->GetFName()==AlreadySet)return true;
        if(Existing->GetFName()!=Role)continue;
        if(MatIndex!=INDEX_NONE)return false; // ambiguous layout, safe no-op
        MatIndex=Slot;
    }
    if(MatIndex==INDEX_NONE)return false; // don't overwrite new art, effects, or unfamiliar slots
    auto* Replacement=(RifleSkin?RifleCoating:PistolCoating).LoadSynchronous();
    if(!Replacement)return false;
    View->SetMaterial(MatIndex,Replacement);
    return View->GetMaterial(MatIndex)==Replacement;
}
}
