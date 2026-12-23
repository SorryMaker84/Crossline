// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "ShooterPlayerController.generated.h"

class UInputMappingContext;
class UInputAction;
class UEnhancedInputComponent;
class UEnhancedInputLocalPlayerSubsystem;
class AShooterCharacter;
class UShooterBulletCounterUI;

/**
 * Routes local input and observes the current pawn's health and ammunition.
 * GameMode starts the next pawn when the next round begins.
 */
UCLASS(abstract, config="Game")
class TP_FIRSTPERSON_API AShooterPlayerController : public APlayerController
{
	GENERATED_BODY()
public:
    using Super::InputKey;
    virtual bool InputKey(const FInputKeyEventArgs& Params) override;
    virtual void FlushPressedKeys() override;

protected:

	/** Input mapping contexts for this player */
	UPROPERTY(EditAnywhere, Category="Input|Input Mappings")
	TArray<UInputMappingContext*> DefaultMappingContexts;

	/** Input Mapping Contexts */
	UPROPERTY(EditAnywhere, Category="Input|Input Mappings")
	TArray<UInputMappingContext*> MobileExcludedMappingContexts;

	/** Mobile controls widget to spawn */
	UPROPERTY(EditAnywhere, Category="Input|Touch Controls")
	TSubclassOf<UUserWidget> MobileControlsWidgetClass;

	/** Pointer to the mobile controls widget */
	UPROPERTY()
	TObjectPtr<UUserWidget> MobileControlsWidget;

	/** If true, the player will use UMG touch controls even if not playing on mobile platforms */
	UPROPERTY(EditAnywhere, Config, Category = "Input|Touch Controls")
	bool bForceTouchControls = false;

	/** Character class retained for existing controller Blueprint defaults */
	UPROPERTY(EditAnywhere, Category="Shooter|Respawn")
	TSubclassOf<AShooterCharacter> CharacterClass;

	/** Type of bullet counter UI widget to spawn */
	UPROPERTY(EditAnywhere, Category="Shooter|UI")
	TSubclassOf<UShooterBulletCounterUI> BulletCounterUIClass;

	/** Tag to grant the possessed pawn to flag it as the player */
	UPROPERTY(EditAnywhere, Category="Shooter|Player")
	FName PlayerPawnTag = FName("Player");

	/** Pointer to the bullet counter UI widget */
	UPROPERTY()
	TObjectPtr<UShooterBulletCounterUI> BulletCounterUI;

	/** Team ID for this player */
	uint8 TeamByte = 0;

	/** Team identifiers stored by controller Blueprints */
	UPROPERTY(EditAnywhere, Category="Shooter|Team")
	TArray<FName> TeamTags;

protected:

	/** Gameplay Initialization */
	virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Initialize input bindings */
	virtual void SetupInputComponent() override;

	/** Pawn initialization */
	virtual void OnPossess(APawn* InPawn) override;

	/** Called when the bullet count on the possessed pawn is updated */
	UFUNCTION()
	void OnBulletCountUpdated(int32 MagazineSize, int32 Bullets);

	/** Called when the possessed pawn is damaged */
	UFUNCTION()
	void OnPawnDamaged(float LifePercent);

	/** Returns true if the player should use UMG touch controls */
	bool ShouldUseTouchControls() const;

public:

	/** Assigns a team ID to this player */
	void SetTeam(uint8 Team);
private:
    void CrossChangeArena(); void CrossMenuQuit(); void CrossEnter(); void CrossHoldRecap(); void CrossOpenMenuLookSettings(); void CrossEscape(); void CrossOpenAbandon(); void CrossLookDecrease(); void CrossLookIncrease(); void CrossLookReset(); void CrossDimFlash242(); void CrossConfirmAbandon(); void CrossOne(); void CrossTwo(); void CrossBuyPadOne(); void CrossBuyPadTwo(); void CrossThree(); void CrossFour(); void CrossFive(); void CrossSix();
    void CrossEight();
    void CrossBuyArmor();
    void CrossKey(int32 Slot); void CrossReloadKey(); void CrossWalkDown(); void CrossWalkUp();
    // The controller keeps this context across Pawn replacements. Never edit the shared IMC assets.
    UPROPERTY(Transient)
    TObjectPtr<UInputMappingContext> SprintContext;
    UPROPERTY(Transient)
    TObjectPtr<UInputAction> SprintAction;
    TWeakObjectPtr<UEnhancedInputLocalPlayerSubsystem> SprintSubsystem;
    TWeakObjectPtr<UEnhancedInputComponent> SprintInput;
    TArray<uint32, TInlineAllocator<3>> SprintBindings;
    void RegisterSprintInput(UEnhancedInputLocalPlayerSubsystem& Subsystem);
    void UnregisterSprintInput();
    void CrossSprintDown();
    void CrossSprintUp();
    void CrossCrouchDown(); void CrossCrouchUp(); void CrossObjectiveDown(); void CrossObjectiveUp();
    void CrossScoreboardDown(); void CrossScoreboardUp();
};
