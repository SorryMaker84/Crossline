#include "CrosslineRoundAudio.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWaveProcedural.h"

void CrosslineRoundAudio::PlayContact(const UObject* Context,EContact Kind)
{
    const UWorld* World=Context?Context->GetWorld():nullptr;
    if(!World || World->bIsTearingDown || !World->bAllowAudioPlayback || World->GetNetMode()==NM_DedicatedServer)return;
    check(IsInGameThread());
    constexpr int Rate=24000;
    static TArray<int16> Sounds[3];
    const bool Hurt=Kind==EContact::Injury;
    const bool Won=Kind==EContact::Elimination;
    auto& Data=Sounds[static_cast<int32>(Kind)];
    // One dry click, a rising two-note confirmation, or a low, soft-edged thump.
    if(Data.IsEmpty())
    {
        Data.SetNumUninitialized(Won?6000:Hurt?4920:2400);
        FRandomStream Random(330);
        float Low=0.f;
        for(int32 I=0;I<Data.Num();++I)
        {
            const float T=float(I)/Rate;
            const float Noise=Random.FRandRange(-1.f,1.f);
            Low+=.18f*(Noise-Low);
            const float Attack=FMath::Min(T*1200.f,1.f);
            const float Tone=Hurt ?
                (.75f*FMath::Sin(2.f*PI*T*(135.f-245.f*T))+Low)*FMath::Exp(-19.f*T):
                (.52f*FMath::Sin(2.f*PI*1175.f*T)+.28f*FMath::Sin(2.f*PI*1760.f*T)+.43f*Noise)*FMath::Exp(-47.f*T);
            const float U=FMath::Max(0.f,T-.058f);
            const float Chime=Won?.65f*FMath::Sin(2.f*PI*1568.f*U)*FMath::Exp(-20.f*U):0.f;
            Data[I]=int16(FMath::Clamp((Tone+Chime)*Attack,-1.f,1.f)*20500.f);
        }
    }
    auto* Wave=NewObject<USoundWaveProcedural>();
    Wave->SetSampleRate(Rate);
    Wave->NumChannels=1;
    Wave->Duration=float(Data.Num())/Rate;
    Wave->bLooping=false;
    Wave->QueueAudio(reinterpret_cast<const uint8*>(Data.GetData()),Data.Num()*sizeof(int16));
    if(auto* Voice=UGameplayStatics::SpawnSound2D(Context,Wave,Hurt?.86f:.63f))
    {
        Voice->StopDelayed(Wave->Duration+.06f);
    }
}
