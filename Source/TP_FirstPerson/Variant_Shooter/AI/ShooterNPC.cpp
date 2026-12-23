// Copyright Epic Games, Inc. All Rights Reserved.

#include "ShooterNPC.h"
#include "Engine/SkeletalMesh.h"
#include "Components/LineBatchComponent.h"
#include "ShooterWeapon.h"
#include "Components/SkeletalMeshComponent.h"
#include "Camera/CameraComponent.h"
#include "Kismet/KismetMathLibrary.h"
#include "Engine/World.h"
#include "ShooterGameMode.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "TimerManager.h"

#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

namespace
{
void ApplyCrosslineWorkwear(USkeletalMeshComponent* Body)
{
    if(!Body)return;
    const FName Tint(TEXT("Paint Tint")), Rough(TEXT("MetalPaintRoughness")), Metal(TEXT("MetalPaintMetallic"));
    const FName Slots[] = {FName(TEXT("M_Torso")), FName(TEXT("M_HeadLegs"))};
    // Warm rust-orange panels and cool slate outer limbs; preserve authored mask and surface normals.
    const FLinearColor Colors[] = {FLinearColor::FromSRGBColor(FColor(187,106,86)), FLinearColor::FromSRGBColor(FColor(133,145,157))};
    int32 Indices[2];
    UMaterialInstanceDynamic* Materials[2] = {};
    for (int32 I=0; I<2; ++I)
    {
        Indices[I]=Body->GetMaterialIndex(Slots[I]);
        auto* Base=Indices[I]!=INDEX_NONE ? Body->GetMaterial(Indices[I]) : nullptr;
        FLinearColor Original; float BeforeRough=0.f, BeforeMetal=0.f;
        if (!Base || !Base->GetVectorParameterValue(Tint,Original) ||
            !Base->GetScalarParameterValue(Rough,BeforeRough) || !Base->GetScalarParameterValue(Metal,BeforeMetal))
        {
            UE_LOG(LogTemp,Warning,TEXT("CROSSLINE_WORKWEAR skipped slot=%s material=%s missing base parameter"),*Slots[I].ToString(),*GetNameSafe(Base));
            return;
        }
        auto* MID=UMaterialInstanceDynamic::Create(Base,Body);
        if(!MID) return;
        MID->SetVectorParameterValue(Tint,Colors[I]);
        MID->SetScalarParameterValue(Rough,.76f);
        MID->SetScalarParameterValue(Metal,.12f);
        FLinearColor Read; float R=0.f,M=0.f;
        if(!MID->GetVectorParameterValue(Tint,Read) || !Read.Equals(Colors[I],.001f) ||
           !MID->GetScalarParameterValue(Rough,R) || !FMath::IsNearlyEqual(R,.76f) ||
           !MID->GetScalarParameterValue(Metal,M) || !FMath::IsNearlyEqual(M,.12f)) return;
        Materials[I]=MID;
    }
    if (Indices[0]==Indices[1]) return;
    for(int32 I=0; I<2; ++I) Body->SetMaterial(Indices[I],Materials[I]);
    UE_LOG(LogTemp,Display,TEXT("CROSSLINE_WORKWEAR applied actor=%s torso_slot=%d limbs_slot=%d both_verified=1"),
           *GetNameSafe(Body->GetOwner()),Indices[0],Indices[1]);
}
}

void AShooterNPC::BeginPlay()
{
	Super::BeginPlay();
    ApplyCrosslineWorkwear(GetMesh());

	// spawn the weapon
	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = this;
	SpawnParams.Instigator = this;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	Weapon = GetWorld()->SpawnActor<AShooterWeapon>(WeaponClass, GetActorTransform(), SpawnParams);
}

void AShooterNPC::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	Super::EndPlay(EndPlayReason);

	// clear the death timer
	GetWorld()->GetTimerManager().ClearTimer(DeathTimer);
}

float AShooterNPC::TakeDamage(float Damage, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	// ignore if already dead
	if (bIsDead)
	{
		return 0.0f;
	}

	// Reduce HP
	CurrentHP -= Damage;

	// Have we depleted HP?
	if (CurrentHP <= 0.0f)
	{
		Die();
	}

	return Damage;
}

void AShooterNPC::AttachWeaponMeshes(AShooterWeapon* WeaponToAttach)
{
	const FAttachmentTransformRules AttachmentRule(EAttachmentRule::SnapToTarget, false);

	// attach the weapon actor
	WeaponToAttach->AttachToActor(this, AttachmentRule);

	// attach the weapon meshes
	WeaponToAttach->GetFirstPersonMesh()->AttachToComponent(GetFirstPersonMesh(), AttachmentRule, FirstPersonWeaponSocket);
    // The template NPC uses the two-hand ABP_TP_Rifle pose, independent of its gameplay class.
    // Only swap the world representation. Never change the action, damage or timing data.
    auto* WorldModel=WeaponToAttach->GetThirdPersonMesh();
    if(auto* Visual=LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/Weapons/Rifle/Meshes/SKM_Rifle.SKM_Rifle")))
    {
        WorldModel->SetSkeletalMeshAsset(Visual);
    }
    WorldModel->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::None);
    WorldModel->SetOwnerNoSee(false);
    WorldModel->SetOnlyOwnerSee(false);
    WorldModel->SetHiddenInGame(false);
    WorldModel->SetVisibility(true);
    WorldModel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    WorldModel->AttachToComponent(GetMesh(),AttachmentRule,ThirdPersonWeaponSocket);
    WeaponToAttach->GetFirstPersonMesh()->SetHiddenInGame(true);
}

void AShooterNPC::PlayFiringMontage(UAnimMontage* Montage)
{
    // A compact world-space pulse follows the authored prop socket, depth-tested against scenery.
    if(!Weapon || !GetWorld() || GetNetMode()==NM_DedicatedServer)return;
    auto* Mesh3D=Weapon->GetThirdPersonMesh();
    static const FName Tip(TEXT("Muzzle"));
    if(!Mesh3D || !Mesh3D->DoesSocketExist(Tip))return;
    if(auto* Lines=GetWorld()->GetLineBatcher(UWorld::ELineBatcherType::WorldPersistent))
    {
        const FVector At=Mesh3D->GetSocketLocation(Tip);
        const FLinearColor Amber(1.f,.36f,.045f);
        Lines->DrawPoint(At,Amber,10.f,SDPG_World,.058f);
        Lines->DrawPoint(At,FLinearColor(1.f,.92f,.62f),5.f,SDPG_World,.055f);
        for(int I=0;I<5;++I)
        {
            const float A=I*UE_TWO_PI/5.f;
            const FVector Ray=GetActorRightVector()*FMath::Cos(A)+FVector::UpVector*FMath::Sin(A);
            Lines->DrawLine(At,At+Ray*(I%2?5.f:8.f),Amber,SDPG_World,1.6f,.055f);
        }
    }
}

void AShooterNPC::AddWeaponRecoil(float Recoil)
{
	// unused
}

void AShooterNPC::UpdateWeaponHUD(int32 CurrentAmmo, int32 MagazineSize)
{
	// unused
}

FVector AShooterNPC::GetWeaponTargetLocation()
{
	// start aiming from the camera location
	const FVector AimSource = GetFirstPersonCameraComponent()->GetComponentLocation();

	FVector AimDir, AimTarget = FVector::ZeroVector;

	// do we have an aim target?
	if (bUseCrossAimSample || CurrentAimTarget)
	{
		// target the actor location
		AimTarget = bUseCrossAimSample ? CrossAimSample : CurrentAimTarget->GetActorLocation();

		// apply a vertical offset to target head/feet
		AimTarget.Z += FMath::RandRange(MinAimOffsetZ, MaxAimOffsetZ);

		// get the aim direction and apply randomness in a cone
		AimDir = (AimTarget - AimSource).GetSafeNormal();
		AimDir = UKismetMathLibrary::RandomUnitVectorInConeInDegrees(AimDir, AimVarianceHalfAngle*(bUseCrossAimSample?CrossAimScale:1.f));

	} else {

		// no aim target, so just use the camera facing
		AimDir = UKismetMathLibrary::RandomUnitVectorInConeInDegrees(GetFirstPersonCameraComponent()->GetForwardVector(), AimVarianceHalfAngle);

	}

	// calculate the unobstructed aim target location
	AimTarget = AimSource + (AimDir * AimRange);

	// run a visibility trace to see if there's obstructions
	FHitResult OutHit;

	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(this);

	GetWorld()->LineTraceSingleByChannel(OutHit, AimSource, AimTarget, ECC_Visibility, QueryParams);

	// return either the impact point or the trace end
	return OutHit.bBlockingHit ? OutHit.ImpactPoint : OutHit.TraceEnd;
}

void AShooterNPC::AddWeaponClass(const TSubclassOf<AShooterWeapon>& InWeaponClass)
{
	// unused
}

void AShooterNPC::OnWeaponActivated(AShooterWeapon* InWeapon)
{
	// unused
}

void AShooterNPC::OnWeaponDeactivated(AShooterWeapon* InWeapon)
{
	// unused
}

void AShooterNPC::OnSemiWeaponRefire()
{
	// are we still shooting?
	if (bIsShooting)
	{
		// fire the weapon
		Weapon->StartFiring();
	}
}

void AShooterNPC::Die()
{
	// ignore if already dead
	if (bIsDead)
	{
		return;
	}

	// raise the dead flag
	bIsDead = true;

	// grant the death tag to the character
	Tags.Add(DeathTag);

	// call the delegate
	OnPawnDeath.Broadcast();

	// disable capsule collision
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	// stop movement
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->StopActiveMovement();

	// enable ragdoll physics on the third person mesh
	GetMesh()->SetCollisionProfileName(RagdollCollisionProfile);
	GetMesh()->SetSimulatePhysics(true);
	GetMesh()->SetPhysicsBlendWeight(1.0f);

	// schedule actor destruction
	GetWorld()->GetTimerManager().SetTimer(DeathTimer, this, &AShooterNPC::DeferredDestruction, DeferredDestructionTime, false);
}

void AShooterNPC::DeferredDestruction()
{
	Destroy();
}

void AShooterNPC::StartShooting(AActor* ActorToShoot)
{
    if(!Weapon || CurrentHP<=0 || CrossIsBlind())return;
	// save the aim target
	CurrentAimTarget = ActorToShoot;
    if(ActorToShoot) bUseCrossAimSample=false;

	// raise the flag
	bIsShooting = true;

	// signal the weapon
	Weapon->StartFiring();
}

void AShooterNPC::StopShooting()
{
	// lower the flag
	bIsShooting = false;
    bUseCrossAimSample=false;
    CurrentAimTarget=nullptr;

	// signal the weapon
	if(Weapon) Weapon->StopFiring();
}

void AShooterNPC::CrossBlind(double ForSeconds)
{
    BlindUntil=FMath::Max(BlindUntil,GetWorld()->GetTimeSeconds()+ForSeconds);StopShooting();
}
bool AShooterNPC::CrossIsBlind()const{return GetWorld()->GetTimeSeconds()<BlindUntil;}
