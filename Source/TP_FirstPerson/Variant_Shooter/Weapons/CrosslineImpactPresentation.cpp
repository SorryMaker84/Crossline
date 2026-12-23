#include "CrosslineImpactPresentation.h"

#include "CollisionQueryParams.h"
#include "Components/LineBatchComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "TimerManager.h"
#include "CrosslineWeaponFeedback.h"
#include "Engine/Engine.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInterface.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"

namespace
{
    constexpr float MarkLife = 11.0f;
    constexpr float BurstLife = .20f;
    constexpr int32 Sides = 9;

    TAutoConsoleVariable<int32> CVarImpact(
        TEXT("Crossline.ImpactEffects"), 1, TEXT("Local scenery marks, bursts and impact sounds (0/1)."));
    TAutoConsoleVariable<int32> CVarTracer(
        TEXT("Crossline.ImpactTracer"), 0, TEXT("Optional sparse near-impact streak; cosmetic only (0/1)."));

    ECrossImpactSurface ClassifySurface(const UPrimitiveComponent& Surface)
    {
        static const FName MetalTag(TEXT("CrossImpactMetal"));
        static const FName ConcreteTag(TEXT("CrossImpactConcrete"));
        if (Surface.ComponentHasTag(MetalTag)) return ECrossImpactSurface::Metal;
        if (Surface.ComponentHasTag(ConcreteTag)) return ECrossImpactSurface::Concrete;
        for (int32 Slot = 0, Num = Surface.GetNumMaterials(); Slot < Num; ++Slot)
        {
            const UMaterialInterface* Material = Surface.GetMaterial(Slot);
            if (!Material) continue;
            const FString Name = Material->GetName();
            if (Name == TEXT("M_CL_Concrete") || Name == TEXT("M_CL_Asphalt")) return ECrossImpactSurface::Concrete;
            if (Name == TEXT("M_CL_Corrugated") || Name == TEXT("M_CL_SafetySteel") ||
                Name == TEXT("M_CL_CartFinish") || Name == TEXT("M_Transfer_Zinc")) return ECrossImpactSurface::Metal;
        }
        return ECrossImpactSurface::Concrete;
    }

    bool ProjectVertex(UPrimitiveComponent& Surface, const FVector& Base, const FVector& N, FVector& Out)
    {
        FCollisionQueryParams Params(SCENE_QUERY_STAT(CrosslineImpactPatch), false);
        FHitResult Sample;
        if (!Surface.LineTraceComponent(Sample, Base + N * 4., Base - N * 3., Params) || Sample.bStartPenetrating ||
            FVector::DotProduct(Sample.ImpactNormal, N) < .85 || FMath::Abs(FVector::DotProduct(Sample.ImpactPoint - Base, N)) > 2.0)
        {
            return false;
        }
        Out = Sample.ImpactPoint + N * .34; // Cosmetic depth bias; stays on the original collision face.
        return true;
    }

    UStaticMeshComponent* SpawnSolidPock(UPrimitiveComponent& Surface, const FVector& P, const FVector& N,
        const FVector& U, const FVector& V, bool bMetal, FRandomStream& Rng, int32& Samples, const TCHAR*& Reason)
    {
        AActor* Owner = Surface.GetOwner();
        if (!IsValid(Owner) || Owner->IsActorBeingDestroyed())
        {
            Reason = TEXT("surface_owner_invalid");
            return nullptr;
        }

        // Both assets already ship with Crossline (Cylinder is also used by the held items).
        static TWeakObjectPtr<UStaticMesh> MeshCache;
        static TWeakObjectPtr<UMaterialInterface> DarkCache;
        if (!MeshCache.IsValid()) MeshCache = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
        if (!DarkCache.IsValid()) DarkCache = LoadObject<UMaterialInterface>(nullptr,
            TEXT("/Game/Crossline/Maps/TransferMaterials/M_Transfer_Dark.M_Transfer_Dark"));
        if (!MeshCache.IsValid())
        {
            Reason = TEXT("cylinder_asset_missing");
            return nullptr;
        }
        UMaterialInterface* Material = DarkCache.Get();
        if (!Material) Material = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));

        // A compact imprint at actual contact: discard the large pock near an unsupported edge
        // rather than bridging an adjacent face. At the exact edge, use a tiny center fragment.
        const double Shape = bMetal ? .71 : .88;
        double Size = bMetal ? 7.4 : 8.0;
        bool bFullRim = false;
        const double Spin = Rng.FRand() * 2.0 * PI;
        const FVector SpinU = FMath::Cos(Spin) * U + FMath::Sin(Spin) * V;
        const FVector SpinV = FVector::CrossProduct(N, SpinU).GetSafeNormal();
        for (int32 Attempt = 0; Attempt < 3; ++Attempt, Size *= .64)
        {
            Samples = 0;
            for (int32 I = 0; I < 8; ++I)
            {
                const double A = static_cast<double>(I) * PI / 4.;
                const FVector Off = Size * (SpinU * FMath::Cos(A) + SpinV * (Shape * FMath::Sin(A)));
                FVector OnSurface;
                if (ProjectVertex(Surface, P + Off, N, OnSurface)) ++Samples;
            }
            if (Samples == 8)
            {
                bFullRim = true;
                break;
            }
        }
        if (!bFullRim) Size = 1.9;

        UStaticMeshComponent* Mark = NewObject<UStaticMeshComponent>(Owner, NAME_None, RF_Transient);
        Mark->SetMobility(EComponentMobility::Movable);
        Mark->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mark->SetGenerateOverlapEvents(false);
        Mark->SetCanEverAffectNavigation(false);
        Mark->SetCastShadow(false);
        Mark->SetReceivesDecals(false);
        Mark->SetStaticMesh(MeshCache.Get());
        if (Material)
        {
            Mark->SetMaterial(0, Material);
            if (!DarkCache.IsValid())
            {
                if (UMaterialInstanceDynamic* Tint = Mark->CreateDynamicMaterialInstance(0, Material))
                    Tint->SetVectorParameterValue(TEXT("Color"), FLinearColor(.026f, .017f, .012f));
            }
        }
        // Absolute scale protects the patch from enormous/non-uniform scale on blockout walls.
        // Relative position and rotation remain attached, so moving visuals do not leave a floating mark.
        Mark->SetAbsolute(false, false, true);
        Mark->SetupAttachment(&Surface);
        const FVector Bounds = MeshCache->GetBounds().BoxExtent;
        const FVector Scale(Size / FMath::Max(1., Bounds.X), Size * Shape / FMath::Max(1., Bounds.Y),
            .58 / FMath::Max(1., Bounds.Z));
        const FQuat Rot = FRotationMatrix::MakeFromZX(N, SpinU).ToQuat();
        Mark->SetWorldTransform(FTransform(Rot, P + N * 1.9, Scale));
        Owner->AddInstanceComponent(Mark);
        Mark->RegisterComponent();
        if (!Mark->IsRegistered() || !Mark->GetStaticMesh())
        {
            Mark->DestroyComponent();
            Reason = TEXT("registration_failed");
            return nullptr;
        }
        // Some attachment paths update the relative transform during registration. Set it once
        // more after the component is in the scene so this is a real world-space contact point.
        Mark->SetWorldTransform(FTransform(Rot, P + N * 1.9, Scale));
        Reason = !Material ? TEXT("component_default_material") :
            (bFullRim ? (DarkCache.IsValid() ? TEXT("component_dark_material") : TEXT("component_tinted_material")) : TEXT("component_edge_fragment"));
        return Mark;
    }
    int32 DrawPatch(ULineBatchComponent& Lines, UPrimitiveComponent& Surface, const FVector& P, const FVector& N,
                    const FVector& U, const FVector& V, bool bMetal, uint32 Id, FRandomStream& Rng)
    {
        // Resample both rims on the same component and face. At a corner we drop unsupported wedges
        // instead of projecting a square through the neighboring wall or leaving a floating edge.
        if (Surface.Mobility == EComponentMobility::Movable) return 0;
        TArray<FVector> Verts;
        Verts.Init(P + N * .34, 1 + 2 * Sides);
        bool InnerOk[Sides]{};
        bool OuterOk[Sides]{};
        const double Radius = bMetal ? 4.5 : 6.0;
        const double Spin = static_cast<double>(Rng.FRand()) * 2.0 * PI;
        for (int32 I = 0; I < Sides; ++I)
        {
            const double Angle = Spin + 2.0 * PI * I / Sides;
            const double R = Radius * Rng.FRandRange(.80f, 1.13f);
            const FVector Offset = (U * FMath::Cos(Angle) + V * FMath::Sin(Angle)) * R;
            InnerOk[I] = ProjectVertex(Surface, P + Offset * .63, N, Verts[1 + I]);
            OuterOk[I] = ProjectVertex(Surface, P + Offset, N, Verts[1 + Sides + I]);
        }

        TArray<int32> Core, Rim;
        for (int32 I = 0; I < Sides; ++I)
        {
            const int32 J = (I + 1) % Sides;
            if (!InnerOk[I] || !InnerOk[J]) continue;
            // Clockwise viewed from the impact normal, matching UE's front-face mesh winding.
            Core.Append({0, 1 + J, 1 + I});
            if (OuterOk[I] && OuterOk[J])
            {
                Rim.Append({1 + I, 1 + J, 1 + Sides + J, 1 + I, 1 + Sides + J, 1 + Sides + I});
            }
        }
        if (Core.IsEmpty()) return 0;
        // The compact built-in mesh batch uses Engine.DebugMeshMaterial. Use planar strokes as
        // a fallback if that default material isn't available in a given package/configuration.
        const FColor Dark = bMetal ? FColor(25, 30, 32) : FColor(27, 21, 18);
        const FColor Lip = bMetal ? FColor(145, 152, 148) : FColor(101, 82, 63);
        if (GEngine && GEngine->DebugMeshMaterial)
        {
            Lines.DrawMesh(Verts, Core, Dark, SDPG_World, MarkLife, Id);
            if (!Rim.IsEmpty()) Lines.DrawMesh(Verts, Rim, Lip, SDPG_World, MarkLife, Id);
            return (Core.Num() + Rim.Num()) / 3;
        }
        for (int32 I = 0; I < Sides; ++I)
        {
            if (InnerOk[I]) Lines.DrawLine(Verts[0], Verts[1 + I], FLinearColor(Dark), SDPG_World, 1.8f, MarkLife, Id);
            if (InnerOk[I] && OuterOk[I])
                Lines.DrawLine(Verts[1 + I], Verts[1 + Sides + I], FLinearColor(Lip), SDPG_World, 1.1f, MarkLife, Id);
        }
        return 0;
    }

    void DrawBurst(ULineBatchComponent& Lines, const FVector& P, const FVector& N, const FVector& U, const FVector& V,
                   bool bMetal, FRandomStream& Rng, uint32 Id)
    {
        const FLinearColor Flash = bMetal ? FLinearColor(1.f, .84f, .52f, .95f) : FLinearColor(.73f, .63f, .51f, .70f);
        const FLinearColor Speck = bMetal ? FLinearColor(.87f, .56f, .22f, .82f) : FLinearColor(.42f, .34f, .27f, .72f);
        Lines.DrawPoint(P + N * 1.6, Flash, bMetal ? 6.25f : 5.0f, SDPG_World, .09f, Id);
        TArray<FBatchedLine, TInlineAllocator<7>> Flecks;
        for (int32 I = 0; I < (bMetal ? 7 : 5); ++I)
        {
            const float Angle = Rng.FRand() * 2.f * PI;
            const FVector Ray = U * FMath::Cos(Angle) + V * FMath::Sin(Angle);
            const FVector Start = P + N * Rng.FRandRange(1.f, 3.f) + Ray * Rng.FRandRange(1.f, 3.f);
            const FVector End = P + N * Rng.FRandRange(4.f, bMetal ? 15.f : 9.f) + Ray * Rng.FRandRange(6.f, bMetal ? 16.f : 11.f);
            Flecks.Emplace(Start, End, I % 2 ? Speck : Flash, BurstLife - .008f * I, bMetal ? 1.45f : 1.65f, SDPG_World, Id);
        }
        Lines.DrawLines(MakeArrayView(Flecks));
    }
}

ULineBatchComponent* FCrosslineImpactPresentation::ResolveLines(APawn& Shooter)
{
    if (ULineBatchComponent* Own = OwnedLines.Get()) return Own;
    UWorld* World = Shooter.GetWorld();
    if (!World) return nullptr;
    if (ULineBatchComponent* Default = World->GetLineBatcher(UWorld::ELineBatcherType::WorldPersistent)) return Default;

    // Some standalone/package paths do not construct the debug world's default batcher.
    // A registered game-owned component supplies the same bounded transient presentation.
    ULineBatchComponent* Created = NewObject<ULineBatchComponent>(&Shooter, NAME_None, RF_Transient);
    Created->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Created->SetCanEverAffectNavigation(false);
    Created->SetCastShadow(false);
    Shooter.AddInstanceComponent(Created);
    Created->RegisterComponent();
    if (!Created->IsRegistered())
    {
        Created->DestroyComponent();
        return nullptr;
    }
    OwnedLines = Created;
    return Created;
}

void FCrosslineImpactPresentation::ClearSlot(UWorld* World, int32 Slot)
{
    if (World) World->GetTimerManager().ClearTimer(SurfaceMarkTimers[Slot]);
    if (UStaticMeshComponent* Mark = SurfaceMarks[Slot].Get()) Mark->DestroyComponent();
    SurfaceMarks[Slot].Reset();
    if (World && !World->bIsTearingDown && Batches[Slot] != ULineBatchComponent::INVALID_ID)
    {
        ULineBatchComponent* Lines = OwnedLines.Get();
        if (!Lines) Lines = World->GetLineBatcher(UWorld::ELineBatcherType::WorldPersistent);
        if (Lines) Lines->ClearBatch(Batches[Slot]);
    }
}

void FCrosslineImpactPresentation::Clear(UWorld* World)
{
    for (int32 Slot = 0; Slot < MarkSlots; ++Slot) ClearSlot(World, Slot);
    if (ULineBatchComponent* Lines = OwnedLines.Get()) Lines->DestroyComponent();
    OwnedLines.Reset();
}
void FCrosslineImpactPresentation::OnSceneryImpact(APawn& Shooter, const FHitResult& Hit, const FVector& ShotStart)
{
    UWorld* World = Shooter.GetWorld();
    UPrimitiveComponent* Surface = Hit.GetComponent();
    const FVector N = Hit.ImpactNormal.GetSafeNormal();
    const bool bDiagnostics = FParse::Param(FCommandLine::Get(), TEXT("CrosslineImpactDiagnostics"));
    const TCHAR* Reject = !World ? TEXT("no_world") :
        World->bIsTearingDown ? TEXT("tearing_down") :
        !FApp::CanEverRender() ? TEXT("cannot_render") :
        CVarImpact.GetValueOnGameThread() == 0 ? TEXT("disabled") :
        World->GetNetMode() == NM_DedicatedServer ? TEXT("dedicated") :
        !Shooter.IsPlayerControlled() ? TEXT("not_player") :
        !Shooter.IsLocallyControlled() ? TEXT("not_local") :
        !Hit.bBlockingHit ? TEXT("nonblock") :
        Hit.bStartPenetrating ? TEXT("penetrating") :
        !IsValid(Surface) ? TEXT("component_invalid") :
        N.IsNearlyZero() ? TEXT("normal_zero") :
        Hit.ImpactPoint.ContainsNaN() ? TEXT("bad_point") : nullptr;
    if (Reject)
    {
        if (bDiagnostics)
            UE_LOG(LogTemp, Display, TEXT("CROSSLINE_IMPACT_REJECT why=%s pawn=%s actor=%s component=%s block=%d penetrating=%d point=%s normal=%s"),
                Reject, *GetNameSafe(&Shooter), *GetNameSafe(Hit.GetActor()), *GetNameSafe(Surface),
                Hit.bBlockingHit, Hit.bStartPenetrating, *Hit.ImpactPoint.ToCompactString(), *Hit.ImpactNormal.ToCompactString());
        return;
    }
    const bool bWorldLines = World->GetLineBatcher(UWorld::ELineBatcherType::WorldPersistent) != nullptr;
    ULineBatchComponent* Lines = ResolveLines(Shooter);
    // The mark and audio do not depend on the engine supplying an optional line batch.
    const int32 Slot = static_cast<int32>(Last.Serial % MarkSlots);
    ClearSlot(World, Slot);
    uint32& Id = Batches[Slot];
    if (Id == ULineBatchComponent::INVALID_ID)
    {
        static uint32 NextId = 0xCC100000u; // Own reserved batch identifiers; never clear shared/default batches.
        Id = NextId++;
    }

    const FVector P = Hit.ImpactPoint;
    FVector U, V;
    N.FindBestAxisVectors(U, V);
    if (FVector::DotProduct(FVector::CrossProduct(U, V), N) < 0.) Swap(U, V);
    ++Last.Serial;
    Last.Location = P;
    Last.Normal = N;
    Last.Surface = ClassifySurface(*Surface);
    Last.BurstSeconds = Lines ? BurstLife : 0.f;
    const bool bMetal = Last.Surface == ECrossImpactSurface::Metal;
    FRandomStream Rng(GetTypeHash(P) ^ Last.Serial);
    Last.MarkTriangles = 0;
    Last.MarkPrimitiveCount = 0;
    Last.ProjectionSamples = 0;
    Last.SurfaceMobility = static_cast<uint8>(Surface->Mobility.GetValue());
    Last.bHasDebugMeshMaterial = GEngine && GEngine->DebugMeshMaterial;
    const TCHAR* Reason = TEXT("none");
    if (UStaticMeshComponent* Mark = SpawnSolidPock(*Surface, P, N, U, V, bMetal, Rng, Last.ProjectionSamples, Reason))
    {
        const TWeakObjectPtr<UStaticMeshComponent> WeakMark = Mark;
        SurfaceMarks[Slot] = WeakMark;
        World->GetTimerManager().SetTimer(SurfaceMarkTimers[Slot], FTimerDelegate::CreateLambda([WeakMark]
        {
            if (UStaticMeshComponent* ValidMark = WeakMark.Get()) ValidMark->DestroyComponent();
        }), MarkLife, false);
        Last.MarkPrimitiveCount = 1;
    }
    else if (Lines)
    {
        const FVector A = P + N * 2.0;
        // Always submit a dark backed spot at actual contact if mesh/material registration failed.
        // It is only a few pixels, does not place geometry across adjacent faces, and still expires.
        Lines->DrawPoint(A, FLinearColor(.024f, .017f, .014f, 1.f), bMetal ? 8.f : 10.f, SDPG_World, MarkLife, Id);
        Last.MarkTriangles = DrawPatch(*Lines, *Surface, P, N, U, V, bMetal, Id, Rng);
        Last.MarkPrimitiveCount = 1 + Last.MarkTriangles;
    }
    if (bDiagnostics)
    {
        UE_LOG(LogTemp, Display, TEXT("CROSSLINE_IMPACT serial=%u surface=%s component=%s mobility=%u projected=%d world_batch=%d owned_batch=%d debugmesh=%d primitives=%d triangles=%d path=%s point=%s normal=%s"),
            Last.Serial, bMetal ? TEXT("Metal") : TEXT("Concrete"), *GetNameSafe(Surface), Last.SurfaceMobility,
            Last.ProjectionSamples, bWorldLines, OwnedLines.IsValid(), Last.bHasDebugMeshMaterial, Last.MarkPrimitiveCount, Last.MarkTriangles, Reason,
            *P.ToCompactString(), *N.ToCompactString());
    }
    bool bDrawBurst = Lines != nullptr;
    if (bDrawBurst) DrawBurst(*Lines, P, N, U, V, bMetal, Rng, Id);
    CrossWeaponFeedback::PlaySurfaceImpact(&Shooter, bMetal, P);

    if (Lines && CVarTracer.GetValueOnGameThread() && Last.Serial % 4 == 0 && FVector::DistSquared(P, ShotStart) > FMath::Square(400.))
    {
        const FVector Back = (ShotStart - P).GetSafeNormal();
        Lines->DrawLine(P + Back * 165., P + Back * 45., FLinearColor(.90f, .65f, .34f, .76f), SDPG_World, 1.1f, .052f, Id);
    }
}
