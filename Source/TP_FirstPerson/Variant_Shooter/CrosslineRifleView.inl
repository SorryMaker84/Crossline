void AShooterCharacter::ClearRifleView()
{
    if(!bRifleViewActive)return;
    if(RifleViewArms)RifleViewArms->SetVisibility(false);
    if(RifleViewProp)RifleViewProp->SetVisibility(false);
    if(auto* Arms=GetFirstPersonMesh())Arms->SetVisibility(bRifleViewRestoreArms);
    if(auto* Prop=RifleViewOriginalProp.Get())Prop->SetVisibility(bRifleViewRestoreProp);
    RifleViewOriginalProp.Reset();
    bRifleViewActive=false;
    SprintViewWeight=0.f;
    SprintStridePhase=0.f;
    RifleViewLastAction=INDEX_NONE;
    UE_LOG(LogTemp,Verbose,TEXT("CROSSLINE_RIFLE_VIEW clear slot=%d"),CrossSlot);
}
bool AShooterCharacter::AnimateRifleView(UCameraComponent* Cam,double Now,float Equip,float Shot,float DeltaSeconds)
{
    if(!Cam||CrossSlot!=1||!IsValid(CurrentWeapon)||!IsLocallyControlled())
    {
        ClearRifleView();return false;
    }
    auto* StockArms=GetFirstPersonMesh();
    auto* StockProp=CurrentWeapon->GetFirstPersonMesh();
    if(!StockArms||!StockProp||bRifleViewFailed)
    {
        ClearRifleView();
        return false;
    }
    if(!RifleViewArms||!RifleViewProp)
    {
        TRACE_CPUPROFILER_EVENT_SCOPE(Crossline_FirstView);
        auto* A=LoadObject<USkeletalMesh>(nullptr,CrosslineViewAssets::Arms);
        auto* P=LoadObject<USkeletalMesh>(nullptr,CrosslineViewAssets::Prop);
        TArray<TObjectPtr<UAnimSequence>> AC,PC;
        auto Clip=[](const TCHAR* Lane,const TCHAR* Action) {
            return LoadObject<UAnimSequence>(nullptr,*CrosslineViewAssets::Clip(Lane,Action));
        };
        bool Ready=A&&P;
        if(Ready)
        {
            for(auto* M:{A,P})for(const auto& S:M->GetMaterials())Ready=Ready&&IsValid(S.MaterialInterface);
            for(const TCHAR* Name:CrosslineViewAssets::Actions)
            {
                auto* X=Clip(TEXT("Player"),Name);auto* Y=Clip(TEXT("Weapon"),Name);
                Ready=Ready && X && Y && !X->IsValidAdditive() && !Y->IsValidAdditive()
                    && X->GetSkeleton()==A->GetSkeleton() && Y->GetSkeleton()==P->GetSkeleton()
                    && X->GetPlayLength()>0.f && FMath::IsNearlyEqual(X->GetPlayLength(),Y->GetPlayLength(),.001f);
                AC.Add(X);PC.Add(Y);
            }
        }
        if(!Ready)
        {
            bRifleViewFailed=true;
            UE_LOG(LogTemp,Warning,TEXT("CROSSLINE_RIFLE_VIEW assets_not_ready stock_preserved=1"));
            return false;
        }
        auto Make=[this,Cam](USkeletalMesh* M,const FName Name)
        {
            auto* C=NewObject<USkeletalMeshComponent>(this,Name,RF_Transient);
            C->SetSkeletalMeshAsset(M);
            C->SetupAttachment(Cam);
            C->SetRelativeTransform(FTransform::Identity);
            C->SetAnimationMode(EAnimationMode::AnimationSingleNode);
            C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            C->SetGenerateOverlapEvents(false);
            C->SetCanEverAffectNavigation(false);
            C->SetOnlyOwnerSee(true);
            C->SetCastShadow(false);
            C->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);
            C->VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
            C->SetVisibility(false);
            C->RegisterComponent();
            // CrossAnimate samples both clips at the same gameplay time and refreshes
            // their bones together. Hidden equipment has no animation work to run.
            C->SetComponentTickEnabled(false);
            return C;
        };
        RifleViewArms=Make(A,TEXT("RifleViewVisualArms"));RifleViewProp=Make(P,TEXT("RifleViewVisualProp"));
        RifleViewArmClips=MoveTemp(AC);RifleViewPropClips=MoveTemp(PC);
    }
    const auto& Timers=GetWorldTimerManager();
    const bool bReload=Timers.IsTimerActive(CrossReloadTimer);
    const int32 ClipIndex=bReload?RifleReloadClip(CurrentWeapon->GetBulletCount()):IdleClip;
    const int32 Action=bReload?ClipIndex+1:(Equip>0.f?1:0);
    const double Len=RifleViewArmClips[ClipIndex]->GetPlayLength();
    const double IdleStart=FMath::Min(.33,Len*.5);
    const float Time=static_cast<float>(bReload?
        Len*FMath::Clamp(Timers.GetTimerElapsed(CrossReloadTimer)/Timers.GetTimerRate(CrossReloadTimer),0.f,1.f):
        IdleStart+FMath::Fmod(FMath::Max(0.,Now-EquipAt),Len-IdleStart));
    const bool bChanged=Action!=RifleViewLastAction;
    // The supplied Draw sequences are additive. Bring the absolute idle pair up
    // together so its finger contacts also survive cooked single-node playback.
    const float Lowered=Equip*Equip*(3.f-2.f*Equip);
    const float SpeedFraction = FMath::Clamp(static_cast<float>(GetVelocity().Size2D()) /
        FMath::Max(1.f, GetCrossSprint()->GetSprintSpeed()), 0.f, 1.f);
    const bool bRunning = GetCrossSprint()->IsSprinting() && !bReload && !CrossIsPlanting();
    const float FrameSeconds = FMath::Max(DeltaSeconds, 0.f);
    SprintViewWeight = FMath::Lerp(SprintViewWeight, bRunning ? SpeedFraction : 0.f,
        1.f - FMath::Exp(-12.f * FrameSeconds));
    SprintStridePhase = FMath::Fmod(SprintStridePhase + 11.f * SpeedFraction * FrameSeconds, UE_TWO_PI);
    const float Side = SprintViewWeight * FMath::Sin(SprintStridePhase);
    const float Lift = SprintViewWeight * FMath::Cos(2.f * SprintStridePhase);
    const FTransform Composite(
        FRotator(2.65f*Shot-9.f*Lowered-12.f*CrossPlantPose-3.f*SprintViewWeight,.35f*Side,.65f*Side),
        FVector(-2.2f*Shot-3.f*Lowered-4.f*CrossPlantPose-SprintViewWeight,.45f*Side,
            -7.f*Lowered-14.f*CrossPlantPose-2.8f*SprintViewWeight+.24f*Lift));
    auto Apply=[bChanged,Time,&Composite](USkeletalMeshComponent* C,UAnimSequence* Clip)
    {
        if(bChanged){C->SetAnimation(Clip);C->Stop();}
        C->SetRelativeTransform(Composite);
        C->SetPosition(Time,false);
        C->TickAnimation(0.f,false);
        C->RefreshBoneTransforms(nullptr);
    };
    Apply(RifleViewArms,RifleViewArmClips[ClipIndex]);Apply(RifleViewProp,RifleViewPropClips[ClipIndex]);
    if(!bRifleViewActive)
    {
        if(auto* Grip=Cast<UCrosslineGripMesh>(StockArms))Grip->EndMount();
        bRifleViewRestoreArms=StockArms->IsVisible();
        bRifleViewRestoreProp=StockProp->IsVisible();
        RifleViewOriginalProp=StockProp;
        StockArms->SetVisibility(false);StockProp->SetVisibility(false);
        RifleViewArms->SetVisibility(true);RifleViewProp->SetVisibility(true);
        bRifleViewActive=true;
    }
    if(bChanged)
    {
        UE_LOG(LogTemp,Verbose,TEXT("CROSSLINE_RIFLE_VIEW action=%d times=%.5f,%.5f stock=%d,%d new=%d,%d slot=%d ammo=%d"),
            Action,RifleViewArms->GetPosition(),RifleViewProp->GetPosition(),StockArms->IsVisible(),StockProp->IsVisible(),
            RifleViewArms->IsVisible(),RifleViewProp->IsVisible(),CrossSlot,CurrentWeapon->GetBulletCount());
        RifleViewLastAction=Action;
    }
    return true;
}
