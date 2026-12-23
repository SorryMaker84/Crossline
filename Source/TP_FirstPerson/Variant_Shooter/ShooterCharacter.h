// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemInterface.h"
#include "Sprint/CrosslineSprintComponent.h"
#include "CrosslineFootfalls.h"
#include "TP_FirstPersonCharacter.h"
#include "ShooterWeaponHolder.h"
#include "Camera/CameraTypes.h"
#include "ShooterCharacter.generated.h"

class AShooterWeapon;
enum class ECrossUtilityKind : uint8;
class UInputAction;
class UInputComponent;
class UPawnNoiseEmitterComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FBulletCountUpdatedDelegate, int32, MagazineSize, int32, Bullets);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDamagedDelegate, float, LifePercent);

/**
 *  A player controllable first person shooter character
 *  Manages a weapon inventory through the IShooterWeaponHolder interface
 *  Manages health and death
 */
UCLASS(abstract)
class TP_FIRSTPERSON_API AShooterCharacter : public ATP_FirstPersonCharacter, public IShooterWeaponHolder, public IAbilitySystemInterface
{
	GENERATED_BODY()
	
	/** AI Noise emitter component */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UPawnNoiseEmitterComponent* PawnNoiseEmitter;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Abilities", meta=(AllowPrivateAccess="true"))
    TObjectPtr<UCrosslineSprintComponent> CrossSprint;

    UPROPERTY(VisibleAnywhere, Category="Audio")
    TObjectPtr<class UAudioComponent> FootfallAudio;
    FCrossFootfallCadence FootfallCadence;
    bool bLeftFootfall = false;
    void UpdateFootfalls(float Delta);

protected:

	/** Fire weapon input action */
	UPROPERTY(EditAnywhere, Category ="Input")
	UInputAction* FireAction;

	/** Switch weapon input action */
	UPROPERTY(EditAnywhere, Category ="Input")
	UInputAction* SwitchWeaponAction;

	/** Name of the first person mesh weapon socket */
	UPROPERTY(EditAnywhere, Category ="Weapons")
	FName FirstPersonWeaponSocket = FName("HandGrip_R");

	/** Name of the third person mesh weapon socket */
	UPROPERTY(EditAnywhere, Category ="Weapons")
	FName ThirdPersonWeaponSocket = FName("HandGrip_R");

	/** Max distance to use for aim traces */
	UPROPERTY(EditAnywhere, Category ="Aim", meta = (ClampMin = 0, ClampMax = 100000, Units = "cm"))
	float MaxAimDistance = 10000.0f;

	/** Max HP this character can have */
	UPROPERTY(EditAnywhere, Category="Health")
	float MaxHP = 500.0f;

	/** Current HP remaining to this character */
	float CurrentHP = 0.0f;

	/** Team ID for this character*/
	UPROPERTY(EditAnywhere, Category="Team")
	uint8 TeamByte = 0;

	/** Actor tag to grant this character when it dies */
	UPROPERTY(EditAnywhere, Category="Team")
	FName DeathTag = FName("Dead");

	/** Tag to pass to weapons and projectiles to identify their AI perception noise as player-generated */
	UPROPERTY(EditAnywhere, Category="Tags")
	FName PlayerTag = FName("Player");

	/** List of weapons picked up by the character */
	TArray<AShooterWeapon*> OwnedWeapons;

	/** Weapon currently equipped and ready to shoot with */
	TObjectPtr<AShooterWeapon> CurrentWeapon;

	// Existing Blueprint defaults may serialize this value. GameMode owns round restarts.
	UPROPERTY(EditAnywhere, Category ="Destruction", meta = (ClampMin = 0, ClampMax = 10, Units = "s"))
	float RespawnTime = 5.0f;


public:

	/** Bullet count updated delegate */
	FBulletCountUpdatedDelegate OnBulletCountUpdated;

	/** Damaged delegate */
	FDamagedDelegate OnDamaged;

public:

	/** Constructor */
	AShooterCharacter(const FObjectInitializer& ObjectInitializer=FObjectInitializer::Get());

    virtual void CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult) override;
    virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
    UCrosslineSprintComponent* GetCrossSprint() const { return CrossSprint; }
    bool CrossHasGameplayInput() const { return bCrossInputActive; }
    void CrossSprintHeld(bool bHeld);
    void CrossBeginPlanting();

private:
    // Held by this Pawn only; a new round creates a fresh character.
    UPROPERTY(Transient)
    FMinimalViewInfo CrossOutView;
    bool bCrossOutViewLocked=false;

protected:

	/** Gameplay initialization */
	virtual void BeginPlay() override;

	/** Gameplay cleanup */
	virtual void EndPlay(EEndPlayReason::Type EndPlayReason) override;
    virtual void PossessedBy(AController* NewController) override;
    virtual void UnPossessed() override;

	/** Set up input action bindings */
	virtual void SetupPlayerInputComponent(UInputComponent* InputComponent) override;

public:

	/** Handle incoming damage */
	virtual float TakeDamage(float Damage, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

public:

	/** Handles aim inputs from either controls or UI interfaces */
	virtual void DoAim(float Yaw,float Pitch) override;

	/** Handles move inputs from either controls or UI interfaces */
	virtual void DoMove(float Right, float Forward)  override;

	/** Handles jump start inputs from either controls or UI interfaces */
	virtual void DoJumpStart()  override;

	/** Handles jump end inputs from either controls or UI interfaces */
	virtual void DoJumpEnd()  override;

	/** Handles start firing input */
	UFUNCTION(BlueprintCallable, Category="Input")
	void DoStartFiring();

	/** Handles stop firing input */
	UFUNCTION(BlueprintCallable, Category="Input")
	void DoStopFiring();

	/** Handles switch weapon input */
	UFUNCTION(BlueprintCallable, Category="Input")
	void DoSwitchWeapon();

public:

	//~Begin IShooterWeaponHolder interface

	/** Attaches a weapon's meshes to the owner */
	virtual void AttachWeaponMeshes(AShooterWeapon* Weapon) override;

	/** Plays the firing montage for the weapon */
	virtual void PlayFiringMontage(UAnimMontage* Montage) override;

	/** Applies weapon recoil to the owner */
	virtual void AddWeaponRecoil(float Recoil) override;

	/** Updates the weapon's HUD with the current ammo count */
	virtual void UpdateWeaponHUD(int32 CurrentAmmo, int32 MagazineSize) override;

	/** Calculates and returns the aim location for the weapon */
	virtual FVector GetWeaponTargetLocation() override;

	/** Gives a weapon of this class to the owner */
	virtual void AddWeaponClass(const TSubclassOf<AShooterWeapon>& WeaponClass) override;

	/** Activates the passed weapon */
	virtual void OnWeaponActivated(AShooterWeapon* Weapon) override;

	/** Deactivates the passed weapon */
	virtual void OnWeaponDeactivated(AShooterWeapon* Weapon) override;

	/** Notifies the owner that the weapon cooldown has expired and it's ready to shoot again */
	virtual void OnSemiWeaponRefire() override;

	//~End IShooterWeaponHolder interface

protected:

	/** Returns true if the character already owns a weapon of the given class */
	AShooterWeapon* FindWeaponOfType(TSubclassOf<AShooterWeapon> WeaponClass) const;

	/** Called when this character's HP is depleted */
	void Die();

	/** Called to allow Blueprint code to react to this character's death */
	UFUNCTION(BlueprintImplementableEvent, Category="Shooter", meta = (DisplayName = "On Death"))
	void BP_OnDeath();

public:

	/** Returns true if the character is dead */
	bool IsDead() const;
    virtual void Tick(float DeltaSeconds) override;

    void CrossEquip(TSubclassOf<AShooterWeapon> Pistol,TSubclassOf<AShooterWeapon> Rifle);
    void CrossSelect(int32 Slot);
    void CrossReload();
    bool CrossIsReloading() const;
    void CrossUse();
    void CrossWalk(bool bDown);
    void CrossCrouch(bool bDown);
    void CrossSetGameplayInput(bool bEnabled);
    bool CrossIsWalking() const;
    float CrossLookSensitivity() const{return CrossLookScale;}
    void SetCrossLookSensitivity(float Scale);
    void CrossFlash(double Seconds);
    float CrossFlashAlpha() const;
    FText CrossLoadout()const;
    int32 CrossHP()const{return FMath::Max(0,FMath::CeilToInt(CurrentHP));}
    float CrossHealthFraction() const { return MaxHP>0.f?FMath::Clamp(CurrentHP/MaxHP,0.f,1.f):0.f; }
    int32 CrossSlotIndex()const{return CrossSlot;}
    ECrossUtilityKind CrossUtilityKind()const{return SelectedUtility;}
    int32 CrossUtilityCharges(ECrossUtilityKind Kind)const;
    FText CrossUtilitySelectionNotice() const;
    int32 CrossSelectedUtilityCharges()const;
    int32 CrossGadgets()const{return CrossSelectedUtilityCharges();}
    void CrossSelectUtility(ECrossUtilityKind Kind);
    AShooterWeapon* CrossGun()const{return CurrentWeapon;}
private:
    bool CrossAllowed() const;
    bool CrossIsPlanting() const;
    float CrossPlantPose = 0.f;
    float SprintViewWeight = 0.f;
    float SprintStridePhase = 0.f;
    void CrossAnimate(float DeltaSeconds);
    UPROPERTY(Transient) TObjectPtr<USkeletalMeshComponent> RifleViewArms;
    UPROPERTY(Transient) TObjectPtr<USkeletalMeshComponent> RifleViewProp;
    UPROPERTY(Transient) TArray<TObjectPtr<class UAnimSequence>> RifleViewArmClips;
    UPROPERTY(Transient) TArray<TObjectPtr<class UAnimSequence>> RifleViewPropClips;
    bool AnimateRifleView(UCameraComponent* Cam,double Now,float Equip,float Shot,float DeltaSeconds);
    void ClearRifleView();
    bool bRifleViewActive=false,bRifleViewFailed=false;
    bool bRifleViewRestoreArms=false,bRifleViewRestoreProp=false;
    int32 RifleViewLastAction=INDEX_NONE;
    TWeakObjectPtr<USkeletalMeshComponent> RifleViewOriginalProp;

    UPROPERTY() TObjectPtr<AShooterWeapon> CrossPistol;
    UPROPERTY() TObjectPtr<AShooterWeapon> CrossRifle;
    UPROPERTY() TObjectPtr<class UStaticMeshComponent> CrossBlade;
    UPROPERTY() TObjectPtr<class UStaticMeshComponent> CrossGrip;
    UPROPERTY() TObjectPtr<class UStaticMeshComponent> CrossUtility;
    UPROPERTY() TObjectPtr<class USceneComponent> CrossViewMount;
    UPROPERTY() TObjectPtr<class UStaticMeshComponent> CrossTip;
    UPROPERTY() TObjectPtr<class UStaticMeshComponent> CrossGuard;
    TOptional<FVector> CrossCameraBase;
    void CrossEnsureViewMount();
    void CrossAttachViewGun(AShooterWeapon* Gun);
    double CrossShotAt=-100,CrossThrowAt=-100;
    double CrossMouseCaptureUntil=0;
    bool bCrossInputActive=false;
    bool bCrossCrouchRequested=false;
    float CrossLookScale=1.f;
    FTimerHandle CrossReloadTimer;
    double EquipAt=0,MeleeAt=0,FlashUntil=0;
    FVector CrossViewPosition=FVector(34,14,-13);
    int32 CrossSlot=0;
    int32 CrossLastFirearmSlot=0;
    ECrossUtilityKind SelectedUtility=static_cast<ECrossUtilityKind>(0);
    int32 UtilityStock[4]={};
    ECrossUtilityKind CrossDeniedUtility=static_cast<ECrossUtilityKind>(0);
    bool bCrossUtilityUseBlocked=false;
    double CrossUtilityNoticeUntil=-1.;
    void CrossInitializeUtilities();
    void CrossConsumeSelectedUtility();
public:

	/** Sets the team ID for this character */
	void SetTeam(uint8 Team);
};
