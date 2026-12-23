// Transfer 07 removable dock-service contact plate; presentation only.
#pragma once
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
namespace CrosslineTerminalArt
{
// Vertical painted sector identity, never an interaction: the contact plate and
// gameplay prompt remain anchored to the real floor waypoint, not this building.
static void InstallZoneFace(UWorld* World,AActor* Site,int32 Zone,UStaticMesh* Cube,UMaterialInterface* Finish)
{
    const FName Installed(TEXT("CrosslineZoneFasciaInstalled"));
    if(!IsValid(Site)||Site->Tags.Contains(Installed))return;
    // Authored Outbound locker west wall / B vessel 2 west shell.
    const FVector Front=Zone==0?FVector(1990,-2040,170):FVector(2500,1500,255);
    FHitResult Hit;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(CrosslineFasciaSupport),false);
    if(!World->LineTraceSingleByChannel(Hit,Front-FVector(65,0,0),Front+FVector(55,0,0),ECC_Visibility,Query) ||
       !Hit.GetComponent() || FMath::Abs(Hit.ImpactPoint.X-Front.X)>45. || Hit.ImpactNormal.X>-.8)
    {
        UE_LOG(LogTemp,Display,TEXT("CROSSLINE_TERMINAL_FACE site=%d skipped=no_matching_wall"),Zone);
        return;
    }
    // Weld two rails into the curved tank or container wall. All decoration is passive.
    // No faux touchscreen, buttons, E symbol, glow or hidden collision.
    const FVector Center=Hit.ImpactPoint;
    AActor* Host=Hit.GetActor();
    if(!Host)return;
    int32 Parts=0;
    auto Group=[&](FName Name,const FLinearColor& Tint)
    {
        auto* C=NewObject<UInstancedStaticMeshComponent>(Host,Name,RF_Transient);
        auto* Mat=UMaterialInstanceDynamic::Create(Finish,C);
        Mat->SetVectorParameterValue(TEXT("Color"),Tint);
        C->SetMobility(EComponentMobility::Movable); C->SetStaticMesh(Cube); C->SetMaterial(0,Mat);
        C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetGenerateOverlapEvents(false);
        C->SetCanEverAffectNavigation(false); C->SetCastShadow(false); C->SetReceivesDecals(false);
        C->bAffectDistanceFieldLighting=false; C->bAffectDynamicIndirectLighting=false;
        C->SetupAttachment(Hit.GetComponent());
        C->SetAbsolute(false,false,true); Host->AddInstanceComponent(C); C->RegisterComponent();
        return C;
    };
    auto* Steel=Group(TEXT("CrosslineZoneSteel"),FLinearColor(.09f,.12f,.14f));
    auto* Lacquer=Group(TEXT("CrosslineZoneEnamel"),Zone==0?FLinearColor(.015f,.20f,.17f):FLinearColor(.060f,.085f,.093f));
    auto* Ink=Group(TEXT("CrosslineZoneLegend"),FLinearColor(.93f,.92f,.77f));
    auto* Code=Group(TEXT("CrosslineZoneCode"),Zone==0?FLinearColor(.23f,.79f,.62f):FLinearColor(.99f,.48f,.06f));
    auto Slab=[&](UInstancedStaticMeshComponent* C,double X,double Y,double Z,double DX,double DY,double DZ,double Roll=0.)
    {
        C->AddInstance(FTransform(FRotator(0.,0.,Roll),Center+FVector(X,Y,Z),FVector(DX,DY,DZ)/100.),true); ++Parts;
    };
    for(double Y:{-48.,48.})Slab(Steel,4,Y,0,31,8,124);
    Slab(Steel,-11,0,0,6,119,151);
    Slab(Lacquer,-15,0,0,2.2,114,146);
    Slab(Code,-16.6,0,53,1.3,114,21);
    Slab(Ink,-16.6,0,-57,1.3,85,3);
    // Hero letter is lettering, not a screen. Painter's bars and a contrasting header
    // survive low resolution without adding another HUD label.
    if(Zone==0)
    {
        Slab(Ink,-17,-14,-4,1.7,8,75,20);
        Slab(Ink,-17,14,-4,1.7,8,75,-20);
        Slab(Ink,-17,0,-10,1.7,33,8);
    }
    else
    {
        Slab(Ink,-17,-22,-3,1.7,9,69);
        Slab(Ink,-17,0,27,1.7,40,8); Slab(Ink,-17,0,-2,1.7,40,8); Slab(Ink,-17,0,-33,1.7,40,8);
        Slab(Ink,-17,22,12,1.7,9,22); Slab(Ink,-17,22,-18,1.7,9,22);
    }
    for(int32 J=0;J<=Zone;++J)Slab(Steel,-17.8,-43.+J*12.,53,1.4,6,12);
    Site->Tags.AddUnique(Installed);
    UE_LOG(LogTemp,Display,TEXT("CROSSLINE_TERMINAL_FACE site=%d support=%s pos=%s marker_dist_cm=%.1f parts=%d kind=zone_identity passive=1"),
        Zone,*GetNameSafe(Host),*Center.ToCompactString(),FVector::Dist2D(Center,Site->GetActorLocation()),Parts);
}

static void Install(UWorld* World,AActor* SiteA,AActor* SiteB)
{
}
}
