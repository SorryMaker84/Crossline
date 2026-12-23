#pragma once
#include "CoreMinimal.h"
#include "Components/SkeletalMeshComponent.h"
#include "CrosslineGripMesh.generated.h"

class UAnimSequence;
class UCameraComponent;
class UAnimInstance;

struct FCrossGripTarget
{
    FVector Wrist=FVector::ZeroVector;
    FVector Fingers=FVector::ForwardVector;
    FVector Palm=FVector::UpVector;
    FVector Elbow=FVector::DownVector;
    FVector Backstop=FVector::ZeroVector;
    bool bAllowSlide=false;
    float Closure=1.f;
};

// View-only adjustments on the finished animation. No input, capsule or hit logic.
UCLASS()
class UCrosslineGripMesh : public USkeletalMeshComponent
{
    GENERATED_BODY()
public:
    void InvalidateMount();
    void EndMount(){if(bMountActive)InvalidateMount();}
    bool CommitMount(USkeletalMeshComponent* Gun,USceneComponent* Mount,const FTransform& Nominal,bool bRifle,float Phase);
    bool TryMountCorrection(uint64 Activation,uint64 Basis,FVector Correction);
    UCrosslineGripMesh();
    void SetWeaponPose(USkeletalMeshComponent* Gun,USceneComponent* Mount,const FTransform& GripSpace,bool bRifle,float ReloadPhase);
    void SetHandTargets(const FCrossGripTarget& Right,const FCrossGripTarget& Left)
    {
        RightTarget=Right; LeftTarget=Left; bHasTargets=true; bUseWeaponPose=false;
    }
    void ClearHandTargets(){bHasTargets=false;bUseWeaponPose=false;}
    virtual void OnUnregister() override;
    virtual void FinalizeBoneTransform() override;
    uint32 GripSolveCount() const {return SolveCount;}
    float GripDistanceError() const {return DistanceError;}
    static bool SolveChain(const FVector& Root,const FVector& Elbow,const FVector& Wrist,
        const FVector& Requested,FVector& OutElbow,FVector& OutWrist,
        const FVector& PreferredBend=FVector::ZeroVector);
private:
    struct FChain
    {
        int32 Bones[3]={INDEX_NONE,INDEX_NONE,INDEX_NONE};
        int32 Digits[5][3];
        TArray<TPair<int32,uint8>> Followers;
        bool bValid=false;
        bool bRight=false;
    };
    void BuildChain(FChain& Chain,const USkeletalMesh* Asset,bool bRight);
    bool ApplyChain(const FChain& Chain,const FCrossGripTarget& Target,float& OutError);
    void CloseFingers(const FChain& Chain,const FCrossGripTarget& Target);
    bool ResolveNativeGrip(const USkeletalMesh* Asset);
    bool ReadSourcePose(const UAnimSequence* Sequence,double Time,TArray<FTransform>& Out) const;
    bool ApplyWeaponPose(const USkeletalMesh* Asset);
    FVector FitWeaponGroup(const TArray<FTransform>& Native,const FTransform& Anchor) const;
    float LeftSupportProxyDistanceCm() const;
    bool ApplyAuthoredChain(const FChain& Chain,const TArray<FTransform>& Source,const FTransform& SourceGrip,float& Error);
    UPROPERTY() TObjectPtr<UAnimSequence> RifleIdle;
    UPROPERTY() TObjectPtr<UAnimSequence> PistolIdle;
    UPROPERTY() TObjectPtr<UAnimSequence> RifleReload;
    UPROPERTY() TObjectPtr<UAnimSequence> PistolReload;
    TArray<FTransform> SourceIdle,SourceAction;
    TArray<int32> SourceBoneMap;
    int32 SourceGripBone=INDEX_NONE;
    FTransform SourceGripLocal=FTransform::Identity;
    FTransform GunInMesh=FTransform::Identity,FittedGunInMesh=FTransform::Identity;
    TWeakObjectPtr<USkeletalMeshComponent> ActiveGun;
    TWeakObjectPtr<USceneComponent> ActiveMount;
    FVector NominalMountWorld=FVector::ZeroVector;
    // Animation publishes the last solved offset; only the character presentation tick commits it.
    bool bMountActive=false;
    uint64 MountActivation=1,MountBasis=1;
    uint64 MountPoseActivation=0,MountPoseBasis=0;
    FVector MountOffset=FVector::ZeroVector,MountPresented=FVector::ZeroVector,MountRigScale=FVector::OneVector,MountParentScale=FVector::OneVector,MountMountScale=FVector::OneVector;
    FTransform MountPropLocal=FTransform::Identity;
    TWeakObjectPtr<USceneComponent> MountParent;
    TWeakObjectPtr<USkeletalMesh> MountArmAsset,MountPropAsset;
    int32 MountLOD=INDEX_NONE;
    FName MountSocket=NAME_None;
    double NextIdleReadout=0.;
    const UAnimSequence* LastIdle=nullptr;
    float GunReload=-1.f;
    bool bGunRifle=false,bUseWeaponPose=false,bReportedWeapon=false,bReportedAction=false;
    TWeakObjectPtr<USkeletalMesh> BoundAsset;
    FChain RightChain{},LeftChain{};
    FCrossGripTarget RightTarget,LeftTarget;
    bool bHasTargets=false;
    uint32 SolveCount=0;
    float DistanceError=0;
};
