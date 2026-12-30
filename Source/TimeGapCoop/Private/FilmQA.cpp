#include "Facility.h"
#include "CityCar.h"
#include "Components/StaticMeshComponent.h"
#include "CityFrames.h"
#include "CitySection.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "EngineUtils.h"
#include "Engine/DirectionalLight.h"
#include "Components/DirectionalLightComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "UnrealClient.h"

void AFacilityState::LightCity(){
    const auto* PC=GetWorld()->GetFirstPlayerController();
    if(!PC||!PC->IsLocalController()||!PC->PlayerCameraManager)return;
    if(!Sun.IsValid()){
        for(TActorIterator<ADirectionalLight> It(GetWorld());It;++It){
            Sun=It->FindComponentByClass<UDirectionalLightComponent>();if(Sun.IsValid())break;
        }
        if(!Sun.IsValid())return;
    }
    const FVector Focus=PC->PlayerCameraManager->GetCameraLocation();
    double A=1.-FMath::SmoothStep(4700.,11100.,FVector::Distance(Focus,FVector(65100,31600,200)));
    const int Shift=(D.Id>=22&&D.Id<=24)?D.Id-21:D.Id==46?4:0;
    const int Twilight=Shift?36+Shift:FMath::RoundToInt(A*36.);
    // Round the aerial frustum to 200 m steps. Include the far coastline in the last cascade.
    const int AltitudeBand=FMath::CeilToInt(FVector::Dist(Focus,FVector(2800,10950,0))/20000.);
    const int Scale=Focus.Z>34000.?FMath::Clamp(AltitudeBand+5,11,38)*20000:Focus.Z>14500?87500:Focus.Z>5000?39100:20500;
    if(Twilight!=Sunset){
        const int Last=Sunset>36?Sunset-36:0;
        Sunset=Twilight;
        const float Blend=FMath::Clamp(Twilight/36.f,0.f,1.f);
        Sun->SetIntensity(Shift==1?3.23f:Shift==2?2.9f:Shift==3?.604f:Shift==4?.824f:FMath::Lerp(3.78f,.968f,Blend));
        Sun->SetLightColor(Shift==1?FLinearColor(1.f,.635f,.451f):Shift==2?FLinearColor(1.f,.494f,.203f):Shift==3?FLinearColor(.327f,.481f,1.f):Shift==4?FLinearColor(.636f,.515f,1.f):FMath::Lerp(FLinearColor(1,.855f,.69f,1),FLinearColor(.816f,.591f,.98f,1),Blend),false);
        if(Last!=Shift){
            const FRotator Solar=Shift==1?FRotator(-11.41,-112.54,0):Shift==2?FRotator(-6.03,-17.20,0):Shift==3?FRotator(-22.1,70.61,0):Shift==4?FRotator(-7.04,26.81,0.):FRotator(-43,36,0);
            Sun->SetWorldRotation(Solar);
            int32 Affected=0;
            for(TActorIterator<ACitySection> It(GetWorld());It;++It){
                TInlineComponentArray<UInstancedStaticMeshComponent*> Sections;
                It->GetComponents(Sections);
                for(auto* Part:Sections){
                    const UStaticMesh* Shape=Part->GetStaticMesh();
                    if(!Shape)continue;
                    const auto Name=Shape->GetFName();
                    if(Name!=TEXT("SM_Celestial")&&Name!=TEXT("SM_DeepWater")&&Name!=TEXT("SM_TideShelf"))continue;
                    Part->SetScalarParameterValueOnMaterials(TEXT("ShiftHour"),float(Shift));++Affected;
                }
            }
            UE_LOG(LogTemp,Display,TEXT("CITY_WEATHER profile=%d sky_ocean_shelf=%d"),Shift,Affected);
        }
    }
    if(Scale!=ShadowLimit){
        ShadowLimit=Scale;
        Sun->SetDynamicShadowDistanceMovableLight(float(Scale));
        // Keep playable ground shots sharp. Reserve dense far samples for elevated overviews.
        Sun->SetCascadeDistributionExponent(Scale>100000?1.f:3.f);
        Sun->SetShadowBias(Scale>100000?.215f:.5f);
    }
}

// Rail columns in metres: shot, room, frame count, eye A, look A, eye B, look B, lens A & B, player and yaw.
void AFacilityState::FilmQA(float Dt){
#if WITH_EDITOR && !UE_BUILD_SHIPPING
    if(!FParse::Param(FCommandLine::Get(),TEXT("CityTour"))||!HasAuthority()||!Library||D.Marks.Num()!=96)return;
    auto* PC=Cast<AFacilityController>(GetWorld()->GetFirstPlayerController());
    if(!PC||!PC->GetPawn()||!PC->PlayerState)return;
    static TArray<FString> Rows;
    static TWeakObjectPtr<ACameraActor> Lens;
    static FString Destination,Name;
    static int Sample=0,Sequence=0;
    static bool Prepared=false,Armed=false;
    Clock+=Dt;
    if(Rows.IsEmpty()){
        if(Clock<1.65)return;
        FString File=TEXT("Voyage");
        FParse::Value(FCommandLine::Get(),TEXT("CameraSheet="),File);
        File=FPaths::GetBaseFilename(File);
        if(!FFileHelper::LoadFileToStringArray(Rows,*(FPaths::ProjectDir()/TEXT("QA")/(File+TEXT(".tsv"))))||Rows.IsEmpty()){CityFrames::Flush();FPlatformMisc::RequestExit(false);return;}
        Destination=FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()/TEXT("Proof/Reels")/File);
        IFileManager::Get().MakeDirectory(*Destination,true);
        Lens=GetWorld()->SpawnActor<ACameraActor>();
        Lens->GetCameraComponent()->bConstrainAspectRatio=false;
        if(auto* UI=PC->GetHUD())UI->bShowHUD=false;
        Frame=0;Clock=0;
    }
    if(!Rows.IsValidIndex(Frame)){
        if(Clock>.74){
            UE_LOG(LogTemp,Display,TEXT("CITY_REEL_END shots=%d frames=%d"),Frame,Sequence);CityFrames::Flush();FPlatformMisc::RequestExit(false);
        }
        return;
    }
    TArray<FString> V;Rows[Frame].ParseIntoArray(V,TEXT("\t"),false);
    if(V.Num()<17){Frame++;return;}
    auto N=[&](int i){return FCString::Atod(*V[i]);};
    const int ID=N(1),Samples=FMath::Max(int(N(2)),2);
    auto Point=[&](int i){
        FVector P=FVector(N(i),N(i+1),N(i+2))*100.;
        if(ID==-2&&i<17&&Fleet.IsValidIndex(1)&&Fleet[1])return Fleet[1]->Carriage->GetComponentTransform().TransformPosition(P);
        return ID>0?Bay().World(P):P;
    };
    if(!Prepared){
        if(ID>0&&(D.Id!=ID||(ID==1&&Phase!=0))){
            Phase=ID==1?0:1;
            PC->GetPlayerState<ACoopPlayerState>()->Participates=ID>1;
            ResetBay(ID);
        }
        if(ID<0&&!InTown()){
            ResetBay(1);PC->GetPlayerState<ACoopPlayerState>()->Ready=true;
            GetWorld()->GetAuthGameMode<AFacilityMode>()->StartArc(PC);
        }
        if(Fleet.IsValidIndex(1)&&Fleet[1]){
            auto* Van=Fleet[1].Get();
            Showcase=ID==-2&&V.Num()>=29?FMath::Clamp(int(N(28)),0,3):0;
            if(ID==-2){
                if(V.Num()>=27)Van->Dock(Point(23),N(26));
                else Van->Dock(Van->SpawnPoint,Van->SpawnAngle);
                Van->SeatPreview(V.Num()>21?int(N(21)):0,V.Num()>22?N(22):0.,V.Num()>29&&N(29)>0.);
                if(V.Num()>=28)Van->UpdateLights(N(27)==1,N(27)==2,N(22),0.);
            }else if(Van->ShowingCrew){
                Van->SeatPreview(-1,0.);Van->Dock(Van->SpawnPoint,Van->SpawnAngle);
            }
        }
        if(auto* R=Cast<ACoopCharacter>(PC->GetPawn())){
            if(ID==4)R->Crouch();
            else R->UnCrouch();
        }
        if(V.Num()>=21)PC->GetPawn()->SetActorLocationAndRotation(Point(17),FRotator(0,(ID>0?Bay().Heading:0)+N(20),0),false,nullptr,ETeleportType::TeleportPhysics);
        Name=V[0];Clock=0;Prepared=true;Sample=0;Armed=false;
        UE_LOG(LogTemp,Display,TEXT("CITY_RAIL %s bay=%d first=%d frames=%d"),*Name,ID,Sequence,Samples);
    }
    if(!Armed){
        const double T=Sample/double(Samples-1);
        const double Alpha=.61*T+.39*(3.-2.*T)*T*T;
        FVector Eye=FMath::Lerp(Point(3),Point(9),Alpha),Aim=FMath::Lerp(Point(6),Point(12),Alpha);
        Lens->SetActorLocationAndRotation(Eye,(Aim-Eye).Rotation());
        Lens->GetCameraComponent()->SetFieldOfView(FMath::Lerp(N(15),N(16),Alpha));
        PC->SetViewTarget(Lens.Get());
        Armed=true;
    }
    if(Clock<(Frame==0?1.53:.93)||FScreenshotRequest::IsScreenshotRequested())return;
    CityFrames::Capture(Destination/FString::Printf(TEXT("Frame%05d.png"),Sequence++),false);
    Armed=false;
    if(++Sample==Samples){Clock=0;Frame++;Prepared=false;}
#endif
}
