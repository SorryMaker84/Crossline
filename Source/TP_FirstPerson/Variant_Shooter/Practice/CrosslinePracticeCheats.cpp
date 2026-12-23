#include "CrosslinePracticeCheats.h"

#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
#include "ShooterCharacter.h"
#include "ShooterGameMode.h"

void UCrosslinePracticeCheats::Report(const FString& Message) const
{
    UE_LOG(LogTemp,Display,TEXT("CROSSLINE_PRACTICE %s"),*Message);
    if(APlayerController* PC=GetPlayerController())PC->ClientMessage(Message);
}

void UCrosslinePracticeCheats::CrossPracticeSite(FString Site)
{
#if !UE_BUILD_SHIPPING && !UE_BUILD_TEST
    Site.TrimStartAndEndInline();
    const int32 Index=Site.Equals(TEXT("A"),ESearchCase::IgnoreCase)?0:
        Site.Equals(TEXT("B"),ESearchCase::IgnoreCase)?1:INDEX_NONE;
    if(Index==INDEX_NONE){Report(TEXT("Usage: CrossPracticeSite A or B"));return;}
    APlayerController* PC=GetPlayerController();
    AShooterCharacter* Pawn=PC?PC->GetPawn<AShooterCharacter>():nullptr;
    UWorld* World=GetWorld();
    AShooterGameMode* Mode=World?World->GetAuthGameMode<AShooterGameMode>():nullptr;
    if(!Pawn || Pawn->IsDead() || !Mode || World->GetNetMode()!=NM_Standalone || !Mode->CanFight())
    {
        Report(TEXT("Enter a live local round with a living player first."));return;
    }
    FVector Marker;
    bool bActive=false;
    auto* Nav=FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
    FNavLocation Start;
    if(!Mode->GetPracticeSite(Index,Marker,bActive) || !Nav ||
        !Nav->ProjectPointToNavigation(Pawn->GetActorLocation(),Start,FVector(100.,100.,240.)))
    {
        Report(TEXT("Site or starting navigation point is unavailable."));return;
    }
    const double HalfHeight=Pawn->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    const FVector TowardPlayer=(Pawn->GetActorLocation()-Marker).GetSafeNormal2D(UE_SMALL_NUMBER,FVector::ForwardVector);
    for(int32 N=0;N<8;++N)
    {
        const FVector Sample=Marker+115.*TowardPlayer.RotateAngleAxis(45.*N,FVector::UpVector);
        FNavLocation Goal;
        if(!Nav->ProjectPointToNavigation(Sample,Goal,FVector(38.,38.,170.)))continue;
        const UNavigationPath* Path=UNavigationSystemV1::FindPathToLocationSynchronously(World,Start.Location,Goal.Location,Pawn);
        if(!Path || !Path->IsValid() || Path->IsPartial())continue;
        FVector Destination=Goal.Location+FVector(0.,0.,HalfHeight+2.);
        const FRotator Facing(0.,(Marker-Destination).Rotation().Yaw,0.);
        if(!World->FindTeleportSpot(Pawn,Destination,Facing) ||
            !FCrossSites::InRange(FVector::DistSquared2D(Destination,Marker),Destination.Z-Marker.Z) ||
            !Mode->CanSeeSiteFrom(Index,Destination,Pawn))continue;
        if(!Pawn->TeleportTo(Destination,Facing))continue;
        Pawn->GetCharacterMovement()->StopMovementImmediately();
        PC->SetControlRotation((Marker-Pawn->GetPawnViewLocation()).Rotation());
        Report(FString::Printf(TEXT("site=%s location=%s active=%d"),Index?TEXT("B"):TEXT("A"),
            *Pawn->GetActorLocation().ToCompactString(),bActive));
        return;
    }
    Report(TEXT("No reachable capsule position near this site."));
#endif
}

void UCrosslinePracticeCheats::CrossPracticeStatus()
{
#if !UE_BUILD_SHIPPING && !UE_BUILD_TEST
    const APlayerController* PC=GetPlayerController();
    const AShooterCharacter* Pawn=PC?PC->GetPawn<AShooterCharacter>():nullptr;
    const UWorld* World=GetWorld();
    const AShooterGameMode* Mode=World?World->GetAuthGameMode<AShooterGameMode>():nullptr;
    if(!Pawn || !Mode || World->GetNetMode()!=NM_Standalone){Report(TEXT("No local Crossline player."));return;}
    const auto* Sprint=Pawn->GetCrossSprint();
    Report(FString::Printf(TEXT("live=%d hp=%d slot=%d sprint=%d stamina=%.0f%% location=%s"),
        Mode->CanFight(),Pawn->CrossHP(),Pawn->CrossSlotIndex(),Sprint && Sprint->IsSprinting(),
        Sprint?100.f*Sprint->GetStaminaFraction():0.f,*Pawn->GetActorLocation().ToCompactString()));
    for(int32 I=0;I<2;++I)
    {
        FVector Marker;
        bool bActive=false;
        if(Mode->GetPracticeSite(I,Marker,bActive))
            Report(FString::Printf(TEXT("site=%s horizontal_m=%.1f active=%d"),I?TEXT("B"):TEXT("A"),
                FVector::Dist2D(Marker,Pawn->GetActorLocation())/100.,bActive));
    }
#endif
}
