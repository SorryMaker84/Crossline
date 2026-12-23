#include "ShooterCharacter.h"
#include "ShooterGameMode.h"
#include "ShooterNPC.h"
#include "ShooterWeapon.h"
#include "CrosslineWeaponFeedback.h"
#include "CrosslineGadget.h"
#include "CrosslineGripMesh.h"
#include "Animation/AnimInstance.h"
#include "Animation/CrosslineViewAssets.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "CrosslineSurfaceFinish.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/SceneComponent.h"
#include "Animation/AnimSequence.h"
#include "UObject/UObjectGlobals.h"
#include "Engine/SkeletalMesh.h"
#include "Math/RotationMatrix.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/DamageType.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Controller.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"
#include "TimerManager.h"

namespace
{
    constexpr int32 IdleClip = 0;
    int32 RifleReloadClip(int32 Ammo) { return Ammo == 0 ? 2 : 1; }
    constexpr double DrawTime=.21, SlashTime=.47;
    constexpr float ReloadTime=1.25f;
    float Pulse(double Now,double Start,double Length)
    {
        const double U=(Now-Start)/Length;
        return U>0 && U<1 ? static_cast<float>(FMath::Sin(UE_DOUBLE_PI*U)) : 0.f;
    }
}
void AShooterCharacter::CrossEnsureViewMount()
{
    if(CrossViewMount)return;
    CrossViewMount=NewObject<USceneComponent>(this,TEXT("CrosslineViewmodelMount"));
    CrossViewMount->SetupAttachment(GetFirstPersonCameraComponent());
    CrossViewMount->SetRelativeLocation(CrossViewPosition);
    CrossViewMount->RegisterComponent();

    // Keep the threaded glove normals, masks and lighting of the template. Only
    // the player's own first-person mesh receives this matte finish.
    auto* ViewArms=GetFirstPersonMesh();
    for(int32 Slot=0;Slot<ViewArms->GetNumMaterials();++Slot)
    {
        if(auto* Finish=ViewArms->CreateDynamicMaterialInstance(Slot))
        {
            Finish->SetVectorParameterValue(TEXT("Paint Tint"),FLinearColor(.12f,.16f,.18f,1.f));
            Finish->SetScalarParameterValue(TEXT("MetalPaintMetallic"),0.f);
            Finish->SetScalarParameterValue(TEXT("MetalPaintRoughness"),.83f);
        }
    }
}
void AShooterCharacter::CrossAttachViewGun(AShooterWeapon* Gun)
{
    if(!IsValid(Gun))return;
    CrossEnsureViewMount();
    auto* GunViewMesh=Gun->GetFirstPersonMesh();
    if(!GunViewMesh)return;
    if(!GunViewMesh->GetSkeletalMeshAsset() && Gun->GetThirdPersonMesh()) GunViewMesh->SetSkeletalMeshAsset(Gun->GetThirdPersonMesh()->GetSkeletalMeshAsset());
    if(!GunViewMesh->GetSkeletalMeshAsset())return;
    const bool bSurfaceFinish=CrosslineSurfaceFinish::Apply(GunViewMesh);
    UE_LOG(LogTemp,Display,TEXT("CROSSLINE_SURFACE_FINISH %s applied=%d"),*GetNameSafe(GunViewMesh->GetSkeletalMeshAsset()),bSurfaceFinish);
    // The original template snaps its weapon origin to HandGrip_R. Preserve that authored pivot.
    // Orient the viewmodel from its real muzzle socket, independent of mannequin animation retargeting.
    const FVector Muzzle=GunViewMesh->GetSocketTransform(TEXT("Muzzle"),RTS_Component).GetLocation();
    const FVector Axis=Muzzle.GetSafeNormal2D();
    FQuat AssetBasis=FQuat::Identity;
    if(GunViewMesh->DoesSocketExist(TEXT("Muzzle"))&&!Axis.IsNearlyZero())
    {
        const FVector Up=FMath::Abs(Axis.Z)<.95?FVector::UpVector:FVector::RightVector;
        AssetBasis=FRotationMatrix::MakeFromXZ(Axis,Up).ToQuat().Inverse();
    }
    GunViewMesh->AttachToComponent(CrossViewMount,FAttachmentTransformRules::SnapToTargetNotIncludingScale);
    GunViewMesh->SetRelativeRotation(AssetBasis); GunViewMesh->SetRelativeScale3D(FVector(.86)); GunViewMesh->SetHiddenInGame(false); GunViewMesh->SetVisibility(true);
    UE_LOG(LogTemp,Display,TEXT("CROSSLINE_VIEWMODEL asset=%s muzzle=%s"),*GetNameSafe(GunViewMesh->GetSkeletalMeshAsset()),*Muzzle.ToCompactString());
}

void AShooterCharacter::CrossEquip(TSubclassOf<AShooterWeapon> Pistol,TSubclassOf<AShooterWeapon> Rifle)
{
    // One-shot handoff from the purchase overlay. Keep translation on the animated
    // head, but never inherit head twist in the gameplay camera / crosshair.
    if(AController* PC=GetController(); PC&&PC->IsLocalPlayerController())
    {
        auto* Camera=GetFirstPersonCameraComponent();
        const auto* Start=PC->StartSpot.Get();
        const FRotator SpawnView(0.,Start?Start->GetActorRotation().Yaw:GetActorRotation().Yaw,0.);
        PC->SetControlRotation(SpawnView);
        Camera->SetAbsolute(false,true,false);
        Camera->bUsePawnControlRotation=true;
        Camera->SetWorldRotation(SpawnView);
    }
    CrossSetGameplayInput(true);
    MaxHP=100; CurrentHP=100; CrossInitializeUtilities();
    OnDamaged.Broadcast(1.f);
    if(Pistol){AddWeaponClass(Pistol);CrossPistol=FindWeaponOfType(Pistol);}
    if(Rifle){AddWeaponClass(Rifle);CrossRifle=FindWeaponOfType(Rifle);}
    CrossSelect(Rifle?1:2);
}
bool AShooterCharacter::CrossAllowed() const
{
    const auto* Mode=GetWorld()->GetAuthGameMode<AShooterGameMode>();
    return Mode && Mode->CanFight() && !IsDead();
}
void AShooterCharacter::CrossBeginPlanting()
{
    DoStopFiring();
    GetWorldTimerManager().ClearTimer(CrossReloadTimer);
    GetCrossSprint()->StopSprint();
}

bool AShooterCharacter::CrossIsPlanting() const
{
    const auto* Mode = GetWorld()->GetAuthGameMode<AShooterGameMode>();
    return Mode && Mode->IsPlantingObjective();
}
void AShooterCharacter::CrossSelect(int32 Slot)
{
    if(Slot<1 || Slot>4 || (Slot==1&&!IsValid(CrossRifle)) || (Slot==2&&!IsValid(CrossPistol)) || (Slot==4 && CrossSelectedUtilityCharges()==0)) return;
    AShooterWeapon* Next=Slot==1?CrossRifle.Get():Slot==2?CrossPistol.Get():nullptr;
    CrossUtilityNoticeUntil=-1.; // Explicit valid selection acknowledges the previous refusal.
    if(Slot==1 || Slot==2)CrossLastFirearmSlot=Slot;
    if(Slot==CrossSlot && CurrentWeapon==Next)return;
    ClearRifleView();
    if(auto* Grip=Cast<UCrosslineGripMesh>(GetFirstPersonMesh()))Grip->InvalidateMount();
    GetWorldTimerManager().ClearTimer(CrossReloadTimer);
    if(IsValid(CurrentWeapon)) CurrentWeapon->DeactivateWeapon();
    CurrentWeapon=Next; CrossSlot=Slot; EquipAt=GetWorld()->GetTimeSeconds()+DrawTime;
    if(CurrentWeapon){CurrentWeapon->ActivateWeapon(PlayerTag);CrossAttachViewGun(CurrentWeapon);}
    else if(CrossSlot==3) CrossWeaponFeedback::Play(this,ECrossWeaponCue::Equip);
    CrossEnsureViewMount();
    if(!CrossBlade)
    {
        auto Build=[this](const TCHAR* Name,const TCHAR* Shape,FVector Location,FVector Scale,FLinearColor Tint)
        {
            auto* M=NewObject<UStaticMeshComponent>(this,FName(Name));
            M->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,Shape));
            if(auto* Mat=LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
                if(auto* Mi=UMaterialInstanceDynamic::Create(Mat,this)){Mi->SetVectorParameterValue(TEXT("Color"),Tint); M->SetMaterial(0,Mi);}
            M->SetupAttachment(CrossViewMount); M->SetRelativeLocation(Location); M->SetRelativeScale3D(Scale);
            M->SetCollisionEnabled(ECollisionEnabled::NoCollision); M->SetCastShadow(false); M->SetOnlyOwnerSee(true);
            M->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson); M->RegisterComponent(); return M;
        };
        const FLinearColor Steel(.42f,.56f,.63f), Grip(.075f,.11f,.12f), Accent(.83f,.32f,.055f);
        const TCHAR* Box=TEXT("/Engine/BasicShapes/Cube.Cube"),*Cylinder=TEXT("/Engine/BasicShapes/Cylinder.Cylinder");
        CrossBlade=Build(TEXT("PracticeBlade"),Box,{14,0,1},{.195,.024,.048},Steel);
        CrossTip=Build(TEXT("PracticeTip"),TEXT("/Engine/BasicShapes/Cone.Cone"),{27,0,1},{.050,.024,.070},Steel);
        CrossTip->SetRelativeRotation(FRotator(90,0,0));
        CrossGrip=Build(TEXT("PracticeGrip"),Cylinder,{0,0,1},{.046,.038,.107},Grip);
        CrossGrip->SetRelativeRotation(FRotator(90,0,0));
        CrossGuard=Build(TEXT("PracticeGuard"),Box,{5,0,1},{.017,.050,.055},Grip);
        const FRotator SignalRotation(18,0,0);
        const FVector SignalOrigin(2,0,1);
        CrossUtility=Build(TEXT("CrosslineSignalBody"),Cylinder,SignalOrigin,{.051,.051,.126},FLinearColor(.045f,.073f,.071f));
        CrossUtility->SetRelativeRotation(SignalRotation);
        auto Detail=[&,this](const TCHAR* Name,double Height,FVector Scale,FLinearColor Color)
        {
            auto* Part=Build(Name,Cylinder,SignalOrigin+SignalRotation.RotateVector(FVector(0,0,Height)),Scale,Color);
            Part->SetRelativeRotation(SignalRotation);
            Part->AttachToComponent(CrossUtility,FAttachmentTransformRules::KeepWorldTransform);
        };
        Detail(TEXT("CrosslineSignalBase"),-4.8,{.054,.054,.025},FLinearColor(.025f,.032f,.034f));
        Detail(TEXT("CrosslineSignalBand"),2.9,{.054,.054,.011},Accent*.58f);
        Detail(TEXT("CrosslineSignalCap"),6.5,{.049,.049,.032},FLinearColor(.11f,.16f,.15f));
        Detail(TEXT("CrosslineSignalIndicator"),8.3,{.022,.022,.009},FLinearColor(.28f,.53f,.37f));
    }
    for(auto* Part:{CrossBlade.Get(),CrossTip.Get(),CrossGrip.Get(),CrossGuard.Get()}) if(Part)Part->SetVisibility(Slot==3);
    if(CrossUtility)CrossUtility->SetVisibility(Slot==4,true);
}
bool AShooterCharacter::CrossIsReloading() const
{
    return !IsDead() && IsValid(CurrentWeapon) && GetWorld() &&
        GetWorld()->GetTimerManager().IsTimerActive(CrossReloadTimer);
}
void AShooterCharacter::CrossReload()
{
    if(!CrossAllowed()||CrossIsPlanting()||!IsValid(CurrentWeapon)||GetWorld()->GetTimeSeconds()<EquipAt)return;
    GetCrossSprint()->StopSprint();
    if(!CurrentWeapon->CrossCanReload()||GetWorldTimerManager().IsTimerActive(CrossReloadTimer))return;
    float Duration=ReloadTime;
    if(CrossSlot==1 && bRifleViewActive)
    {
        const int32 Index=RifleReloadClip(CurrentWeapon->GetBulletCount());
        Duration=RifleViewArmClips[Index]->GetPlayLength();
    }

    CurrentWeapon->CrossNoteReloadStarted();
    TWeakObjectPtr<AShooterWeapon> Weapon=CurrentWeapon;
    GetWorldTimerManager().SetTimer(CrossReloadTimer, [this,Weapon]
    {
        if(CrossAllowed()&&!CrossIsPlanting()&&Weapon.IsValid()&&CurrentWeapon==Weapon.Get()) Weapon->CrossFinishReload();
    },Duration,false);
}
void AShooterCharacter::CrossUse()
{
    if(!CrossAllowed()||CrossIsPlanting()||GetWorld()->GetTimeSeconds()<EquipAt||GetWorldTimerManager().IsTimerActive(CrossReloadTimer))return;
    if(IsValid(CurrentWeapon))
    {
        GetCrossSprint()->StopSprint();
        CurrentWeapon->StartFiring();
        return;
    }
    const auto* Camera=GetFirstPersonCameraComponent();
    const FVector Start=Camera->GetComponentLocation(), Forward=Camera->GetForwardVector();
    if(CrossSlot==3)
    {
        if(GetWorld()->GetTimeSeconds()<MeleeAt)return;
        MeleeAt=GetWorld()->GetTimeSeconds()+SlashTime;
        // A knife swing moves the arms; it must not permanently alter player aim.
        FHitResult Hit; FCollisionQueryParams Q; Q.AddIgnoredActor(this);
        if(GetWorld()->SweepSingleByChannel(Hit,Start,Start+Forward*135.f,FQuat::Identity,ECC_Visibility,FCollisionShape::MakeSphere(14),Q))
            if(auto* B=Cast<AShooterNPC>(Hit.GetActor())) UGameplayStatics::ApplyDamage(B,42.f,GetController(),this,UDamageType::StaticClass());
        CrossWeaponFeedback::Play(this,ECrossWeaponCue::KnifeSwing);
        UE_LOG(LogTemp,Display,TEXT("CROSSLINE_MELEE"));
    }
    if(CrossSlot==4&&CrossSelectedUtilityCharges()>0)
    {
        FHitResult Hit; FCollisionQueryParams Q; Q.AddIgnoredActor(this);
        if(GetWorld()->SweepSingleByChannel(Hit,Start,Start+Forward*34.f,FQuat::Identity,ECC_Visibility,FCollisionShape::MakeSphere(10),Q))
        {
            bCrossUtilityUseBlocked=true;
            CrossUtilityNoticeUntil=GetWorld()->GetTimeSeconds()+1.40;
            return;
        }
        FActorSpawnParameters Params; Params.Owner=this; Params.Instigator=this;
        if(auto* G=GetWorld()->SpawnActor<ACrosslineGadget>(Start+Forward*34.f,Forward.Rotation(),Params))
        {
            CrossConsumeSelectedUtility(); CrossThrowAt=GetWorld()->GetTimeSeconds(); G->Launch(Forward,SelectedUtility);
            const bool bKeepPistol=CrossLastFirearmSlot==2 && IsValid(CrossPistol);
            CrossSelect(bKeepPistol?2:IsValid(CrossRifle)?1:IsValid(CrossPistol)?2:3);
        }
    }
}
#include "CrosslineRifleView.inl"
void AShooterCharacter::CrossAnimate(float Delta)
{
    if(IsDead())
    {
        ClearRifleView();
        if(auto* Grip=Cast<UCrosslineGripMesh>(GetFirstPersonMesh()))Grip->EndMount();
        return;
    }
    const double T=GetWorld()->GetTimeSeconds();
    const float Equip=FMath::Clamp(static_cast<float>((EquipAt-T)/DrawTime),0.f,1.f);
    const float Reload=GetWorldTimerManager().IsTimerActive(CrossReloadTimer)
        ? Pulse(T,T-GetWorldTimerManager().GetTimerElapsed(CrossReloadTimer),ReloadTime):0.f;
    const float Slash=CrossSlot==3?Pulse(T,MeleeAt-SlashTime,SlashTime):0.f;
    const float Throw=Pulse(T,CrossThrowAt,.27), Shot=Pulse(T,CrossShotAt,.115);
    auto* Cam=GetFirstPersonCameraComponent();
    if(!CrossCameraBase.IsSet())
    {
        FVector Push=GetActorForwardVector()*8.f+FVector(0,0,2);
        if(const auto* Parent=Cam->GetAttachParent())Push=Parent->GetSocketTransform(Cam->GetAttachSocketName()).InverseTransformVectorNoScale(Push);
        CrossCameraBase=Cam->GetRelativeLocation()+Push;
        Cam->FirstPersonFieldOfView=84.f;
    }
    const auto ParentTransform=Cam->GetAttachParent()->GetSocketTransform(Cam->GetAttachSocketName());
    const FVector Crouch=ParentTransform.InverseTransformVectorNoScale(FVector(0,0,bIsCrouched?18.:0.));
    const float Step=1.f-FMath::Exp(-20.f*FMath::Max(Delta,0.f));
    Cam->SetRelativeLocation(FMath::Lerp(Cam->GetRelativeLocation(),*CrossCameraBase-Crouch,Step));
    const float PlantBlend = 1.f - FMath::Exp(-12.f * FMath::Max(Delta, 0.f));
    CrossPlantPose = FMath::Lerp(CrossPlantPose, CrossIsPlanting() ? 1.f : 0.f, PlantBlend);
    if(AnimateRifleView(Cam,T,Equip,Shot,Delta))return;
    if(!CrossViewMount||CrossSlot==0)
    {
        if(auto* Grip=Cast<UCrosslineGripMesh>(GetFirstPersonMesh()))Grip->EndMount();
        return;
    }
    const FVector Ready=CrossSlot==1?FVector(46,13,-18):CrossSlot==2?FVector(39,11,-16):
        CrossSlot==3?FVector(39,14,-16):FVector(38,13,-17);
    const FVector Offset(-5.f*Equip-4.f*Reload-4.f*Shot+11.f*Slash+5.f*Throw-4.f*CrossPlantPose,
        3.f*Equip-5.f*Reload-10.f*Slash, -7.f*Equip+1.5f*Reload-1.f*Shot+5.f*Slash+3.f*Throw-14.f*CrossPlantPose);
    CrossViewPosition=FMath::Lerp(CrossViewPosition,Ready+Offset,Step);
    const FRotator ViewRotation(-2.f-12.f*Equip+10.f*Reload+4.f*Shot+10.f*Slash-12.f*CrossPlantPose,
            -5.f-28.f*Slash-4.f*Reload, -2.f-29.f*Reload+8.f*Slash);
    {
        if(auto* Grip=Cast<UCrosslineGripMesh>(GetFirstPersonMesh()))
        {
            if(IsValid(CurrentWeapon))
            {
                const float Phase=GetWorldTimerManager().IsTimerActive(CrossReloadTimer)?
                    FMath::Clamp(GetWorldTimerManager().GetTimerElapsed(CrossReloadTimer)/ReloadTime,0.f,1.f):-1.f;
                if(Grip->CommitMount(CurrentWeapon->GetFirstPersonMesh(),CrossViewMount,
                    FTransform(ViewRotation,CrossViewPosition,CrossViewMount->GetRelativeScale3D()),CrossSlot==1,Phase))return;
            }
            Grip->EndMount();
        }
    }
    CrossViewMount->SetRelativeLocationAndRotation(CrossViewPosition,ViewRotation);
    if(auto* Grip=Cast<UCrosslineGripMesh>(GetFirstPersonMesh()))
    {
        const FTransform ArmsToWorld=Grip->GetComponentTransform(), Mount=CrossViewMount->GetComponentTransform();
        if(IsValid(CurrentWeapon)&&CurrentWeapon->GetFirstPersonMesh()->GetSkeletalMeshAsset())
        {
            const float Phase=GetWorldTimerManager().IsTimerActive(CrossReloadTimer)
                ? FMath::Clamp(GetWorldTimerManager().GetTimerElapsed(CrossReloadTimer)/ReloadTime,0.f,1.f):-1.f;
            const FTransform GunInArms=CurrentWeapon->GetFirstPersonMesh()->GetComponentTransform().GetRelativeTransform(ArmsToWorld);
            Grip->SetWeaponPose(CurrentWeapon->GetFirstPersonMesh(),CrossViewMount,GunInArms,CrossSlot==1,Phase);
            return;
        }
        const FTransform CameraToWorld=Cam->GetComponentTransform();
        auto Pose=[&](FVector Pos,FVector Extend,FVector Palm,bool bRight,float Close,bool bCamera=false)
        {
            const FTransform& Basis=bCamera?CameraToWorld:Mount;
            FCrossGripTarget Target;
            Target.Wrist=ArmsToWorld.InverseTransformPosition(Basis.TransformPosition(Pos));
            Target.Fingers=ArmsToWorld.InverseTransformVectorNoScale(Basis.TransformVectorNoScale(Extend));
            Target.Palm=ArmsToWorld.InverseTransformVectorNoScale(Basis.TransformVectorNoScale(Palm));
            Target.Elbow=ArmsToWorld.InverseTransformVectorNoScale(CameraToWorld.TransformVectorNoScale(
                FVector(-.25,bRight?.70:-.70,-1.)));
            Target.Closure=Close;
            return Target;
        };
        // One-handed props do not use a firearm animation.
        const FCrossGripTarget R=Pose(FVector(-4,3,-1),FVector(1,-.13,-.20),
            FVector(0,-1,-.10),true,.94f);
        const FCrossGripTarget L=Pose(FVector(17,-20,-42),FVector(.87,.15,-.22),
            FVector(0,.42,1),false,.52f,true);
        Grip->SetHandTargets(R,L);
    }
}
FText AShooterCharacter::CrossLoadout()const
{
    if(CrossSlot==3)return FText::FromString(TEXT("3   刀"));
    if(CrossSlot==4)return FText::FromString(FString::Printf(TEXT("%s × %d"),
        *ACrosslineGadget::DisplayName(SelectedUtility).ToString(),CrossSelectedUtilityCharges()));
    return FText::FromString(FString::Printf(TEXT("%s   %02d / %02d%s    |    道具 %d"),CrossSlot==1?TEXT("步枪"):TEXT("手枪"),
        CurrentWeapon?CurrentWeapon->GetBulletCount():0, CurrentWeapon?CurrentWeapon->CrossReserve():0,
        GetWorldTimerManager().IsTimerActive(CrossReloadTimer)?TEXT("  换弹中"):TEXT(""),CrossSelectedUtilityCharges()));
}

void AShooterCharacter::Tick(float Delta)
{
    Super::Tick(Delta);
    UpdateFootfalls(Delta);
    CrossAnimate(Delta);
}
void AShooterCharacter::CrossFlash(double Seconds){FlashUntil=FMath::Max(FlashUntil,GetWorld()->GetTimeSeconds()+Seconds);}
float AShooterCharacter::CrossFlashAlpha()const {return FMath::Clamp(static_cast<float>(FlashUntil-GetWorld()->GetTimeSeconds()),0.f,1.f);}
