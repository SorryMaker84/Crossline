#pragma once
#include "CrosslineUtilityTypes.h"
#include "GameFramework/Actor.h"
#include "CrosslineGadget.generated.h"
class UProjectileMovementComponent;
class UStaticMeshComponent;
class UStaticMesh;
class UMaterialInterface;
UCLASS()
class ACrosslineGadget : public AActor
{
    GENERATED_BODY()
public:
    ACrosslineGadget();
    void Launch(const FVector& Direction, ECrossUtilityKind Kind = ECrossUtilityKind::Flash);
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void Tick(float DeltaSeconds) override;
    const FCrossUtilityReceipt& CrossGetUtilityReceipt() const { return Receipt; }
    static FText DisplayName(ECrossUtilityKind Kind);
    static bool MistBlocksSight(UWorld* World, const FVector& From, const FVector& To);
private:
    UPROPERTY() TObjectPtr<UStaticMesh> MistPlane;
    UPROPERTY() TObjectPtr<UMaterialInterface> MistMaterial;
    UPROPERTY() UProjectileMovementComponent* Movement;
    UPROPERTY() UStaticMeshComponent* Visual;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Pieces;
    TArray<FVector> PieceOffsets;
    TArray<FVector> PieceScales;
    FCrossUtilityReceipt Receipt;
    bool bLaunched = false;
    FTimerHandle Fuse;
    FTimerHandle Periodic;
    FTimerHandle Expiration;
    void Burst();
    void RunPulse();
    void Expire();
    bool CanResolve() const;
    bool HasClearSight(const FVector& From, const FVector& To, const AActor* Target) const;
    void AddPiece(const TCHAR* Shape, const FVector& Offset, const FVector& Scale, const FRotator& Rot, const FLinearColor& Tint);
    void BuildCue();
    void BuildMist();
    void UpdateMist();
    float MistDensity() const;
    void PlayCue() const;
};
