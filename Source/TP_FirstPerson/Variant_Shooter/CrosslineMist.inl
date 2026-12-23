#include "UI/CrosslineBriefingSubsystem.h"

// A cosmetic volume owned by the existing utility actor. Its time and sight rules
// work without a local viewport.
float ACrosslineGadget::MistDensity() const
{
    const double Now = GetWorld()->GetTimeSeconds();
    return static_cast<float>(FMath::SmoothStep(0., .48, Now - Receipt.StartWorldTime) *
                              FMath::SmoothStep(0., 1.45, Receipt.ExpiryWorldTime - Now));
}

bool ACrosslineGadget::MistBlocksSight(UWorld* World, const FVector& From, const FVector& To)
{
    if (!World || From.Equals(To)) return false;
    for (TActorIterator<ACrosslineGadget> It(World); It; ++It)
    {
        const FCrossUtilityReceipt& Field = It->Receipt;
        if (Field.Kind != ECrossUtilityKind::Mist || Field.State != ECrossUtilityState::Area ||
            !It->CanResolve()) continue;
        const float Density = It->MistDensity();
        if (Density < .28f) continue;
        const FVector Nearest = FMath::ClosestPointOnSegment(Field.Center, From, To);
        const float Radius = Field.Radius * FMath::Sqrt(Density);
        if (FVector::DistSquared(Nearest, Field.Center) <= FMath::Square(Radius)) return true;
    }
    return false;
}

namespace CrosslineMist
{
    constexpr int32 Slices = 5;
    constexpr int32 Wisps = 8;
    // Share one grayscale mask. M_CL_SQ_Mist applies eye-adaptation compensation
    // to the cloud colour so daylight exposure does not turn it black.
    UTexture2D* MakeMask()
    {
        constexpr int32 Side = 128;
        TArray<FColor> Texels;
        Texels.SetNumUninitialized(Side * Side);
        for (int32 Y = 0; Y < Side; ++Y)
        {
            for (int32 X = 0; X < Side; ++X)
            {
                const FVector2D UV((X + .5) * 2. / Side - 1., (Y + .5) * 2. / Side - 1.);
                const float Noise = .58f * FMath::PerlinNoise2D(UV * 3.1) +
                                    .29f * FMath::PerlinNoise2D(UV * 7.4) +
                                    .13f * FMath::PerlinNoise2D(UV * 18.);
                const float Radial = static_cast<float>(UV.Size());
                const float Falloff = 1.f - FMath::SmoothStep(.44f,.99f, Radial + Noise * .29f);
                const float Alpha = Falloff * (1.f - FMath::SmoothStep(.92f, 1.f, Radial));
                const float Value = FMath::Clamp(.86f + Noise * .36f, .58f, 1.f);
                Texels[Y * Side + X] = FLinearColor(Value, Value, Value, Alpha).QuantizeRound();
            }
        }
        return UTexture2D::CreateTransient(Side, Side, PF_B8G8R8A8, NAME_None,
            TConstArrayView64<uint8>(reinterpret_cast<const uint8*>(Texels.GetData()), Texels.Num() * 4LL));
    }
}

// Only the immutable texture is shared. Per-cloud layers and their MIDs remain local.
UTexture2D* UCrosslineBriefingSubsystem::ResolveMistMask(bool bPrewarm)
{
    check(IsInGameThread());
    const double Start=FPlatformTime::Seconds();
    const bool bHit=IsValid(MistMask.Get());
    if (!bHit)
    {
        MistMask=CrosslineMist::MakeMask();
        ++MistMaskBuilds;
    }
    ++MistMaskRequests;
    UE_LOG(LogTemp,Display,TEXT("CROSSLINE_MIST_MASK source=%s hit=%d builds=%d requests=%d ready=%d cpu_ms=%.4f"),
        bPrewarm?TEXT("menu"):TEXT("use"),int32(bHit),MistMaskBuilds,MistMaskRequests,
        int32(MistMask!=nullptr),(FPlatformTime::Seconds()-Start)*1000.);
    return MistMask.Get();
}

void ACrosslineGadget::BuildMist()
{
    if (!FApp::CanEverRender() || GetNetMode() == NM_DedicatedServer || !MistPlane || !MistMaterial) return;
    auto* Cache=GetNetMode()==NM_Standalone ? GetWorld()->GetSubsystem<UCrosslineBriefingSubsystem>() : nullptr;
    UTexture2D* Mask = Cache ? Cache->ResolveMistMask() : CrosslineMist::MakeMask();
    if (!Mask) return;
    for (int32 I = 0; I < CrosslineMist::Slices + CrosslineMist::Wisps + 1; ++I)
    {
        auto* Layer = NewObject<UStaticMeshComponent>(this, NAME_None, RF_Transient);
        Layer->SetupAttachment(GetRootComponent());
        Layer->SetStaticMesh(MistPlane);
        Layer->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Layer->SetGenerateOverlapEvents(false);
        Layer->SetCanEverAffectNavigation(false);
        Layer->SetCastShadow(false);
        Layer->SetReceivesDecals(false);
        Layer->SetVisibility(false);
        auto* Material = UMaterialInstanceDynamic::Create(MistMaterial, Layer);
        Material->SetTextureParameterValue(TEXT("Cloud"), Mask);
        Layer->SetMaterial(0, Material);
        AddInstanceComponent(Layer);
        Layer->RegisterComponent();
        if (!Layer->IsRegistered()) { Layer->DestroyComponent(); continue; }
        Pieces.Add(Layer);
    }
    Receipt.VisiblePieces = Pieces.Num();
    SetTickGroup(TG_PostUpdateWork);
}

void ACrosslineGadget::UpdateMist()
{
    if (Pieces.IsEmpty()) return;
    const APlayerController* Viewer = GetWorld()->GetFirstPlayerController();
    if (!Viewer) return;
    FVector Eye;
    FRotator View;
    Viewer->GetPlayerViewPoint(Eye, View);
    const FVector Forward = View.Vector();
    const FQuat Face = FRotationMatrix::MakeFromZ(-Forward).ToQuat();
    const float Density = MistDensity();
    const double Age = GetWorld()->GetTimeSeconds() - Receipt.StartWorldTime;
    const double Radius = Receipt.Radius * (.38 + .62 * FMath::Sqrt(Density));
    const double Inside = FVector::Distance(Eye, Receipt.Center) / Radius;
    for (int32 I = 0; I < Pieces.Num(); ++I)
    {
        UStaticMeshComponent* Layer = Pieces[I];
        if (!IsValid(Layer)) continue;
        FVector Center = Receipt.Center;
        double HalfWidth = Radius;
        float Opacity = Density;
        FLinearColor Tint;
        if (I < CrosslineMist::Slices)
        {
            // Several soft cross-sections leave nearer geometry visible.
            const double Depth = .23 * (I - 2);
            Center += Forward * (Radius * Depth);
            HalfWidth *= 1.29 - Depth * Depth;
            Opacity *= .83f;
            Tint = FLinearColor(.42f,.49f,.51f);
        }
        else if (I < CrosslineMist::Slices + CrosslineMist::Wisps)
        {
            // Off-axis lobes roll out from the core and drift upward while fading.
            const double Angle = I * 2.39996 + .095 * Age;
            const double Lift = .36 * FMath::Sin(I * 2.1 + .57 * Age) + .055 * Age;
            Center += Radius * FVector(.67 * FMath::Cos(Angle), .67 * FMath::Sin(Angle), Lift);
            HalfWidth *= .64 + .11 * FMath::Cos(1.24 * Age + I);
            Opacity *= .64f;
            Tint = Lift > .18 ? FLinearColor(.64f,.66f,.61f) : FLinearColor(.35f,.42f,.45f);
        }
        else
        {
            // When the camera crosses the interior, the other sheets can all be
            // behind it. Blend in a close soft layer instead of exposing a hole.
            Center = Eye + Forward * 18.;
            HalfWidth = 116.;
            Opacity *= static_cast<float>(1. - FMath::SmoothStep(.48, .97, Inside));
            Tint = FLinearColor(.45f,.51f,.53f);
        }
        Layer->SetVisibility(Opacity > .002f);
        if (Opacity <= .002f) continue;
        const FQuat Rotation = Face * FQuat(FVector::UpVector, I * 2.147 + (I % 2 ? .12 : -.09) * Age);
        Layer->SetWorldTransform(FTransform(Rotation, Center, FVector(HalfWidth / 50., HalfWidth / 50., 1.)));
        if (auto* Material = Cast<UMaterialInstanceDynamic>(Layer->GetMaterial(0)))
            Material->SetVectorParameterValue(TEXT("MistTint"), Tint.CopyWithNewOpacity(Opacity));
    }
}
