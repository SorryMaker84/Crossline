#include "CrosslineGadget.h"
#include "CrosslineUtilityPolicy.h"

#include "ShooterCharacter.h"
#include "ShooterNPC.h"
#include "ShooterGameMode.h"
#include "Camera/CameraComponent.h"
#include "Components/AudioComponent.h"
#include "Components/LineBatchComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"
#include "UObject/ConstructorHelpers.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/DamageType.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Math/RotationMatrix.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Sound/SoundWaveProcedural.h"
#include "TimerManager.h"

#define LOCTEXT_NAMESPACE "CrosslineUtility"

namespace
{
    constexpr float CueSeconds = .55f;
    constexpr float FieldSeconds = 4.f;
    constexpr float FieldInterval = .55f;
    constexpr float FieldRadius = 235.f;
    constexpr float FieldHeight = 120.f;
    constexpr float PulseRadius = 370.f;
    constexpr float FlashRadius = 1000.f;
    constexpr float MistRadius = 310.f;
    constexpr float MistSeconds = 6.f;

    const TCHAR* Cylinder = TEXT("/Engine/BasicShapes/Cylinder.Cylinder");
    const TCHAR* Cube = TEXT("/Engine/BasicShapes/Cube.Cube");
    const TCHAR* Cone = TEXT("/Engine/BasicShapes/Cone.Cone");
    const TCHAR* Matte = TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial");

    struct FCueLook { FLinearColor Bright; FLinearColor Shade; };
    FCueLook Look(ECrossUtilityKind Kind)
    {
        switch (Kind)
        {
        case ECrossUtilityKind::Pulse: return {{.72f,.21f,1.f}, {.22f,.034f,.37f}};
        case ECrossUtilityKind::Fire:  return {{1.f,.29f,.018f}, {.41f,.055f,.008f}};
        case ECrossUtilityKind::Mist:  return {{.25f,.91f,.74f}, {.06f,.23f,.24f}};
        default:                     return {{.63f,.94f,1.f}, {.095f,.37f,.41f}};
        }
    }
    void TintMesh(UStaticMeshComponent& Mesh, const FLinearColor& Tint)
    {
        if (UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, Matte))
            if (UMaterialInstanceDynamic* Instance = Mesh.CreateDynamicMaterialInstance(0, Material))
                Instance->SetVectorParameterValue(TEXT("Color"), Tint);
    }
    const TCHAR* KindToken(ECrossUtilityKind Kind)
    {
        switch (Kind)
        {
        case ECrossUtilityKind::Pulse: return TEXT("Pulse");
        case ECrossUtilityKind::Fire: return TEXT("Fire");
        case ECrossUtilityKind::Mist: return TEXT("Mist");
        default: return TEXT("Flash");
        }
    }
    bool Diagnostics()
    {
        static const bool bDiagnostics = FParse::Param(FCommandLine::Get(), TEXT("CrosslineUtilityDiagnostics"));
        return bDiagnostics;
    }
}

FText ACrosslineGadget::DisplayName(ECrossUtilityKind Kind)
{
    switch (Kind)
    {
    case ECrossUtilityKind::Pulse: return LOCTEXT("Pulse", "冲击雷");
    case ECrossUtilityKind::Fire: return LOCTEXT("Fire", "燃烧区");
    case ECrossUtilityKind::Mist: return LOCTEXT("Mist", "雾幕");
    default: return LOCTEXT("Flash", "闪光弹");
    }
}

ACrosslineGadget::ACrosslineGadget()
{
    // Engine content referenced by the class default object also travels with a cooked game.
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Quad(TEXT("/Engine/BasicShapes/Plane.Plane"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> SoftLayer(TEXT("/Game/Crossline/Art/M_CL_SQ_Mist.M_CL_SQ_Mist"));
    MistPlane = Quad.Object;
    MistMaterial = SoftLayer.Object;
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    auto* Sphere = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
    SetRootComponent(Sphere); Sphere->InitSphereRadius(10.f);
    Sphere->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
    Sphere->SetCollisionResponseToAllChannels(ECR_Ignore);
    Sphere->SetCollisionResponseToChannel(ECC_WorldStatic,ECR_Block);
    Sphere->SetCollisionResponseToChannel(ECC_WorldDynamic,ECR_Block);
    Visual = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Visual"));
    Visual->SetupAttachment(Sphere); Visual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Visual->SetRelativeScale3D(FVector(.16,.16,.26));
    Movement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("Arc"));
    Movement->SetUpdatedComponent(Sphere); Movement->bShouldBounce = true; Movement->Bounciness = .5;
    Movement->BounceVelocityStopSimulatingThreshold = 100;
    Movement->bRotationFollowsVelocity = true; Movement->MaxSpeed = 1600;
}

void ACrosslineGadget::BeginPlay()
{
    Super::BeginPlay();
    SetLifeSpan(8.f); // Also frees a spawned but never launched actor.
    Visual->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,Cylinder));
}

void ACrosslineGadget::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(Fuse);
        World->GetTimerManager().ClearTimer(Periodic);
        World->GetTimerManager().ClearTimer(Expiration);
    }
    Super::EndPlay(EndPlayReason);
}

void ACrosslineGadget::Launch(const FVector& Direction, ECrossUtilityKind Kind)
{
    if (bLaunched || !GetWorld()) return;
    bLaunched = true;
    Receipt.Kind = Kind;
    Receipt.Center = GetActorLocation();
    const FCueLook FlightLook=Look(Kind);
    TintMesh(*Visual,FlightLook.Bright);
    for(USceneComponent* Child:GetRootComponent()->GetAttachChildren())
    {
        auto* Mesh=Cast<UStaticMeshComponent>(Child);
        if(!IsValid(Mesh) || !Mesh->IsRegistered())continue;
        if(Mesh->ComponentHasTag(TEXT("CrosslineFlightShoulder")))
        {
            TintMesh(*Mesh,FLinearColor(.29f,.34f,.37f));
            Mesh->SetVisibility(true);
        }
        else if(Mesh->ComponentHasTag(TEXT("CrosslineFlightRing")))
        {
            TintMesh(*Visual,FLinearColor(.105f,.13f,.15f)); // Keep stock readability if ring creation failed.
            TintMesh(*Mesh,FlightLook.Bright*.64f);
            Mesh->SetVisibility(true);
        }
    }
    Movement->Velocity = Direction * 1180.f + FVector(0,0,200.f);
    GetWorldTimerManager().SetTimer(Fuse,this,&ACrosslineGadget::Burst,1.28f,false);
    if (Diagnostics()) UE_LOG(LogTemp, Display, TEXT("CROSSLINE_UTILITY launch kind=%s actor=%s"), KindToken(Kind), *GetName());
}

bool ACrosslineGadget::CanResolve() const
{
    const UWorld* World = GetWorld();
    const AShooterGameMode* Mode = World ? World->GetAuthGameMode<AShooterGameMode>() : nullptr;
    return Mode && Mode->CanFight() && IsValid(GetOwner());
}

bool ACrosslineGadget::HasClearSight(const FVector& From, const FVector& To, const AActor* Target) const
{
    FCollisionQueryParams Query(SCENE_QUERY_STAT(CrosslineUtilityOcclusion), false, this);
    Query.AddIgnoredActor(Target);
    return !GetWorld()->LineTraceTestByChannel(From, To, ECC_Visibility, Query);
}

void ACrosslineGadget::Burst()
{
    if (!CanResolve()) { Expire(); return; }
    Movement->StopMovementImmediately();
    Movement->Deactivate();
    SetActorEnableCollision(false);
    Visual->SetVisibility(false);
    for(USceneComponent* Child:GetRootComponent()->GetAttachChildren())
        if(IsValid(Child) && (Child->ComponentHasTag(TEXT("CrosslineFlightShoulder")) ||
                             Child->ComponentHasTag(TEXT("CrosslineFlightRing"))))
            Child->SetVisibility(false);
    const bool bArea = Receipt.Kind == ECrossUtilityKind::Fire;
    Receipt.State = bArea ? ECrossUtilityState::Area : ECrossUtilityState::Burst;
    Receipt.Center = GetActorLocation();
    Receipt.StartWorldTime = GetWorld()->GetTimeSeconds();
    Receipt.ExpiryWorldTime = Receipt.StartWorldTime + (bArea ? FieldSeconds : CueSeconds);
    Receipt.Radius = bArea ? FieldRadius : (Receipt.Kind == ECrossUtilityKind::Pulse ? PulseRadius : FlashRadius);
    if (Receipt.Kind == ECrossUtilityKind::Mist)
    {
        // This visual field has no periodic gameplay effects. Keep it out of RunPulse entirely.
        Receipt.State = ECrossUtilityState::Area;
        Receipt.Radius = MistRadius;
        Receipt.ExpiryWorldTime = Receipt.StartWorldTime + MistSeconds;
        FCollisionQueryParams Query(SCENE_QUERY_STAT(CrosslineMistLift), false, this);
        Query.AddIgnoredActor(GetOwner());
        FHitResult Surface;
        if (GetWorld()->LineTraceSingleByChannel(Surface, Receipt.Center, Receipt.Center - FVector(0,0,180),
            ECC_WorldStatic, Query) && Surface.ImpactNormal.Z > .6)
            Receipt.Center.Z = Surface.ImpactPoint.Z + 122.;
        BuildMist();
        PlayCue();
        SetActorTickEnabled(true);
        SetLifeSpan(0.f);
        GetWorldTimerManager().SetTimer(Expiration, this, &ACrosslineGadget::Expire, MistSeconds, false);
        if (Diagnostics())
            UE_LOG(LogTemp,Display,TEXT("CROSSLINE_UTILITY resolve kind=Mist state=%u pieces=%d center=%s"),
                static_cast<uint8>(Receipt.State),Receipt.VisiblePieces,*Receipt.Center.ToCompactString());
        return;
    }
    if (bArea)
    {
        FCollisionQueryParams Q(SCENE_QUERY_STAT(CrosslineUtilityGround), false, this);
        Q.AddIgnoredActor(GetOwner());
        FHitResult Floor;
        if (GetWorld()->LineTraceSingleByChannel(Floor, Receipt.Center + FVector(0,0,18), Receipt.Center - FVector(0,0,160), ECC_Visibility, Q) &&
            !Floor.bStartPenetrating && Floor.ImpactNormal.Z > .60)
            Receipt.Center = Floor.ImpactPoint + FVector(0,0,4);
        if (!Floor.bBlockingHit || Floor.bStartPenetrating || Floor.ImpactNormal.Z <= .60)
        {
            // Never hang a damaging fire area in the air or on a near-vertical wall.
            Receipt.State = ECrossUtilityState::Burst;
            Receipt.ExpiryWorldTime = Receipt.StartWorldTime + CueSeconds;
            Receipt.Radius = 0.f;
        }
    }
    BuildCue();
    PlayCue();
    GetWorldTimerManager().SetTimer(Expiration, this, &ACrosslineGadget::Expire,
        static_cast<float>(Receipt.ExpiryWorldTime - Receipt.StartWorldTime), false);
    if (Receipt.State == ECrossUtilityState::Area)
        GetWorldTimerManager().SetTimer(Periodic, this, &ACrosslineGadget::RunPulse, FieldInterval, true);
    if (!bArea || Receipt.State == ECrossUtilityState::Area) RunPulse();
    if (Receipt.Kind == ECrossUtilityKind::Flash) UE_LOG(LogTemp, Display, TEXT("CROSSLINE_FLASH_BURST"));
    if (Diagnostics())
        UE_LOG(LogTemp, Display, TEXT("CROSSLINE_UTILITY resolve kind=%s state=%u pieces=%d center=%s"),
            KindToken(Receipt.Kind), static_cast<uint8>(Receipt.State), Receipt.VisiblePieces, *Receipt.Center.ToCompactString());
}

void ACrosslineGadget::RunPulse()
{
    if (Receipt.Kind == ECrossUtilityKind::Mist) return;
    if (!CanResolve() || GetWorld()->GetTimeSeconds() >= Receipt.ExpiryWorldTime) { Expire(); return; }
    ++Receipt.PulseCount;
    Receipt.AffectedLast = 0;
    const FVector Source = Receipt.Center + FVector(0,0, Receipt.State == ECrossUtilityState::Area ? 24 : 8);
    const bool bFlash = Receipt.Kind == ECrossUtilityKind::Flash;
    const bool bArea = Receipt.State == ECrossUtilityState::Area;
    AController* Controller = GetInstigatorController();

    auto Affect = [&](ACharacter& Target, bool bPlayer)
    {
        const auto* Holder = Cast<ATP_FirstPersonCharacter>(&Target);
        const auto* Camera = Holder ? Holder->GetFirstPersonCameraComponent() : nullptr;
        const FVector Eye = Camera ? Camera->GetComponentLocation() : Target.GetPawnViewLocation();
        const FVector View = bPlayer && Camera ? Camera->GetForwardVector() : Target.GetViewRotation().Vector();
        const FVector Body = Target.GetActorLocation();
        bool bApplied = false;

        if (bFlash)
        {
            const FVector ToCue = Source - Eye;
            const float Fraction = static_cast<float>(ToCue.Size() / Receipt.Radius);
            const float Facing = ToCue.IsNearlyZero() ? 1.f : static_cast<float>(FVector::DotProduct(ToCue.GetSafeNormal(), View));
            const float Raw = CrosslineUtilityPolicy::FlashExposure(Facing, Fraction, true);
            if (Raw > 0.f && HasClearSight(Source, Eye, &Target))
            {
                                if (bPlayer) CastChecked<AShooterCharacter>(&Target)->CrossFlash(.25 + 1.2 * Raw);
                else CastChecked<AShooterNPC>(&Target)->CrossBlind(.45 + 1.6 * Raw);
                bApplied = true;
            }
        }
        else if (bArea)
        {
            const float Planar = static_cast<float>(FVector::Dist2D(Receipt.Center, Body) / Receipt.Radius);
            const float Height = static_cast<float>(FMath::Abs(Receipt.Center.Z - Body.Z) / FieldHeight);
            if (CrosslineUtilityPolicy::IsFieldEligible(Planar, Height, true) && HasClearSight(Source, Body, &Target))
                bApplied = UGameplayStatics::ApplyDamage(&Target, 7.f, Controller, this, UDamageType::StaticClass()) > 0.f;
        }
        else
        {
            const float Ratio = static_cast<float>(FVector::Dist(Source, Body) / Receipt.Radius);
            if (Ratio < 1.f && HasClearSight(Source, Body, &Target))
                bApplied = UGameplayStatics::ApplyDamage(&Target, FMath::Lerp(33.f, 10.f, Ratio), Controller, this,
                    UDamageType::StaticClass()) > 0.f;
        }
        if (bApplied) ++Receipt.AffectedLast;
    };

    for (TActorIterator<AShooterNPC> Bot(GetWorld()); Bot; ++Bot)
    {
        if (!CanResolve()) break;
        if (Bot->CurrentHP > 0.f && Bot->CanBeDamaged()) Affect(**Bot, false);
    }
    if (AShooterCharacter* P = Cast<AShooterCharacter>(GetOwner()); CanResolve() && IsValid(P) && !P->IsDead() &&
        (bFlash || P->CanBeDamaged()))
        Affect(*P, true);

    Receipt.AffectedTotal += Receipt.AffectedLast;
    if (Diagnostics())
        UE_LOG(LogTemp, Display, TEXT("CROSSLINE_UTILITY pulse kind=%s number=%d affected=%d total=%d"),
            KindToken(Receipt.Kind), Receipt.PulseCount, Receipt.AffectedLast, Receipt.AffectedTotal);
}

void ACrosslineGadget::Expire()
{
    Receipt.State = ECrossUtilityState::Expired;
    if (Diagnostics())
        UE_LOG(LogTemp, Display, TEXT("CROSSLINE_UTILITY expired kind=%s pulses=%d affected=%d"),
            KindToken(Receipt.Kind), Receipt.PulseCount, Receipt.AffectedTotal);
    Destroy();
}

void ACrosslineGadget::AddPiece(const TCHAR* Shape, const FVector& Offset, const FVector& Scale, const FRotator& Rot, const FLinearColor& Tint)
{
    if (UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, Shape))
    {
        auto* Piece = NewObject<UStaticMeshComponent>(this, NAME_None, RF_Transient);
        Piece->SetStaticMesh(Mesh);
        Piece->SetupAttachment(GetRootComponent());
        Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Piece->SetGenerateOverlapEvents(false);
        Piece->SetCanEverAffectNavigation(false);
        Piece->SetCastShadow(false);
        Piece->SetReceivesDecals(false);
        TintMesh(*Piece, Tint);
        AddInstanceComponent(Piece);
        Piece->RegisterComponent();
        if (!Piece->IsRegistered()) { Piece->DestroyComponent(); return; }
        Piece->SetWorldTransform(FTransform(Rot, Receipt.Center + Offset, Scale));
        Pieces.Add(Piece);
        PieceOffsets.Add(Offset);
        PieceScales.Add(Scale);
        Receipt.VisiblePieces = Pieces.Num();
    }
}

void ACrosslineGadget::BuildCue()
{
    if (!FApp::CanEverRender() || GetNetMode() == NM_DedicatedServer) return;
    const FCueLook Colors = Look(Receipt.Kind);
    const bool bAreaArt320 = Receipt.State == ECrossUtilityState::Area &&
        FParse::Param(FCommandLine::Get(), TEXT("CrosslineAreaArt320"));
    bool bAreaSmoke321 = false;
    if (Receipt.State == ECrossUtilityState::Area)
    {
        constexpr int32 Segments = 20;
        for (int32 I = 0; I < Segments; ++I)
        {
            const double Angle = (I + .5) * 360.0 / Segments;
            const FVector Radial = FRotator(0,Angle,0).Vector();
            const FVector At = Receipt.Radius * Radial;
            // Draw the circumference on the accessible side of walls; no solid cover or collision.
            if (HasClearSight(Receipt.Center + FVector(0,0,24), Receipt.Center + At + FVector(0,0,24), nullptr))
                AddPiece(Cube, At + FVector(0,0,bAreaArt320 ? 1.8 : 4.),
                    bAreaArt320 ? FVector(.60,.056,.021) : FVector(.66,.085,.047), FRotator(0, Angle + 90,0),
                    bAreaArt320 ? FLinearColor(1.05f,.28f,.042f) : FLinearColor(1.45f,.19f,.016f));
            if (!bAreaSmoke321 && I % 2 == 0 && HasClearSight(Receipt.Center + FVector(0,0,24), Receipt.Center + .75 * At + FVector(0,0,24), nullptr))
            {
                const double Lift = bAreaArt320 ? (I % 4 ? 17. : 29.) : (I % 4 ? 26. : 37.);
                AddPiece(Cone, At * .75 + FVector(0,0,Lift), bAreaArt320 ? FVector(.22,.18,I%4 ? .40 : .65) : FVector(.19,.14,.86), FRotator(-11,Angle,8),
                    FLinearColor(1.45f,.16f,.017f));
                if (I % 4 == 0)
                    AddPiece(Cone, At * .75 + FVector(0,0,Lift + 9), bAreaArt320 ? FVector(.10,.079,.37) : FVector(.085,.079,.62), FRotator(-14,Angle,6),
                        FLinearColor(2.25f,.94f,.085f));
            }
        }
        if (!bAreaSmoke321) AddPiece(Cone, FVector(0,0,39), FVector(.32,.21,.97), FRotator(7.,11.,-9.), FLinearColor(2.15f,.59f,.052f));
    }
    else if (Receipt.Kind == ECrossUtilityKind::Pulse)
    {
        for (int32 I = 0; I < 12; ++I)
        {
            const double Angle = I * 30.;
            const FVector At = FRotator(0,Angle,0).Vector() * 125.;
            AddPiece(Cube, At + FVector(0,0,18), FVector(.61,.10,.105), FRotator(0,Angle+90,0), I % 2 ? FLinearColor(1.04f,.27f,1.85f) : FLinearColor(.68f,.22f,1.66f));
        }
        AddPiece(Cylinder, FVector(0,0,24), FVector(.33,.33,.12), FRotator::ZeroRotator, FLinearColor(.96f,.57f,2.1f));
        for (int32 I = 0; I < 4; ++I)
        {
            const double Angle = 45. + I * 90.;
            const FVector Ray = FRotator(21.,Angle,0).Vector();
            AddPiece(Cube, Ray * 40. + FVector(0,0,25), FVector(.42,.064,.064), Ray.Rotation(), FLinearColor(.90f,.33f,1.80f));
        }
    }
    else
    {
        for (int32 I = 0; I < 6; ++I)
        {
            const FVector Ray = FRotator(I % 2 ? 18 : -13, I * 60., 0).Vector();
            AddPiece(Cube, Ray * 39. + FVector(0,0,14), FVector(.55,.065,.065), Ray.Rotation(), Colors.Bright);
        }
        AddPiece(Cylinder, FVector(0,0,14), FVector(.215,.215,.215), FRotator::ZeroRotator, Colors.Bright);
    }
    // World-space, depth-tested high-contrast accents. Keep conventional shaded geometry beneath
    // them; these lines are a readable effect in deep shade rather than a replacement material.
    if (Receipt.Kind == ECrossUtilityKind::Pulse || Receipt.State == ECrossUtilityState::Area)
    {
        ULineBatchComponent* Accents = NewObject<ULineBatchComponent>(this, NAME_None, RF_Transient);
        Accents->SetCanEverAffectNavigation(false);
        Accents->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Accents->SetCastShadow(false);
        Accents->bCalculateAccurateBounds = false;
        AddInstanceComponent(Accents);
        Accents->RegisterComponent();
        if (Accents->IsRegistered())
        {
            const bool bArea = Receipt.State == ECrossUtilityState::Area;
            const int32 Sides = bArea ? 28 : 18;
            const double Radius = bArea ? Receipt.Radius : 159.;
            const float Life = bArea ? FieldSeconds : CueSeconds;
            const float Height = bAreaArt320 ? 3.5f : bArea ? 12.f : 27.f;
            const FLinearColor Main = bAreaArt320 ? FLinearColor(.92f,.57f,.23f,.95f) :
                bArea ? FLinearColor(1.f,.44f,.074f,.95f) : FLinearColor(.74f,.43f,1.f,.96f);
            const FLinearColor Tip = bArea ? FLinearColor(1.f,.84f,.38f,.9f) : FLinearColor(.90f,.75f,1.f,.91f);
            const FVector Base = Receipt.Center + FVector(0,0,Height);
            TArray<FBatchedLine, TInlineAllocator<64>> Lines;
            for (int32 I = 0; I < Sides; ++I)
            {
                const double Angle = 360. * I / Sides;
                const FVector Dir = FRotator(0, Angle, 0).Vector();
                const FVector Next = FRotator(0, Angle + 360. / Sides, 0).Vector();
                const FVector A = Base + Radius * Dir;
                const FVector B = Base + Radius * Next;
                if (bArea && !HasClearSight(Receipt.Center + FVector(0,0,24), (A+B)*.5 + FVector(0,0,12), nullptr))
                    continue;
                Lines.Emplace(A, FMath::Lerp(A,B,bArea ? .90 : .86), Main, Life, bAreaArt320 ? 3.2f : bArea ? 9.f : 10.f, SDPG_World);
                if (!bAreaArt320 && I % (bArea ? 4 : 3) == 0)
                    Lines.Emplace(A + (bArea ? 0. : -23.) * Dir,
                        A + (bArea ? -17. : 16.) * Dir + FVector(0,0,bArea ? 37. : 23.), Tip, Life, 6.f, SDPG_World);
            }
            Accents->DrawLines(MakeArrayView(Lines));
        }
        else Accents->DestroyComponent();
    }
    if (bAreaArt320 && Diagnostics())
        UE_LOG(LogTemp, Display, TEXT("CROSSLINE_AREA_ART selected=1 pieces=%d"), Receipt.VisiblePieces);
    SetActorTickEnabled(Pieces.Num() > 0);
}

#include "CrosslineMist.inl"

void ACrosslineGadget::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!CanResolve()) { Expire(); return; }
    if (Receipt.Kind == ECrossUtilityKind::Mist) { UpdateMist(); return; }
    const double Age = GetWorld()->GetTimeSeconds() - Receipt.StartWorldTime;
    const double Unit = FMath::Clamp(Age / (Receipt.ExpiryWorldTime - Receipt.StartWorldTime), 0., 1.);
    for (int32 I = 0; I < Pieces.Num(); ++I)
    {
        if (!IsValid(Pieces[I])) continue;
        if (Receipt.State == ECrossUtilityState::Area)
        {
            if (PieceOffsets[I].Z > 8.)
                {
                    const double Beat = FMath::Sin(Age * (7. + (I % 4)) + I * 1.13);
                    Pieces[I]->SetWorldScale3D(PieceScales[I] * FVector(.86 + .14 * Beat,.88 + .12 * Beat,.74 + .26 * Beat));
                    Pieces[I]->SetWorldLocation(Receipt.Center + PieceOffsets[I] + FVector(0,0,4. + 4. * Beat));
                }
        }
        else
        {
            const double Expand = Receipt.Kind == ECrossUtilityKind::Pulse ? 1. + .58 * Unit : 1. + .42 * Unit;
            Pieces[I]->SetWorldLocation(Receipt.Center + Expand * PieceOffsets[I]);
            Pieces[I]->SetWorldScale3D(PieceScales[I] * FMath::Lerp(1., .48, Unit));
        }
    }
}

void ACrosslineGadget::PlayCue() const
{
    if (!GetWorld()->bAllowAudioPlayback || GetNetMode() == NM_DedicatedServer) return;
    constexpr int32 Rate = 24000;
    constexpr int32 Num = 2880;
    TArray<int16, TInlineAllocator<Num>> Frames;
    Frames.SetNumUninitialized(Num);
    const float StartHz = Receipt.Kind == ECrossUtilityKind::Pulse ? 330.f : (Receipt.Kind == ECrossUtilityKind::Fire ? 165.f : 1360.f);
    const float EndHz = Receipt.Kind == ECrossUtilityKind::Pulse ? 94.f : (Receipt.Kind == ECrossUtilityKind::Fire ? 380.f : 2210.f);
    uint32 Seed = 0xacb7489u;
    float Phase = 0.f, Noise = 0.f;
    for (int32 I=0; I<Num; ++I)
    {
        const float T = I / static_cast<float>(Num-1);
        Phase += 2.f * PI * FMath::Lerp(StartHz, EndHz, T) / Rate;
        Seed = Seed * 1664525u + 1013904223u;
        Noise = FMath::Lerp(Noise, (Seed >> 16) / 32767.5f - 1.f, .28f);
        const float Envelope = FMath::Min(1.f, T * 35.f) * FMath::Square(1.f - T);
        const float Mix = Receipt.Kind == ECrossUtilityKind::Mist ? 1.f : Receipt.Kind == ECrossUtilityKind::Fire ? .64f : .15f;
        Frames[I] = static_cast<int16>(11500.f * Envelope * FMath::Lerp(FMath::Sin(Phase), Noise, Mix));
    }
    USoundWaveProcedural* Wave = NewObject<USoundWaveProcedural>();
    Wave->SetSampleRate(Rate);
    Wave->NumChannels = 1;
    Wave->Duration = Num / static_cast<float>(Rate);
    Wave->bLooping = false;
    Wave->QueueAudio(reinterpret_cast<const uint8*>(Frames.GetData()), Num * sizeof(int16));
    if (UAudioComponent* Audio = UGameplayStatics::SpawnSoundAtLocation(this, Wave, Receipt.Center, FRotator::ZeroRotator, .66f))
        Audio->StopDelayed(Wave->Duration + .06f);
}

#undef LOCTEXT_NAMESPACE
