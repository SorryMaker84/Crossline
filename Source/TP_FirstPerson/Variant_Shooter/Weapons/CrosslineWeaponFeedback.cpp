#include "CrosslineWeaponFeedback.h"
#include "CrosslineSurfaceAudio.h"

#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Math/UnrealMathUtility.h"
#include "Sound/SoundWaveProcedural.h"
#include "Sound/SoundAttenuation.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace
{
    constexpr int32 SampleRate = 24000;
    struct FPalette { float Seconds; float StartHz; float EndHz; float SoftNoise; };
    // Short designed interface sounds, not field recordings or firearm sound models.
    constexpr FPalette Palette[] = {
        { .00f,    0.f,    0.f, 0.f },  // none
        { .10f,  760.f, 1120.f, .18f }, // equip
        { .18f,  244.f,   64.f, .62f }, // shot response
        { .068f, 560.f,  360.f, .20f }, // empty
        { .10f,  660.f,  460.f, .13f }, // reload begins
        { .13f,  690.f, 1210.f, .10f }, // reload commits
        { .14f,  430.f,  190.f, .48f }, // knife motion
        { .12f,  480.f,  220.f, .78f }, // dull concrete fleck
        { .175f, 1870.f, 1020.f, .14f } // bright steel tick
    };
    static_assert(UE_ARRAY_COUNT(Palette) == static_cast<int32>(ECrossWeaponCue::Count));

    TArray<int16> MakeSignal(FPalette Spec, bool bBrighter)
    {
        TArray<int16> Result;
        const int32 Size = FMath::RoundToInt(Spec.Seconds * SampleRate);
        check(Size > 1);
        Result.SetNumUninitialized(Size);
        float Phase = 0.f;
        float SmoothedNoise = 0.f;
        uint32 Rng = 0x3dfa3701;
        for (int32 Index = 0; Index < Size; ++Index)
        {
            const float T = static_cast<float>(Index) / (Size - 1);
            const float Frequency = FMath::Lerp(Spec.StartHz, Spec.EndHz, T) * (bBrighter ? 1.28f : 1.f);
            Phase += 2.f * PI * Frequency / SampleRate;
            Rng = Rng * 1664525u + 1013904223u;
            const float White = static_cast<float>(Rng >> 16) / 32767.5f - 1.f;
            SmoothedNoise = FMath::Lerp(SmoothedNoise, White, .24f);
            const float Tail = 1.f - T;
            const float Envelope = FMath::Min(T * 50.f, 1.f) * Tail * Tail;
            const float Note = .68f * FMath::Sin(Phase) + .22f * FMath::Sin(Phase * 1.51f);
            const float Value = FMath::Lerp(Note, SmoothedNoise, Spec.SoftNoise) * Envelope;
            Result[Index] = static_cast<int16>(FMath::RoundToInt(Value * 14000.f));
        }
        return Result;
    }
}

void CrossWeaponFeedback::Play(const AActor* Holder, ECrossWeaponCue Cue, bool bBrighter)
{
    const APawn* Pawn = Cast<APawn>(Holder);
    const UWorld* World = IsValid(Pawn) ? Pawn->GetWorld() : nullptr;
    const int32 Index = static_cast<int32>(Cue);
    const bool bRemoteShot=Pawn && !Pawn->IsPlayerControlled() && Cue==ECrossWeaponCue::Shot;
    if (!World || World->bIsTearingDown || !World->bAllowAudioPlayback || World->GetNetMode() == NM_DedicatedServer ||
        (!bRemoteShot && (!Pawn->IsPlayerControlled() || !Pawn->IsLocallyControlled())) || Index <= 0 || Index >= UE_ARRAY_COUNT(Palette))
    {
        return;
    }

    // Cache the small generated PCM per palette. Each playback has a separate consuming FIFO.
    check(IsInGameThread());
    static TArray<int16> Cached[UE_ARRAY_COUNT(Palette)][2];
    TArray<int16>& Samples = Cached[Index][bBrighter ? 1 : 0];
    const FPalette Spec = Palette[Index];
    if (Samples.IsEmpty())
    {
        Samples = MakeSignal(Spec, bBrighter);
    }

    USoundWaveProcedural* Wave = NewObject<USoundWaveProcedural>();
    Wave->SetSampleRate(SampleRate);
    Wave->NumChannels = 1;
    Wave->Duration = Spec.Seconds;
    Wave->bLooping = false;
    Wave->QueueAudio(reinterpret_cast<const uint8*>(Samples.GetData()), Samples.Num() * sizeof(int16));
    const bool bSurface = Cue == ECrossWeaponCue::ImpactConcrete || Cue == ECrossWeaponCue::ImpactMetal;
    const float Gain = bSurface ? .34f : (Cue == ECrossWeaponCue::Shot ? .7f : .47f);
    if(bRemoteShot)
    {
        auto* Settings=NewObject<USoundAttenuation>(Wave);
        Settings->Attenuation.bAttenuate=true;
        Settings->Attenuation.bSpatialize=true;
        Settings->Attenuation.AttenuationShapeExtents=FVector(350.f,0,0);
        Settings->Attenuation.FalloffDistance=4900.f;
        if(auto* Audio=UGameplayStatics::SpawnSoundAtLocation(Holder,Wave,Pawn->GetPawnViewLocation(),
            FRotator::ZeroRotator,.84f,.87f,0.f,Settings))
        {
            Audio->StopDelayed(Spec.Seconds/.87f+.06f);
        }
        return;
    }
    if (UAudioComponent* Audio = UGameplayStatics::SpawnSound2D(Holder, Wave, Gain))
    {
        // A procedural FIFO pads underruns with silence; never leave a silent voice running.
        Audio->StopDelayed(Spec.Seconds + .06f);
    }
}
void CrossWeaponFeedback::PlaySurfaceImpact(const AActor* Holder, bool bMetal, const FVector& Location)
{
    const APawn* Pawn = Cast<APawn>(Holder);
    const UWorld* World = IsValid(Pawn) ? Pawn->GetWorld() : nullptr;
    if (!World || World->bIsTearingDown || !World->bAllowAudioPlayback || World->GetNetMode() == NM_DedicatedServer ||
        !Pawn->IsPlayerControlled() || !Pawn->IsLocallyControlled() || Location.ContainsNaN())
        return;

    // Spatialization only affects playback of confirmed impacts.
    static TAutoConsoleVariable<int32> CVarSpatial(TEXT("Crossline.SpatialImpactAudio"), 1,
        TEXT("Play confirmed wall-contact feedback spatially (1) or use legacy centered effects (0)."));
    const bool bCentered = CVarSpatial.GetValueOnGameThread() == 0;

    if (bCentered)
    {
        Play(Holder, bMetal ? ECrossWeaponCue::ImpactMetal : ECrossWeaponCue::ImpactConcrete);
        return;
    }

    check(IsInGameThread());
    const CrosslineSurfaceAudio::FStyle Spec = CrosslineSurfaceAudio::Style(bMetal);
    const int32 Num = Spec.Lead + Spec.Body;
    static TArray<std::int16_t> Presets[2];
    TArray<std::int16_t>& PCM = Presets[bMetal ? 1 : 0];
    if (PCM.IsEmpty())
    {
        PCM.SetNumUninitialized(Num);
        CrosslineSurfaceAudio::Write(bMetal, PCM.GetData());
    }

    static TWeakObjectPtr<USoundAttenuation> SpatialSettings;
    USoundAttenuation* Rule = SpatialSettings.Get();
    if (!Rule)
    {
        Rule = NewObject<USoundAttenuation>();
        Rule->Attenuation.bAttenuate = true;
        Rule->Attenuation.bSpatialize = true;
        Rule->Attenuation.AttenuationShapeExtents = FVector(275.,0.,0.);
        Rule->Attenuation.FalloffDistance = 2450.f;
        SpatialSettings = Rule;
    }
    USoundWaveProcedural* Wave = NewObject<USoundWaveProcedural>();
    Wave->SetSampleRate(CrosslineSurfaceAudio::Rate);
    Wave->NumChannels = 1; // UE mixer spatializes the mono signal at the submitted location.
    Wave->Duration = Num / static_cast<float>(CrosslineSurfaceAudio::Rate);
    Wave->bLooping = false;
    Wave->QueueAudio(reinterpret_cast<const uint8*>(PCM.GetData()), Num * sizeof(std::int16_t));
    UAudioComponent* Audio = UGameplayStatics::SpawnSoundAtLocation(
        Holder, Wave, Location, FRotator::ZeroRotator, Spec.Gain, 1.f, 0.f, Rule);
    if (Audio) Audio->StopDelayed(Wave->Duration + .06f);

    if (FParse::Param(FCommandLine::Get(), TEXT("CrosslineFeedbackDiagnostics")))
        UE_LOG(LogTemp, Display, TEXT("CROSSLINE_WALL_AUDIO material=%s submitted=%d spatial=%d source=%s lead_samples=%d duration_samples=%d route=%s rate=%d gain=%.5f ui=%d"),
            bMetal ? TEXT("Metal") : TEXT("Concrete"), Audio != nullptr,
            Audio && Audio->bAllowSpatialization, *Location.ToCompactString(), Spec.Lead, Num,
            TEXT("spatial"), CrosslineSurfaceAudio::Rate, Spec.Gain, Audio && Audio->bIsUISound);
}
