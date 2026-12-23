#include "CrosslinePlantedDevice.h"
#include "Components/AudioComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundWaveProcedural.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

ACrosslinePlantedDevice::ACrosslinePlantedDevice()
{
    PrimaryActorTick.bCanEverTick = false;
    SetActorEnableCollision(false);
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("FloorAnchor"));

    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Teal(TEXT("/Game/Crossline/Maps/TransferMaterials/M_Transfer_Teal.M_Transfer_Teal"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Dark(TEXT("/Game/Crossline/Maps/TransferMaterials/M_Transfer_Dark.M_Transfer_Dark"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Zinc(TEXT("/Game/Crossline/Maps/TransferMaterials/M_Transfer_Zinc.M_Transfer_Zinc"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Ochre(TEXT("/Game/Crossline/Maps/TransferMaterials/M_Transfer_Ochre.M_Transfer_Ochre"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Dial(TEXT("/Game/Crossline/Maps/TransferMaterials/M_Transfer_ClockDisplay.M_Transfer_ClockDisplay"));

    auto Piece = [this](FName Name, UMaterialInterface* Finish, FVector Center, FVector Dimensions)
    {
        auto* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
        Part->SetupAttachment(RootComponent);
        Part->SetStaticMesh(Cube.Object);
        Part->SetMaterial(0, Finish);
        Part->SetRelativeLocation(Center);
        Part->SetRelativeScale3D(Dimensions / 100.);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetGenerateOverlapEvents(false);
        Part->SetCanEverAffectNavigation(false);
        Part->SetReceivesDecals(false);
        return Part;
    };

    Piece(TEXT("Boot"), Dark.Object, {0, 0, 2}, {42, 64, 4});
    Piece(TEXT("EnamelShell"), Teal.Object, {0, 0, 12}, {39, 61, 17});
    Piece(TEXT("LidSeal"), Dark.Object, {0, 0, 21}, {41, 63, 2.5});
    Piece(TEXT("EnamelLid"), Teal.Object, {0, 0, 23}, {40, 62, 2.5});
    Piece(TEXT("ClockBezel"), Zinc.Object, {-2, 0, 24.65}, {23.5, 33.5, 1});
    Piece(TEXT("ClockFace"), Dark.Object, {-2, 0, 25.2}, {22, 32, .65});

    for (int32 Side = 0; Side < 2; ++Side)
    {
        const double Y = Side == 0 ? -24. : 24.;
        Piece(Side == 0 ? TEXT("LeftBand") : TEXT("RightBand"), Ochre.Object, {0, Y, 24.55}, {40.2, 3.5, .7});
        Piece(Side == 0 ? TEXT("LeftBandEdge") : TEXT("RightBandEdge"), Ochre.Object, {-19.7, Y, 12}, {.8, 3.5, 16});
        Piece(Side == 0 ? TEXT("LeftCatch") : TEXT("RightCatch"), Zinc.Object, {-20.3, Y, 19}, {2, 5, 6});
        Piece(Side == 0 ? TEXT("LeftHandleFoot") : TEXT("RightHandleFoot"), Zinc.Object, {16, Y * .47, 27.8}, {3, 3.6, 10});
    }
    Piece(TEXT("CarryHandle"), Dark.Object, {16, 0, 33}, {4.3, 26.5, 3.5});
    TopLamp = Piece(TEXT("LidIndicator"), Dial.Object, {-16.5, 0, 24.65}, {2.5, 18, .9});
    FrontLamp = Piece(TEXT("FrontIndicator"), Dial.Object, {-19.85, 0, 14.5}, {.9, 18, 3});

    // Printed clock layout as seen from the latches: top, upper right, lower right,
    // bottom, lower left, upper left, middle. Each segment sits on the clock face.
    const FVector2D Centers[] = {{7,0}, {3.5,4.25}, {-3.5,4.25}, {-7,0}, {-3.5,-4.25}, {3.5,-4.25}, {0,0}};
    for (int32 Digit = 0; Digit < 2; ++Digit)
    {
        for (int32 Bar = 0; Bar < UE_ARRAY_COUNT(Centers); ++Bar)
        {
            const bool bHorizontal = Bar == 0 || Bar == 3 || Bar == 6;
            const FVector Dimensions = bHorizontal ? FVector(1.5, 7.8, .4) : FVector(5.7, 1.5, .4);
            const FVector Position(-2. + Centers[Bar].X, (Digit == 0 ? -7. : 7.) + Centers[Bar].Y, 25.75);
            const FName Name(*FString::Printf(TEXT("Digit%dSegment%d"), Digit, Bar));
            auto* Segment = Piece(Name, Dial.Object, Position, Dimensions);
            Segment->SetCastShadow(false);
            Segment->SetVisibility(false);
            Digits.Add(Segment);
        }
    }
    ClockAttenuation = CreateDefaultSubobject<USoundAttenuation>(TEXT("ClockAcoustics"));
    ClockAttenuation->Attenuation.bAttenuate = true;
    ClockAttenuation->Attenuation.bSpatialize = true;
    ClockAttenuation->Attenuation.AttenuationShapeExtents = FVector(135, 0, 0);
    ClockAttenuation->Attenuation.FalloffDistance = 1750.f;
}

void ACrosslinePlantedDevice::BeginCountdown(float Seconds)
{
    if (bStarted || bResolved || !GetWorld() || !FMath::IsFinite(Seconds)) return;
    bStarted = true;
    InitialSeconds = FMath::Max(0.f, Seconds);
    DisplayDeadline = GetWorld()->GetTimeSeconds() + InitialSeconds;

    if (!Digits.IsEmpty())
    {
        auto* Ink = Digits[0]->CreateDynamicMaterialInstance(0);
        if (Ink)
        {
            Ink->SetVectorParameterValue(TEXT("Color"), FLinearColor(.60f, 1.05f, .91f));
            for (const auto& Segment : Digits) Segment->SetMaterial(0, Ink);
        }
    }
    UpdateCountdownDisplay();
    Pulse();
}

void ACrosslinePlantedDevice::SetDigits(int32 Seconds)
{
    // A dash pair marks a clock the defending team stopped.
    constexpr uint8 Masks[] = {0x3f, 0x06, 0x5b, 0x4f, 0x66, 0x6d, 0x7d, 0x07, 0x7f, 0x6f};
    const int32 Value = FMath::Clamp(Seconds, 0, 99);
    for (int32 Index = 0; Index < Digits.Num(); ++Index)
    {
        const uint8 Mask = Seconds < 0 ? 0x40 : Masks[Index < 7 ? Value / 10 : Value % 10];
        Digits[Index]->SetVisibility((Mask & (1 << (Index % 7))) != 0);
    }
}

void ACrosslinePlantedDevice::UpdateCountdownDisplay()
{
    const double Left = FMath::Max(0., DisplayDeadline - GetWorld()->GetTimeSeconds());
    const int32 Display = FMath::CeilToInt(FMath::Min(Left, 99.));
    SetDigits(Display);
    if (Left > 0.)
    {
        const float Next = static_cast<float>(FMath::Clamp(Left - (Display - 1), .015, 1.));
        GetWorldTimerManager().SetTimer(DigitTimer, this, &ACrosslinePlantedDevice::UpdateCountdownDisplay, Next, false);
    }
}

void ACrosslinePlantedDevice::SetLamp(const FLinearColor& Color)
{
    if (!LampMaterial)
    {
        LampMaterial = TopLamp->CreateDynamicMaterialInstance(0);
        if (!LampMaterial) return;
        FrontLamp->SetMaterial(0, LampMaterial);
    }
    LampMaterial->SetVectorParameterValue(TEXT("Color"), Color);
}

void ACrosslinePlantedDevice::DimLamp()
{
    SetLamp(FLinearColor(.24f, .10f, .022f));
}

void ACrosslinePlantedDevice::Pulse()
{
    const float Left = static_cast<float>(DisplayDeadline - GetWorld()->GetTimeSeconds());
    if (Left <= 0.f) return;
    const float Fraction = FMath::Clamp(Left / InitialSeconds, 0.f, 1.f);
    const float Interval = FMath::Lerp(.25f, 1.12f, Fraction);
    SetLamp(FLinearColor(1.8f, .68f, .105f));
    PlayClockSound(EClockSound::Beat);
    GetWorldTimerManager().SetTimer(DimTimer, this, &ACrosslinePlantedDevice::DimLamp, .09f, false);
    if (Left > Interval)
    {
        GetWorldTimerManager().SetTimer(PulseTimer, this, &ACrosslinePlantedDevice::Pulse, Interval, false);
    }
}

void ACrosslinePlantedDevice::Resolve(bool bDetonated)
{
    if (!bStarted || bResolved) return;
    bResolved = true;
    ClearClockTimers();
    SetDigits(bDetonated ? 0 : -1);
    SetLamp(bDetonated ? FLinearColor(1.25f, .46f, .055f) : FLinearColor(.09f, .95f, .65f));
    PlayClockSound(bDetonated ? EClockSound::TimeUp : EClockSound::Disarmed);
}

void ACrosslinePlantedDevice::PlayClockSound(EClockSound Cue)
{
    const UWorld* World = GetWorld();
    if (!World || World->bIsTearingDown || !World->bAllowAudioPlayback || GetNetMode() == NM_DedicatedServer) return;

    constexpr int32 Rate = 24000;
    const bool bBeat = Cue == EClockSound::Beat;
    const float FirstHz = bBeat ? 830.f : Cue == EClockSound::TimeUp ? 440.f : 659.f;
    const float SecondHz = Cue == EClockSound::TimeUp ? 660.f : 440.f;
    const float Duration = bBeat ? .067f : .32f;
    const int32 Frames = FMath::RoundToInt(Rate * Duration);
    TArray<int16, TInlineAllocator<1620>> Samples;
    Samples.SetNumUninitialized(Frames);
    for (int32 I = 0; I < Frames; ++I)
    {
        const float T = static_cast<float>(I) / Rate;
        const bool bSecond = !bBeat && T >= .135f;
        const float NoteTime = bSecond ? T - .135f : T;
        const float NoteLength = bBeat ? Duration : bSecond ? Duration - .135f : .105f;
        const float Envelope = FMath::Min(1.f, NoteTime / .007f) * FMath::Square(FMath::Max(0.f, 1.f - NoteTime / NoteLength));
        const float Phase = 2.f * PI * (bSecond ? SecondHz : FirstHz) * NoteTime;
        Samples[I] = static_cast<int16>(10600.f * Envelope * (FMath::Sin(Phase) + .13f * FMath::Sin(2.f * Phase)));
    }
    auto* Wave = NewObject<USoundWaveProcedural>();
    Wave->SetSampleRate(Rate);
    Wave->NumChannels = 1;
    Wave->Duration = Duration;
    Wave->bLooping = false;
    Wave->QueueAudio(reinterpret_cast<const uint8*>(Samples.GetData()), Frames * sizeof(int16));
    auto* Audio = UGameplayStatics::SpawnSoundAtLocation(this, Wave, GetActorLocation() + FVector(0, 0, 23),
        FRotator::ZeroRotator, bBeat ? .46f : .62f, 1.f, 0.f, ClockAttenuation);
    if (Audio) Audio->StopDelayed(Duration + .04f);
}

void ACrosslinePlantedDevice::ClearClockTimers()
{
    if (UWorld* World = GetWorld())
    {
        auto& Timers = World->GetTimerManager();
        Timers.ClearTimer(DigitTimer);
        Timers.ClearTimer(PulseTimer);
        Timers.ClearTimer(DimTimer);
    }
}

void ACrosslinePlantedDevice::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    ClearClockTimers();
    Super::EndPlay(EndPlayReason);
}
