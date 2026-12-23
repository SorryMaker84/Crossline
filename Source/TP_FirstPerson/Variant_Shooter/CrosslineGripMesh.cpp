#include "CrosslineGripMesh.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "Engine/SkeletalMeshSocket.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimInstance.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/Actor.h"
#include "UObject/Package.h"
#include "UObject/SoftObjectPath.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstance.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Animation/Skeleton.h"
#include "UObject/ConstructorHelpers.h"
#include "Math/RotationMatrix.h"

namespace
{
    FVector InPlane(const FVector& V,const FVector& Axis){return V-Axis*FVector::DotProduct(V,Axis);}
    bool PalmFrame(const FVector& Distal,const FVector& Inward,FQuat& Out)
    {
        const FVector X=Distal.GetSafeNormal(), Z=InPlane(Inward,X).GetSafeNormal();
        if(X.IsNearlyZero()||Z.IsNearlyZero())return false;
        Out=FRotationMatrix::MakeFromXZ(X,Z).ToQuat();
        return true;
    }
}

bool UCrosslineGripMesh::SolveChain(const FVector& Root,const FVector& Elbow,const FVector& Wrist,
        const FVector& Requested,FVector& OutElbow,FVector& OutWrist,const FVector& PreferredBend)
{
    if(Root.ContainsNaN()||Elbow.ContainsNaN()||Wrist.ContainsNaN()||Requested.ContainsNaN())return false;
    const double A=FVector::Distance(Root,Elbow), B=FVector::Distance(Elbow,Wrist);
    const FVector Diff=Requested-Root;
    const double D=Diff.Size();
    if(A<.1||B<.1||D<.1||!FMath::IsFinite(D))return false;
    // Leave a little bend; small arm movement must not snap through a straight elbow.
    const double Distance=FMath::Clamp(D,FMath::Abs(A-B)+.05,A+B-FMath::Min(.55,.5*FMath::Min(A,B)));
    const FVector Axis=Diff/D;
    FVector Bend=InPlane(PreferredBend,Axis).GetSafeNormal();
    if(Bend.IsNearlyZero())Bend=InPlane(Elbow-Root,Axis).GetSafeNormal();
    if(Bend.IsNearlyZero()){FVector Binormal;Axis.FindBestAxisVectors(Bend,Binormal);}
    const double Along=(A*A-B*B+Distance*Distance)/(2*Distance);
    const double Height=FMath::Sqrt(FMath::Max(0.,A*A-Along*Along));
    OutElbow=Root+Axis*Along+Bend*Height;
    OutWrist=Root+Axis*Distance;
    return true;
}

void UCrosslineGripMesh::BuildChain(FChain& C,const USkeletalMesh* Asset,bool bRight)
{
    C=FChain();
    C.bRight=bRight;
    const auto& Ref=Asset->GetRefSkeleton();
    const TCHAR* Side=bRight?TEXT("r"):TEXT("l");
    C.Bones[0]=Ref.FindBoneIndex(FName(*FString::Printf(TEXT("upperarm_%s"),Side)));
    C.Bones[1]=Ref.FindBoneIndex(FName(*FString::Printf(TEXT("lowerarm_%s"),Side)));
    C.Bones[2]=Ref.FindBoneIndex(FName(*FString::Printf(TEXT("hand_%s"),Side)));
    const TCHAR* Names[]={TEXT("index"),TEXT("middle"),TEXT("ring"),TEXT("pinky"),TEXT("thumb")};
    for(int32 F=0;F<5;++F)for(int32 J=0;J<3;++J)
        C.Digits[F][J]=Ref.FindBoneIndex(FName(*FString::Printf(TEXT("%s_%02d_%s"),Names[F],J+1,Side)));
    C.bValid=C.Bones[0]!=INDEX_NONE&&C.Bones[1]!=INDEX_NONE&&C.Bones[2]!=INDEX_NONE
        && Ref.GetParentIndex(C.Bones[1])==C.Bones[0] && Ref.GetParentIndex(C.Bones[2])==C.Bones[1];
    if(!C.bValid)return;
    TArray<int32> Owner;Owner.Init(INDEX_NONE,Ref.GetNum());
    for(int32 B=C.Bones[0];B<Owner.Num();++B)
    {
        if(B==C.Bones[0])Owner[B]=0;
        else if(B==C.Bones[1])Owner[B]=1;
        else if(B==C.Bones[2])Owner[B]=2;
        else
        {
            const int32 P=Ref.GetParentIndex(B);
            if(P>=0&&P<B&&Owner[P]!=INDEX_NONE)
            {Owner[B]=Owner[P]; C.Followers.Emplace(B,static_cast<uint8>(Owner[B]));}
        }
    }
}

void UCrosslineGripMesh::CloseFingers(const FChain& C,const FCrossGripTarget& T)
{
    if(T.Closure<=0.f)return;
    auto& Pose=GetEditableComponentSpaceTransforms();
    const FVector Fingers=T.Fingers.GetSafeNormal(), Palm=InPlane(T.Palm,Fingers).GetSafeNormal();
    const FVector Axis=FVector::CrossProduct(Fingers,Palm);
    if(Axis.IsNearlyZero())return;
    const double Angles[3]={36.,85.,121.};
    for(int32 F=0;F<5;++F)
    {
        if(!Pose.IsValidIndex(C.Digits[F][0])||!Pose.IsValidIndex(C.Digits[F][1])||!Pose.IsValidIndex(C.Digits[F][2]))continue;
        for(int32 J=0;J<3;++J)
        {
            const int32 Bone=C.Digits[F][J];
            const FVector Pivot=Pose[Bone].GetLocation();
            FVector FlexAxis=Axis;
            double Change;
            if(F==4)
            {
                if(J==2||!Pose.IsValidIndex(C.Digits[0][0]))continue;
                const FVector Thumb=Pose[C.Digits[F][J+1]].GetLocation()-Pivot;
                const FVector Oppose=Pose[C.Digits[0][0]].GetLocation()-Pivot+Palm*2.5;
                FlexAxis=FVector::CrossProduct(Thumb,Oppose).GetSafeNormal();
                Change=J==0?16.:12.;
            }
            else if(J<2)
            {
                const FVector Dir=Pose[C.Digits[F][J+1]].GetLocation()-Pivot;
                const double Before=FMath::RadiansToDegrees(FMath::Atan2(FVector::DotProduct(Dir,Palm),FVector::DotProduct(Dir,Fingers)));
                Change=FMath::Clamp(FMath::FindDeltaAngleDegrees(Before,Angles[J]+static_cast<double>(F)*4.),-45.,64.);
            }
            else Change=Angles[2]-Angles[1];
            if(FlexAxis.IsNearlyZero())continue;
            const FQuat Bend(FlexAxis,FMath::DegreesToRadians(Change*T.Closure));
            for(int32 K=J;K<3;++K)
            {
                FTransform& M=Pose[C.Digits[F][K]];
                M.SetLocation(Pivot+Bend.RotateVector(M.GetLocation()-Pivot));
                M.SetRotation((Bend*M.GetRotation()).GetNormalized());
            }
        }
    }
}

bool UCrosslineGripMesh::ApplyChain(const FChain& C,const FCrossGripTarget& Target,float& OutError)
{
    auto& Pose=GetEditableComponentSpaceTransforms();
    if(!C.bValid||!Pose.IsValidIndex(C.Bones[2]))return false;
    const FTransform Old[]={Pose[C.Bones[0]],Pose[C.Bones[1]],Pose[C.Bones[2]]};
    const FVector P0=Old[0].GetLocation(),P1=Old[1].GetLocation(),P2=Old[2].GetLocation();
    FVector Requested=Target.Wrist;
    if(Target.bAllowSlide)
    {
        // Prefer the front of the underside grip. The near end of this authored
        // contact strip is still on the receiver, rather than in empty view space.
        const double Limb=FVector::Distance(P0,P1)+FVector::Distance(P1,P2);
        const double ReachSq=FMath::Square(FMath::Max(Limb-1.75,0.));
        const FVector Along=Target.Backstop-Requested;
        const double AlongSq=Along.SizeSquared();
        if(AlongSq>1.e-4&&FVector::DistSquared(P0,Requested)>ReachSq)
        {
            double Low=0.,High=FMath::Clamp(FVector::DotProduct(P0-Requested,Along)/AlongSq,0.,1.);
            if(FVector::DistSquared(P0,Requested+Along*High)<=ReachSq)
            {
                for(int32 K=0;K<10;++K)
                {
                    const double Mid=(Low+High)*.5;
                    if(FVector::DistSquared(P0,Requested+Along*Mid)>ReachSq)Low=Mid;else High=Mid;
                }
            }
            Requested+=Along*High;
        }
    }
    FVector Elbow,Wrist;
    if(!SolveChain(P0,P1,P2,Requested,Elbow,Wrist,Target.Elbow))return false;
    FTransform Next[]={Old[0],Old[1],Old[2]};
    Next[0].SetRotation((FQuat::FindBetweenVectors(P1-P0,Elbow-P0)*Old[0].GetRotation()).GetNormalized());
    const FQuat Bend=FQuat::FindBetweenVectors(P2-P1,Wrist-Elbow);
    Next[1].SetRotation((Bend*Old[1].GetRotation()).GetNormalized());
    Next[1].SetLocation(Elbow); Next[2].SetLocation(Wrist);
    Next[2].SetRotation((Bend*Old[2].GetRotation()).GetNormalized());
    if(Pose.IsValidIndex(C.Digits[0][0])&&Pose.IsValidIndex(C.Digits[3][0]))
    {
        const FVector Index=Pose[C.Digits[0][0]].GetLocation()-P2;
        const FVector Pinky=Pose[C.Digits[3][0]].GetLocation()-P2;
        FQuat From,To;
        const FVector Palm=FVector::CrossProduct(Index,Pinky)*(C.bRight?-1.:1.);
        if(PalmFrame(Index+Pinky,Palm,From)&&PalmFrame(Target.Fingers,Target.Palm,To))
            Next[2].SetRotation((To*From.Inverse()*Old[2].GetRotation()).GetNormalized());
    }
    for(const auto& F:C.Followers)if(Pose.IsValidIndex(F.Key))Pose[F.Key]=Pose[F.Key].GetRelativeTransform(Old[F.Value])*Next[F.Value];
    for(int32 I=0;I<3;++I)Pose[C.Bones[I]]=Next[I];
    CloseFingers(C,Target);
    OutError=static_cast<float>(FVector::Distance(Wrist,Requested));
    return true;
}

UCrosslineGripMesh::UCrosslineGripMesh()
{
    // Epic UE 5.8 First Person template, not a synthesized hand or third-party clip.
    static ConstructorHelpers::FObjectFinder<UAnimSequence> R(TEXT("/Game/Characters/Mannequins/Anims/Rifle/MF_Rifle_Idle_ADS.MF_Rifle_Idle_ADS"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> P(TEXT("/Game/Characters/Mannequins/Anims/Pistol/MF_Pistol_Idle_ADS.MF_Pistol_Idle_ADS"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> RR(TEXT("/Game/Characters/Mannequins/Anims/Rifle/MM_Rifle_Reload.MM_Rifle_Reload"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> PR(TEXT("/Game/Characters/Mannequins/Anims/Pistol/MM_Pistol_Reload.MM_Pistol_Reload"));
    RifleIdle=R.Object; PistolIdle=P.Object;
    RifleReload=RR.Object; PistolReload=PR.Object;
}

void UCrosslineGripMesh::InvalidateMount()
{
    ++MountActivation; ++MountBasis; MountPoseActivation=MountPoseBasis=0;
    if(bMountActive)bUseWeaponPose=false;
    bMountActive=false; MountOffset=MountPresented=FVector::ZeroVector;
}
bool UCrosslineGripMesh::TryMountCorrection(uint64 Activation,uint64 Basis,FVector Correction)
{
    if(!bMountActive||Activation!=MountActivation||Basis!=MountBasis||Correction.ContainsNaN())return false;
    MountOffset=Correction; return true;
}
bool UCrosslineGripMesh::CommitMount(USkeletalMeshComponent* Gun,USceneComponent* Mount,const FTransform& Nominal,bool bRifle,float Phase)
{
    // Unsupported attachment bases continue through the legacy presentation path.
    USceneComponent* Parent=Mount?Mount->GetAttachParent():nullptr;
    if(!Parent||!Gun||Gun->GetAttachParent()!=Mount||Gun->GetAttachSocketName()!=NAME_None||
        Gun->IsUsingAbsoluteLocation()||Gun->IsUsingAbsoluteRotation()||Gun->IsUsingAbsoluteScale()||
        Mount->IsUsingAbsoluteLocation()||Mount->IsUsingAbsoluteRotation()||Mount->IsUsingAbsoluteScale()||
        !Gun->GetSkeletalMeshAsset()||!GetSkeletalMeshAsset()||Nominal.ContainsNaN())
    {if(bMountActive)InvalidateMount();return false;}
    const FTransform ParentWorld=Parent->GetSocketTransform(Mount->GetAttachSocketName());
    const FTransform ArmsWorld=GetComponentTransform(),PropLocal=Gun->GetRelativeTransform();
    if(!bMountActive||Gun!=ActiveGun.Get()||Mount!=ActiveMount.Get()||bGunRifle!=bRifle)InvalidateMount();
    if(!bMountActive||MountParent.Get()!=Parent||MountSocket!=Mount->GetAttachSocketName()||
        MountArmAsset.Get()!=GetSkeletalMeshAsset()||MountPropAsset.Get()!=Gun->GetSkeletalMeshAsset()||
        MountLOD!=GetPredictedLODLevel()||!MountPropLocal.Equals(PropLocal)||
        !MountRigScale.Equals(ArmsWorld.GetScale3D())||!MountParentScale.Equals(ParentWorld.GetScale3D())||
        !MountMountScale.Equals(Nominal.GetScale3D()))
    {
        ++MountBasis;MountOffset=FVector::ZeroVector;
        MountParent=Parent;MountSocket=Mount->GetAttachSocketName();MountArmAsset=GetSkeletalMeshAsset();
        MountPropAsset=Gun->GetSkeletalMeshAsset();MountLOD=GetPredictedLODLevel();MountPropLocal=PropLocal;
        MountRigScale=ArmsWorld.GetScale3D();MountParentScale=ParentWorld.GetScale3D();MountMountScale=Nominal.GetScale3D();
    }
    bMountActive=true;
    const FTransform NominalWorld=Nominal*ParentWorld;
    SetWeaponPose(Gun,Mount,(PropLocal*NominalWorld).GetRelativeTransform(ArmsWorld),bRifle,Phase);
    MountPoseActivation=MountActivation;MountPoseBasis=MountBasis;
    MountPresented=MountOffset;
    const FVector Local=Nominal.GetLocation()+ParentWorld.InverseTransformVector(ArmsWorld.TransformVector(MountPresented));
    Mount->SetRelativeLocationAndRotation(Local,Nominal.GetRotation(),false,nullptr,ETeleportType::TeleportPhysics);
    return true;
}

void UCrosslineGripMesh::SetWeaponPose(USkeletalMeshComponent* Gun,USceneComponent* Mount,const FTransform& GripSpace,bool bRifle,float ReloadPhase)
{
    if(!bUseWeaponPose||bGunRifle!=bRifle)
    {
        bReportedWeapon=false; bReportedAction=false; NextIdleReadout=0.;
    }
    if(ReloadPhase<0.f)bReportedAction=false;
    ActiveGun=Gun; ActiveMount=Mount; NominalMountWorld=Mount?Mount->GetComponentLocation():FVector::ZeroVector;
    GunInMesh=GripSpace; bGunRifle=bRifle; GunReload=ReloadPhase;
    bHasTargets=true; bUseWeaponPose=true;
}

bool UCrosslineGripMesh::ResolveNativeGrip(const USkeletalMesh* Asset)
{
    const USkeletalMeshSocket* Socket=GetSocketByName(TEXT("HandGrip_R"));
    if(!Socket)return false;
    SourceGripBone=Asset->GetRefSkeleton().FindBoneIndex(Socket->BoneName);
    SourceGripLocal=Socket->GetSocketLocalTransform();
    return SourceGripBone!=INDEX_NONE;
}

bool UCrosslineGripMesh::ReadSourcePose(const UAnimSequence* Sequence,double Time,TArray<FTransform>& Out) const
{
    const auto* Asset=GetSkeletalMeshAsset();
    if(!Asset||!Sequence||!Sequence->GetSkeleton()||Sequence->IsValidAdditive())return false;
    const auto& MeshRef=Asset->GetRefSkeleton();
    const auto& SequenceRef=Sequence->GetSkeleton()->GetReferenceSkeleton();
    const FAnimExtractContext Context(Time);
    Out.SetNumUninitialized(MeshRef.GetNum());
    if(SourceBoneMap.Num()!=Out.Num())return false;
    for(int32 I=0;I<Out.Num();++I)
    {
        FTransform Local=MeshRef.GetRefBonePose()[I];
        if(SequenceRef.IsValidIndex(SourceBoneMap[I]))
            Sequence->GetBoneTransform(Local,FSkeletonPoseBoneIndex(SourceBoneMap[I]),Context,false);
        if(Local.ContainsNaN())return false;
        const int32 Parent=MeshRef.GetParentIndex(I);
        Out[I]=Parent>=0?Local*Out[Parent]:Local;
        Out[I].NormalizeRotation();
    }
    return true;
}

bool UCrosslineGripMesh::ApplyAuthoredChain(const FChain& C,const TArray<FTransform>& Native,const FTransform& Anchor,float& Error)
{
    auto& Pose=GetEditableComponentSpaceTransforms();
    if(!C.bValid||!Pose.IsValidIndex(C.Bones[2])||!Native.IsValidIndex(C.Bones[2]))return false;
    auto Map=[&](int32 Id){return Native[Id].GetRelativeTransform(Anchor)*FittedGunInMesh;};
    FTransform Desired[]={Map(C.Bones[0]),Map(C.Bones[1]),Map(C.Bones[2])};
    const FVector AuthoredShoulder=Desired[0].GetLocation(), AuthoredElbow=Desired[1].GetLocation(), AuthoredWrist=Desired[2].GetLocation();
    FVector Goal=AuthoredWrist;
    const FVector BaseDirection=AuthoredElbow-AuthoredShoulder, DistalDirection=AuthoredWrist-AuthoredElbow;
    const FVector CurrentU=Pose[C.Bones[0]].GetLocation(), CurrentE=Pose[C.Bones[1]].GetLocation(), CurrentW=Pose[C.Bones[2]].GetLocation();
    const double A=FVector::Distance(CurrentU,CurrentE), B=FVector::Distance(CurrentE,CurrentW);
    if(A<.1||B<.1||BaseDirection.IsNearlyZero()||DistalDirection.IsNearlyZero())return false;
    FVector ChainRoot=CurrentU;
    const FVector Toward=Goal-ChainRoot;
    // Solve back to the real shoulder, with only a small allowed shoulder lean.
    // Do not allow impossible reach to be disguised as longer bones.
    const double Lean=FMath::Clamp(Toward.Size()-(A+B-1.25),0.,9.);
    const FVector Shoulder=ChainRoot+Toward.GetSafeNormal()*Lean;
    const FVector RestE=Shoulder+BaseDirection.GetSafeNormal()*A, RestW=RestE+DistalDirection.GetSafeNormal()*B;
    FVector Elbow,Wrist;
    if(!SolveChain(Shoulder,RestE,RestW,Goal,Elbow,Wrist,BaseDirection))return false;
    Desired[0].SetLocation(Shoulder);
    Desired[1].SetLocation(Elbow);
    Desired[2].SetLocation(Wrist);
    Desired[0].SetRotation((FQuat::FindBetweenVectors(BaseDirection,Elbow-Shoulder)*Desired[0].GetRotation()).GetNormalized());
    Desired[1].SetRotation((FQuat::FindBetweenVectors(DistalDirection,Wrist-Elbow)*Desired[1].GetRotation()).GetNormalized());
    for(int32 I=0;I<3;++I)Desired[I].SetScale3D(Pose[C.Bones[I]].GetScale3D());
    // Fingers and wrist rotation come from a real authored pose. Preserve all
    // twist/knuckle descendants as locally authored, not procedural curls.
    for(const auto& F:C.Followers)
        if(Pose.IsValidIndex(F.Key)&&Native.IsValidIndex(F.Key))
            Pose[F.Key]=Native[F.Key].GetRelativeTransform(Native[C.Bones[F.Value]])*Desired[F.Value];
    for(int32 I=0;I<3;++I)Pose[C.Bones[I]]=Desired[I];
    Error=static_cast<float>(FVector::Distance(Wrist,Goal));
    return true;
}

FVector UCrosslineGripMesh::FitWeaponGroup(const TArray<FTransform>& Native,const FTransform& Anchor) const
{
    const auto& Pose=GetEditableComponentSpaceTransforms();
    const FChain* Chains[]={&RightChain,&LeftChain};
    FVector Center[2];
    double Radius[2];
    for(int32 H=0;H<2;++H)
    {
        const FChain& C=*Chains[H];
        if(!C.bValid||!Pose.IsValidIndex(C.Bones[2])||!Native.IsValidIndex(C.Bones[2]))return FVector::ZeroVector;
        const FVector U=Pose[C.Bones[0]].GetLocation(),E=Pose[C.Bones[1]].GetLocation(),W=Pose[C.Bones[2]].GetLocation();
        const FVector Target=(Native[C.Bones[2]].GetRelativeTransform(Anchor)*GunInMesh).GetLocation();
        // The shoulder can lean by up to 9 cm, but keep 4 cm in reserve so
        // reaching the front of the receiver does not straighten the arm.
        Radius[H]=FMath::Max(FVector::Distance(U,E)+FVector::Distance(E,W)-4.,1.);
        Center[H]=U-Target;
    }
    auto Project=[](const FVector& Candidate,const FVector& C,double R)
    {
        const FVector V=Candidate-C;
        const double D=V.Size();
        return D>R?C+V*(R/D):Candidate;
    };
    // Nearest point to the nominal mount in the intersection of both reach balls
    // (Dykstra, preserving each constraint's correction across iterations).
    FVector X=FVector::ZeroVector, Carry[2]={FVector::ZeroVector,FVector::ZeroVector};
    for(int32 I=0;I<32;++I)
    {
        const FVector Before=X;
        for(int32 H=0;H<2;++H)
        {
            const FVector Y=X+Carry[H]; X=Project(Y,Center[H],Radius[H]); Carry[H]=Y-X;
        }
        if(FVector::DistSquared(Before,X)<1.e-6&&FVector::DistSquared(X,Center[0])<=FMath::Square(Radius[0]+.01))break;
    }
    // Limit cosmetics under discontinuous input (e.g. a scripted 90-degree cut).
    // If no joint fit within this limit, diagnostics surface the error.
    return X.GetClampedToMaxSize(24.);
}

float UCrosslineGripMesh::LeftSupportProxyDistanceCm() const
{
    const auto* Gun=ActiveGun.Get();
    const auto& Pose=GetEditableComponentSpaceTransforms();
    const int32 M=LeftChain.Digits[1][0],R=LeftChain.Digits[2][0];
    if(!Gun||!Pose.IsValidIndex(M)||!Pose.IsValidIndex(R))return -1.f;
    const FVector Knuckles=(Pose[M].GetLocation()+Pose[R].GetLocation())*.5;
    const FVector World=GetComponentTransform().TransformPosition(Knuckles);
    FClosestPointOnPhysicsAsset Contact;
    return Gun->GetClosestPointOnPhysicsAsset(World,Contact,false)?
        static_cast<float>(FVector::Distance(World,Contact.ClosestWorldPosition)):-1.f;
}

bool UCrosslineGripMesh::ApplyWeaponPose(const USkeletalMesh* Asset)
{
    const UAnimSequence* Idle=bGunRifle?RifleIdle.Get():PistolIdle.Get();
    const UAnimSequence* Action=bGunRifle?RifleReload.Get():PistolReload.Get();
    if(!Idle||!Idle->GetSkeleton()||SourceGripBone==INDEX_NONE)
    {
        if(!bReportedWeapon)UE_LOG(LogTemp,Warning,TEXT("CROSSLINE_AUTHORED_GRIP unavailable pitch/pose not altered rifle=%d clip=%s socket=%d"),
            bGunRifle,*GetNameSafe(Idle),SourceGripBone);
        bReportedWeapon=true;
        return false;
    }
    if(LastIdle!=Idle||SourceIdle.IsEmpty())
    {
        const auto& MeshRef=Asset->GetRefSkeleton();
        const auto& AnimRef=Idle->GetSkeleton()->GetReferenceSkeleton();
        SourceBoneMap.SetNum(MeshRef.GetNum());
        for(int32 I=0;I<MeshRef.GetNum();++I)SourceBoneMap[I]=AnimRef.FindBoneIndex(MeshRef.GetBoneName(I));
        if(!ReadSourcePose(Idle,.10,SourceIdle))return false;
        LastIdle=Idle;
    }
    const TArray<FTransform>* Pose=&SourceIdle;
    if(GunReload>=0.f&&GunReload<=1.f&&Action&&Action->GetSkeleton()==Idle->GetSkeleton())
    {
        const float T=FMath::Clamp(GunReload,0.f,1.f);
        if(ReadSourcePose(Action,T*Action->GetPlayLength(),SourceAction))
        {
            const float Weight=FMath::Clamp(FMath::Min(T,1.f-T)*10.f,0.f,1.f);
            for(int32 I=0;I<SourceAction.Num();++I)
            {
                FTransform Blend;
                Blend.Blend(SourceIdle[I],SourceAction[I],Weight);
                SourceAction[I]=Blend;
            }
            Pose=&SourceAction;
        }
    }
    const FTransform Anchor=SourceGripLocal*(*Pose)[SourceGripBone];
    FittedGunInMesh=GunInMesh;
    FVector Correction=FVector::ZeroVector;
    if(auto* Mount=ActiveMount.Get())
    {
        Correction=FitWeaponGroup(*Pose,Anchor);
        if(bMountActive)
        {
            TryMountCorrection(MountPoseActivation,MountPoseBasis,Correction);
            FittedGunInMesh.AddToTranslation(MountPresented);
        }
        else
        {
        const FVector World=NominalMountWorld+GetComponentTransform().TransformVector(Correction);
        Mount->SetWorldLocation(World,false,nullptr,ETeleportType::TeleportPhysics);
        FittedGunInMesh.AddToTranslation(Correction);
        }
    }
    float RightError=-1.f,LeftError=-1.f;
    const bool bRight=ApplyAuthoredChain(RightChain,*Pose,Anchor,RightError);
    const bool bLeft=ApplyAuthoredChain(LeftChain,*Pose,Anchor,LeftError);
    if(bRight){++SolveCount;DistanceError=RightError;}
    const bool bAction=Pose==&SourceAction;
    const double Now=GetWorld()?GetWorld()->GetTimeSeconds():0.;
    if((bAction&&!bReportedAction)||(!bAction&&(!bReportedWeapon||Now>=NextIdleReadout)))
    {
        const FVector Pair=(*Pose)[LeftChain.Bones[2]].GetLocation()-(*Pose)[RightChain.Bones[2]].GetLocation();
        const float Proxy=bLeft?LeftSupportProxyDistanceCm():-1.f;
        UE_LOG(LogTemp,Verbose,TEXT("CROSSLINE_AUTHORED_GRIP slot=%s clip=%s phase=%s right=%d left=%d right_error_cm=%.3f left_error_cm=%.3f native_wrist_gap_cm=%.3f group_fit_cm=%.3f left_knuckle_proxy_cm=%.3f"),
            bGunRifle?TEXT("rifle"):TEXT("pistol"),*GetNameSafe(bAction?Action:Idle),bAction?TEXT("reload"):TEXT("idle"),
            bRight,bLeft,RightError,LeftError,Pair.Size(),Correction.Size(),Proxy);
        if(bAction)bReportedAction=true;
        else {bReportedWeapon=true; NextIdleReadout=Now+.75;}
    }
    return bRight&&bLeft;
}

void UCrosslineGripMesh::OnUnregister()
{
    EndMount();
    Super::OnUnregister();
}

void UCrosslineGripMesh::FinalizeBoneTransform()
{
    if(auto* Asset=GetSkeletalMeshAsset(); bNeedToFlipSpaceBaseBuffers&&Asset&&bHasTargets)
    {
        if(BoundAsset.Get()!=Asset)
        {
            BoundAsset=Asset;
            BuildChain(RightChain,Asset,true);
            BuildChain(LeftChain,Asset,false);
            LastIdle=nullptr;
            SourceIdle.Reset();
            SourceGripBone=INDEX_NONE;
            ResolveNativeGrip(Asset);
        }
        if(bUseWeaponPose)
        {
            const bool bApplied=RightChain.bValid&&LeftChain.bValid&&ApplyWeaponPose(Asset);
            if(!bApplied)EndMount();
        }
        else
        {
            if(ApplyChain(RightChain,RightTarget,DistanceError))++SolveCount;
            float Ignored=0.f;ApplyChain(LeftChain,LeftTarget,Ignored);
        }
    }
    Super::FinalizeBoneTransform();
}
