
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/PostProcessVolume.h"
#include "Components/SpotLightComponent.h"
#include "Components/TextRenderComponent.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformProperties.h"

namespace CrosslineTransferSkyline
{
    constexpr const TCHAR* LandmarkNames277[]={TEXT("GlassRoof277"),TEXT("Pump02277"),TEXT("Pump03277"),TEXT("Pump04277")};
    FString LandmarkPackage277(int32 Group)
    {
        return FString(TEXT("/Game/Crossline/Art/Baked277/SM_"))+LandmarkNames277[Group];
    }

    // Transfer07 authored shells only. Validate the complete set before making any
    // visual substitutions; collision, transforms and authored map stay untouched.
    int32 TryVesselEnamel281(UWorld* World,UStaticMesh* Cylinder)
    {
        if(!Cylinder) return 0;
        auto* Base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Crossline/Maps/TransferMaterials/M_Transfer_Ochre.M_Transfer_Ochre"));
        auto* Finish=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Crossline/Art/M_CL_VesselEnamel281.M_CL_VesselEnamel281"));
        if(!Base || !Finish)
        {
            UE_LOG(LogTemp,Warning,TEXT("CROSSLINE_ENAMEL skipped: original or finish material missing"));
            return 0;
        }
        constexpr int32 N=3;
        const FVector Location[N]={{1430.,2070.,366.},{2110.,1990.,396.},{2670.,1500.,326.}};
        const FVector Scale[N]={{3.7,3.7,6.4},{3.9,3.9,7.},{3.4,3.4,5.6}};
        UStaticMeshComponent* Shells[N]={};
        for(TActorIterator<AStaticMeshActor> It(World);It;++It)
        {
            auto* Part=It->GetStaticMeshComponent();
            if(!Part || Part->GetStaticMesh()!=Cylinder || Part->GetMaterial(0)!=Base ||
               !It->ActorHasTag(TEXT("CrosslineTransfer07"))) continue;
            for(int32 I=0;I<N;++I)
            {
                if(!Part->GetComponentLocation().Equals(Location[I],.15) ||
                   !Part->GetComponentScale().Equals(Scale[I],.01)) continue;
                if(Shells[I])
                {
                    UE_LOG(LogTemp,Warning,TEXT("CROSSLINE_ENAMEL skipped: ambiguous shell index=%d"),I);
                    return 0;
                }
                Shells[I]=Part;
            }
        }
        for(auto* Shell:Shells)
        {
            if(!Shell)
            {
                UE_LOG(LogTemp,Warning,TEXT("CROSSLINE_ENAMEL skipped: incomplete shell set"));
                return 0;
            }
        }
        int32 Verified=0;
        for(auto* Shell:Shells)
        {
            Shell->SetMaterial(0,Finish);
            Verified+=Shell->GetMaterial(0)==Finish;
        }
        if(Verified!=N)
        {
            for(auto* Shell:Shells) Shell->SetMaterial(0,Base);
            return 0;
        }
        UE_LOG(LogTemp,Display,TEXT("CROSSLINE_ENAMEL shells=3 overrides_only=1"));
        return Verified;
    }

    void RecordArt283(UWorld& World,int32 Loaded,int32 Baked,int32 Labels,int32 Enamel,bool bFallback)
    {
        UE_LOG(LogTemp,Display,TEXT("CROSSLINE_ART cooked=%d loaded=%d baked=%d labels=%d enamel=%d fallback=%d"),
            FPlatformProperties::RequiresCookedData(),Loaded,Baked,Labels,Enamel,bFallback);
    }

    // Late afternoon lighting for the running Transfer07 world. Leave the level asset,
    // motion blur settings, exposure limits and navigation untouched.
    void ApplyAfternoonLight(UWorld* World)
    {
        for(TActorIterator<ADirectionalLight> It(World);It;++It)
        {
            auto* Sun=It->FindComponentByClass<UDirectionalLightComponent>();
            if (!Sun || !Sun->IsUsedAsAtmosphereSunLight() || Sun->Mobility!=EComponentMobility::Movable) continue;
            // Keep the authored sun angle so that spawn remains in shade.
            Sun->SetLightColor(FLinearColor(1.f,.857f,.718f));
            Sun->SetIntensity(9250.f);
            break;
        }
        for(TActorIterator<APostProcessVolume> It(World);It;++It)
        {
            if(!It->ActorHasTag(TEXT("CrosslineV4Lighting"))) continue;
            auto& Look=It->Settings;
            Look.bOverride_ColorSaturation=true;
            Look.ColorSaturation=FVector4(1.f,1.f,1.f,1.10f);
            Look.bOverride_ColorContrast=true;
            Look.ColorContrast=FVector4(1.f,1.f,1.f,1.065f);
            Look.bOverride_ColorGainShadows=true;
            Look.ColorGainShadows=FVector4(.98f,1.035f,1.12f,1.06f);
            Look.bOverride_VignetteIntensity=true;
            Look.VignetteIntensity=.22f;
            break;
        }
    }

    // Render-only infrastructure beyond the authored playable perimeter.
    // No physics geometry, navigation, shadowing into the lanes or gameplay events.
    void Install(UWorld* World)
    {
        if(!World || !World->IsGameWorld() || !World->GetMapName().EndsWith(TEXT("Transfer07"))) return;
        ApplyAfternoonLight(World);
        auto* Cube=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
        auto* Cylinder=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
        auto* Steel=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Crossline/Art/M_CL_Corrugated.M_CL_Corrugated"));
        auto* Concrete=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Crossline/Art/M_CL_Concrete.M_CL_Concrete"));
        if(!Cube || !Cylinder || !Steel || !Concrete)return;
        bool bStockArt=false, bForceFallback=false, bBakeArt=false;
        const int32 Enamel=bStockArt?0:TryVesselEnamel281(World,Cylinder);
        int32 Loaded283=0, Baked283=0, Labels283=0;
        bool bFallback283=!bStockArt;
        FActorSpawnParameters Param;Param.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        Param.ObjectFlags|=RF_Transient;
        auto* Art=World->SpawnActor<AActor>(AActor::StaticClass(),FTransform::Identity,Param);
        if(!Art)return;
        Art->SetActorEnableCollision(false);
        auto Group=[&](UStaticMesh* Mesh,UMaterialInterface* Material,const TCHAR* Name)
        {
            auto* C=NewObject<UInstancedStaticMeshComponent>(Art,FName(Name),RF_Transient);
            C->SetMobility(EComponentMobility::Movable);
            C->SetStaticMesh(Mesh);
            C->SetMaterial(0,Material);
            C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            C->SetGenerateOverlapEvents(false);
            C->SetCanEverAffectNavigation(false);
            C->SetCastShadow(false);
            C->SetReceivesDecals(false);
            C->bAffectDistanceFieldLighting=false;
            C->bAffectDynamicIndirectLighting=false;
            Art->AddInstanceComponent(C);
            C->RegisterComponent();
            return C;
        };
        auto* Frames=Group(Cube,Steel,TEXT("CrosslineSkylineFrames"));
        auto* Roofs=Group(Cube,Concrete,TEXT("CrosslineSkylineRoofs"));
        auto* Drums=Group(Cylinder,Concrete,TEXT("CrosslineSkylineVessels"));
        auto* Pipes=Group(Cylinder,Steel,TEXT("CrosslineSkylinePipes"));
        auto Box=[](UInstancedStaticMeshComponent* C,FVector P,FVector Dim)
        { C->AddInstance(FTransform(FQuat::Identity,P,Dim/100.)); };
        auto Beam=[](UInstancedStaticMeshComponent* C,FVector A,FVector B,double Thickness)
        {
            const auto Dir=B-A;
            C->AddInstance(FTransform(Dir.Rotation(),(A+B)*.5,FVector(Dir.Length(),Thickness,Thickness)/100.));
        };

        // Transfer hall's daylight gallery: rendered parts all sit on the
        // existing +526 cm roof. No pieces extend into the walkable space.
        if(!bStockArt)
        {
            auto* Zinc=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Crossline/Maps/TransferMaterials/M_Transfer_Zinc.M_Transfer_Zinc"));
            auto* Glass=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Crossline/Maps/TransferMaterials/M_Transfer_Glass.M_Transfer_Glass"));
            auto* Dark=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Crossline/Maps/TransferMaterials/M_Transfer_Dark.M_Transfer_Dark"));
            auto* Teal=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Crossline/Maps/TransferMaterials/M_Transfer_Teal.M_Transfer_Teal"));
            if(Zinc && Glass && Dark && Teal)
            {
                // Dev look review fallback: do not change the five shared
                // project materials or ask ISM to make uncooked permutations.
                int32 Count[4]={};
                UMaterialInterface* Mats[]={Teal,Zinc,Glass,Dark};
                enum { F=0, Z=1, G=2, K=3 };
                const bool bPumps=true;
                const bool bBake=bBakeArt;
                bool bUseMerged=!bBake && !bForceFallback;
                UStaticMesh* Merged[4]={};
                if(bUseMerged)
                {
                    for(int32 I=0;I<4;++I)
                    {
                        const FString Package=LandmarkPackage277(I);
                        Merged[I]=LoadObject<UStaticMesh>(nullptr,*(Package+TEXT(".")+FPackageName::GetShortName(Package)));
                        if(Merged[I]) ++Loaded283;
                    }
                    bUseMerged=Loaded283==4;
                    if(!bUseMerged)
                    {
                        for(auto*& Mesh:Merged) Mesh=nullptr;
                    }
                    if(!bUseMerged) UE_LOG(LogTemp,Warning,TEXT("CROSSLINE_MERGED fallback: four parts required"));
                }
                int32 LandmarkGroup=0;
                TArray<UPrimitiveComponent*> Parts[4];
                auto Piece=[&](UStaticMesh* Mesh,UMaterialInterface* Override,const FTransform& Transform)
                {
                    auto* C=NewObject<UStaticMeshComponent>(Art,NAME_None,RF_Transient);
                    C->SetMobility(EComponentMobility::Movable);
                    C->SetStaticMesh(Mesh);
                    if(Override) C->SetMaterial(0,Override);
                    C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                    C->SetGenerateOverlapEvents(false);
                    C->SetCanEverAffectNavigation(false);
                    C->SetCastShadow(false);
                    C->SetReceivesDecals(false);
                    C->bAffectDistanceFieldLighting=false;
                    C->bAffectDynamicIndirectLighting=false;
                    Art->AddInstanceComponent(C);
                    C->SetWorldTransform(Transform);
                    C->RegisterComponent();
                    return C;
                };
                auto ArtPart=[&](int32 Style,const FTransform& Transform)
                {
                    if(bUseMerged) return;
                    auto* C=Piece(Cube,Mats[Style],Transform);
                    if(bBake) Parts[LandmarkGroup].Add(C);
                    ++Count[Style];
                };
                auto PlainBox=[&](int32 Style,FVector Position,FVector Dim)
                {
                    ArtPart(Style,FTransform(FQuat::Identity,Position,Dim/100.));
                };
                // The glazed west ends are visible from the insertion; the
                // heavier ducts and the rear wing break up their silhouette.
                for(double X:{-55.,215.,485.})
                {
                    constexpr double Y=868.;
                    PlainBox(F,{X,Y,540.},{156.,326.,28.});
                    PlainBox(K,{X-75.,Y,587.},{13.,312.,92.});
                    for(int32 I=0;I<5;++I) PlainBox(G,{X-83.,Y+(I-2)*59.,588.},{5.,54.,71.});
                    for(int32 I=0;I<=5;++I) PlainBox(F,{X-85.,Y+(I-2.5)*59.,588.},{10.,5.,81.});
                    PlainBox(F,{X-86.,Y,628.},{11.,310.,9.});
                    PlainBox(F,{X-86.,Y,548.},{11.,310.,9.});
                    auto Panel=[&](int32 C,double Width,double YOff,double Thick)
                    {
                        const FVector A(X-93.,Y+YOff,633.),B(X+79.,Y+YOff,559.);
                        const FVector D=B-A;
                        ArtPart(C,FTransform(D.Rotation(),(A+B)*.5,FVector(D.Length(),Width,Thick)/100.));
                    };
                    Panel(Z,330.,0.,11.);
                    Panel(F,5.,-164.,16.); Panel(F,5.,164.,16.);
                    for(double Side:{-154.,154.}) for(int32 J=0;J<6;++J)
                    {
                        const double PX=X-64.+J*24.;
                        const double H=FMath::Max(8.,626.-(PX-X+93.)*74./172.-552.);
                        PlainBox(F,{PX,Y+Side,552.+H*.5},{25.,6.,H});
                    }
                }
                // A compact mechanical stack sits on a sealed plinth and
                // ties the rear wing to the service tower instead of floating.
                PlainBox(K,{725.,987.,536.},{162.,165.,20.});
                PlainBox(Z,{725.,987.,575.},{152.,156.,59.});
                PlainBox(F,{725.,987.,612.},{165.,162.,13.});
                for(int32 I=0;I<6;++I) PlainBox(K,{645.,987.,558.+I*7.},{4.,132.,2.8});
                for(double YY:{945.,1025.})
                {
                    PlainBox(Z,{747.,YY,671.},{43.,37.,110.});
                    PlainBox(F,{747.,YY,726.},{65.,57.,8.});
                }
                if(bPumps)
                {
                    int32 Units=0;
                    for(const FVector Vessel:{FVector(1430.,2070.,370.),FVector(2110.,1990.,390.),FVector(2670.,1500.,340.)})
                    {
                        LandmarkGroup=Units+1;
                        const double X=Vessel.X-Vessel.Z*.5, Y=Vessel.Y;
                        const double LadderCenter=Y-67.;
                        for(double Rail:{LadderCenter-19.,LadderCenter+19.})
                            PlainBox(Z,{X-15.,Rail,303.},{4.,5.,462.});
                        for(int32 I=0;I<16;++I)
                        {
                            const double H=91.+I*29.;
                            PlainBox(Z,{X-17.,LadderCenter,H},{6.,41.,5.});
                            if(I%5==0)for(double YOff:{-18.,18.})
                                PlainBox(F,{X+5.,LadderCenter+YOff,H},{47.,7.,12.});
                        }
                        // A numbered equipment plate follows the near side of
                        // each tank, attached to the existing flat service spine.
                        const double PlateY=Y+48., PlateZ=316.;
                        PlainBox(F,{X+1.,PlateY,PlateZ},{26.,105.,87.});
                        PlainBox(K,{X-14.,PlateY,PlateZ},{6.,99.,79.});
                        PlainBox(Z,{X-18.,PlateY,PlateZ+29.},{3.,91.,5.});
                        for(double Cap:{-44.,44.})for(double CapZ:{-33.,33.})
                            PlainBox(Z,{X-18.,PlateY+Cap,PlateZ+CapZ},{5.,4.,5.});
                        auto* Plate=NewObject<UTextRenderComponent>(Art,NAME_None,RF_Transient);
                        Plate->SetMobility(EComponentMobility::Movable);
                        Plate->SetHorizontalAlignment(EHTA_Center);
                        Plate->SetVerticalAlignment(EVRTA_TextCenter);
                        Plate->SetText(FText::FromString(FString::Printf(TEXT("P-%02d"),Units+2)));
                        Plate->SetTextRenderColor(FColor(224,234,224));
                        Plate->SetWorldSize(41.f);
                        Plate->SetCastShadow(false);
                        Plate->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                        Plate->SetGenerateOverlapEvents(false);
                        Plate->SetCanEverAffectNavigation(false);
                        Art->AddInstanceComponent(Plate);
                        Plate->SetWorldLocationAndRotation({X-20.,PlateY,PlateZ-4.},FRotator(0.,180.,0.));
                        Plate->RegisterComponent();
                        Labels283+=Plate->IsRegistered();
                        ++Units;
                    }
                    UE_LOG(LogTemp,Display,TEXT("CROSSLINE_PUMP units=%d collision=0 nav=0"),Units);
                }
                if(bUseMerged)
                {
                    for(auto* Mesh:Merged)
                    {
                        auto* C=Piece(Mesh,nullptr,FTransform::Identity);
                        Baked283+=(C->IsRegistered() && C->GetStaticMesh()==Mesh)?1:0;
                    }
                    bFallback283=Baked283!=4;
                    UE_LOG(LogTemp,Display,TEXT("CROSSLINE_MERGED meshes=4 text=3 collision=0 nav=0"));
                }
                UE_LOG(LogTemp,Display,TEXT("CROSSLINE_DAYLIGHT hall=GlassTransfer frames=%d zinc=%d glazing=%d gasket=%d collision=0 nav=0"),
                    Count[0],Count[1],Count[2],Count[3]);
            }
        }
        RecordArt283(*World,Loaded283,Baked283,Labels283,Enamel,bFallback283);
        // Continue the title illustration across the horizon behind the freight yard.
        // The new groups share the skyline's no-shadow, no-collision, no-nav setup.
        auto* Graphite=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Crossline/Maps/TransferMaterials/M_Transfer_Dark.M_Transfer_Dark"));
        auto* Window=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Crossline/Maps/TransferMaterials/M_Transfer_Glass.M_Transfer_Glass"));
        auto* Copper=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Crossline/Maps/TransferMaterials/M_Transfer_Ochre.M_Transfer_Ochre"));
        if(Graphite && Window && Copper)
        {
            auto* Iron=Group(Cube,Graphite,TEXT("TerminalGirders"));
            auto* Panes=Group(Cube,Window,TEXT("TerminalWindows"));
            auto* Trim=Group(Cube,Copper,TEXT("TerminalTrim"));
            // Concrete operations tower. The large 07 faces the player start.
            constexpr double TX=8460., TY=3430.;
            Box(Roofs,{TX,TY,1860.},{1410.,1740.,3720.});
            Box(Frames,{TX,TY+1160.,1360.},{1160.,620.,2720.});
            Box(Iron,{TX,TY,3730.},{1540.,1830.,80.});
            Box(Panes,{TX,TY,3970.},{1390.,1690.,410.});
            Box(Frames,{TX,TY,4300.},{1580.,1890.,275.});
            Box(Iron,{TX,TY,4445.},{1600.,1910.,32.});
            Box(Trim,{TX,TY,4160.},{1580.,1890.,36.});
            for(double Sign:{-1.,1.})
            {
                Box(Frames,{TX-710.,TY+Sign*814.,1850.},{70.,85.,3700.});
                Box(Iron,{TX-699.,TY+Sign*844.,2700.},{20.,20.,3850.});
                for(int32 I=-4;I<=4;++I)
                    Box(Iron,{TX+Sign*707.,TY+I*208.,3960.},{45.,24.,402.});
                for(int32 I=-3;I<=3;++I)
                    Box(Iron,{TX+I*227.,TY+Sign*850.,3960.},{26.,42.,402.});
                for(double Z:{4520.,4590.}) Box(Iron,{TX+Sign*697.,TY,Z},{15.,1710.,12.});
                Box(Iron,{TX,TY+Sign*850.,4590.},{1420.,18.,14.});
            }
            for(int32 I=-2;I<=2;++I)Box(Iron,{TX-701.,TY+I*320.,4518.},{16.,16.,142.});
            Box(Iron,{TX-300.,TY+460.,4750.},{32.,32.,590.});
            Box(Trim,{TX-300.,TY+460.,5040.},{62.,62.,76.});
            Box(Iron,{TX-741.,TY,2970.},{60.,1390.,1240.});
            Box(Trim,{TX-774.,TY,2360.},{15.,1390.,62.});
            auto* ID=NewObject<UTextRenderComponent>(Art,TEXT("TransferTowerID"),RF_Transient);
            ID->SetHorizontalAlignment(EHTA_Center);
            ID->SetVerticalAlignment(EVRTA_TextCenter);
            ID->SetText(FText::FromString(TEXT("07")));
            ID->SetTextRenderColor(FColor(255,243,220));
            ID->SetWorldSize(1140.f);
            ID->SetCastShadow(false);
            ID->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            ID->SetGenerateOverlapEvents(false);
            ID->SetCanEverAffectNavigation(false);
            Art->AddInstanceComponent(ID);
            ID->SetWorldLocationAndRotation({TX-790.,TY,2930.},FRotator(0.,180.,0.));
            ID->RegisterComponent();
            // Two shipyard booms beyond the north gantry, seen at different distances.
            for(int32 I=0;I<2;++I)
            {
                const double X=10200.+I*3800., Y=-6100.-I*3810., Z=3250.+I*280.;
                for(double Sign:{-1.,1.})
                {
                    Beam(Iron,{X,Y+Sign*830.,0.},{X,Y+Sign*300.,Z},143.);
                    Beam(Iron,{X,Y+Sign*550.,Z},{X,Y-150.,Z+1030.},73.);
                    Beam(Iron,{X,Y-150.,Z+1030.},{X,Y+(Sign<0.?-1370.:2650.),Z+(Sign<0.?20.:1160.)},22.);
                }
                Box(Trim,{X,Y-150.,Z},{530.,2510.,165.});
                Box(Iron,{X,Y-1080.,Z+200.},{560.,720.,380.});
                Box(Panes,{X,Y+610.,Z+230.},{450.,430.,380.});
                Beam(Iron,{X,Y+180.,Z},{X,Y+2680.,Z+1190.},120.);
                Beam(Iron,{X,Y+130.,Z+220.},{X,Y+2680.,Z+1190.},58.);
                Beam(Iron,{X,Y+2640.,Z+1170.},{X,Y+2640.,Z-400.},16.);
                Box(Trim,{X,Y+2640.,Z-410.},{85.,110.,122.});
            }
        }
        // Northbound freight loader: asymmetric bridge and lattice roof read as one landmark.
        const double CraneX=4270., Left=-3170., Right=-980.;
        for(double X:{CraneX,CraneX+630.})
        {
            for(double Y:{Left,Right})
            {
                const double Lean=Y==Left?124.:-124.;
                Beam(Frames,{X,Y,25.},{X+95.,Y+Lean,1420.},100.);
                // Keep both ends seated inside the finite leg and crossbeam spans.
                constexpr double AttachAlpha=(350.-25.)/(1420.-25.);
                const double Inboard=Y==Left ? 430. : -430.;
                Beam(Frames,{X+95.*AttachAlpha,Y+Lean*AttachAlpha,350.},
                            {X+95.,Y+Inboard,1410.},42.);
            }
            Box(Frames,{X+95.,(Left+Right)*.5,1410.},{85.,2440.,111.});
            Box(Frames,{X+95.,(Left+Right)*.5,1660.},{60.,2440.,56.});
            for(int I=0;I<8;++I)
            {
                const double Y=Left-80.+I*300.;
                Beam(Frames,{X+95.,Y,1450.+(I%2)*210.},{X+95.,Y+300.,1450.+((I+1)%2)*210.},31.);
            }
        }
        Box(Roofs,{CraneX+265.,Left+410.,1355.},{310.,350.,140.});
        Box(Frames,{CraneX+265.,Left+410.,1450.},{380.,420.,60.});
        Box(Frames,{CraneX+390.,-2080.,1490.},{820.,72.,56.});
        // Southbound utilities yard: tall process vessels create a different distant silhouette.
        for(int I=0;I<3;++I)
        {
            const double X=4470.+I*320.,Y=1150.+I*700., H=990.+((I+1)%3)*270.;
            Box(Drums,{X,Y,H*.5},{460.,460.,H});
            Box(Pipes,{X,Y,H+23.},{490.,490.,46.});
            Box(Drums,{X,Y,H+68.},{365.,365.,46.});
            Box(Pipes,{X,Y,H+117.},{108.,108.,88.});
            for(int J=1;J<=3;++J)
                Box(Pipes,{X,Y,H*J/4.},{473.,473.,22.});
            Box(Frames,{X-238.,Y,H*.58},{21.,43.,H*.75});
        }
        Box(Roofs,{5100.,715.,505.},{1100.,1040.,1010.});
        Box(Frames,{5060.,715.,1020.},{1220.,1110.,48.});
        Beam(Frames,{4250.,1205.,765.},{5190.,2650.,765.},45.);
        Beam(Frames,{4250.,1225.,827.},{5190.,2670.,827.},38.);
        UE_LOG(LogTemp,Display,TEXT("CROSSLINE_SKYLINE frames=%d structures=%d drums=%d pipes=%d passive=1"),
            Frames->GetInstanceCount(),Roofs->GetInstanceCount(),Drums->GetInstanceCount(),Pipes->GetInstanceCount());
    }
}
