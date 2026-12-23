#pragma once

#include "CoreMinimal.h"
#include "Engine/TimerHandle.h"

class APawn;
class ULineBatchComponent;
class UWorld;
class UStaticMeshComponent;
struct FHitResult;

enum class ECrossImpactSurface : uint8 { Concrete, Metal };

struct FCrossImpactStamp
{
    uint32 Serial = 0;
    FVector Location = FVector::ZeroVector;
    FVector Normal = FVector::ZeroVector;
    ECrossImpactSurface Surface = ECrossImpactSurface::Concrete;
    int32 MarkTriangles = 0; // Submitted surface triangles, not visible-pixel evidence.
    int32 MarkPrimitiveCount = 0; // Registered scene primitives plus submitted batch primitives.
    int32 ProjectionSamples = 0;
    uint8 SurfaceMobility = 0;
    bool bHasDebugMeshMaterial = false;
    float BurstSeconds = 0.f;
};

class FCrosslineImpactPresentation
{
public:
    const FCrossImpactStamp& GetLast() const { return Last; }
    void Clear(UWorld* World);
    void OnSceneryImpact(APawn& Shooter, const FHitResult& Hit, const FVector& ShotStart);
private:
    static constexpr int32 MarkSlots = 12;
    FCrossImpactStamp Last;
    void ClearSlot(UWorld* World, int32 Slot);
    ULineBatchComponent* ResolveLines(APawn& Shooter);
    TWeakObjectPtr<ULineBatchComponent> OwnedLines;
    uint32 Batches[MarkSlots]{};
    TWeakObjectPtr<UStaticMeshComponent> SurfaceMarks[MarkSlots];
    FTimerHandle SurfaceMarkTimers[MarkSlots];
};
