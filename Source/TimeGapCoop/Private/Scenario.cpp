#include "Facility.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "UnrealClient.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"

void AFacilityState::Scenario(float Dt){
#if !UE_BUILD_SHIPPING
    using V=FVector;
    const bool Tour=FParse::Param(FCommandLine::Get(),TEXT("ArcTour"));
    const bool Pair=FParse::Param(FCommandLine::Get(),TEXT("ArcPair"));
    const bool Check=FParse::Param(FCommandLine::Get(),TEXT("ArcCheck"));
    const bool Menu=FParse::Param(FCommandLine::Get(),TEXT("ArcMenu"));
    if(!Tour&&!Pair&&!Check&&!Menu)return;
    auto* Host=Cast<AFacilityController>(GetWorld()->GetFirstPlayerController());
    if(!Host||!Host->PlayerState||!Host->GetPawn())return;
    auto* R=Cast<ACoopCharacter>(Host->GetPawn());if(!R)return;
    const double Now=GetServerWorldTimeSeconds();
    const bool Auth=HasAuthority();
    FString Root=FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()/TEXT("Proof"));
    auto Shot=[&](FString Name,bool Hud=true){
        FScreenshotRequest::RequestScreenshot(Root/(Name+TEXT(".png")),Hud,false);
    };
    auto Exit=[](){FPlatformMisc::RequestExit(false);};
    auto Pos=[&](APlayerController* C,V P, double Yaw=0){
        if(!C||!C->GetPawn())return;
        C->GetPawn()->SetActorLocationAndRotation(Bay().World(P),FRotator(0,Bay().Heading+Yaw,0),false,nullptr,ETeleportType::TeleportPhysics);
        FRotator Rot(-14,Bay().Heading+Yaw,0);
        C->SetControlRotation(Rot);C->ClientSetRotation(Rot,true);
    };
    if(Menu){
        Clock+=Dt;
        if(Frame==0&&Clock>3){Shot(TEXT("Lobby"));++Frame;UE_LOG(LogTemp,Display,TEXT("ARC_MENU_ARRIVAL bay=%d"),D.Id);}
        if(Clock>4.2)Exit();
        return;
    }
    if(Pair){
        auto* PS=Host->GetPlayerState<ACoopPlayerState>();
        if(GetWorld()->TimeSeconds>108){UE_LOG(LogTemp,Error,TEXT("ARC_PAIR_TIMEOUT"));Exit();return;}
        static bool Rejoining=false;
        static bool Observed=false;
        static bool Returned=false;
        if(Rejoining && !Auth && !Observed){
            if(D.Id==7&&D.Won&&!PS->Participates&&Host->GetViewTarget()&&Host->GetViewTarget()->IsA<ACameraActor>()&&R->IsHidden()){
                UE_LOG(LogTemp,Display,TEXT("ARC_REJOIN_SPECTATOR"));
                Shot("Observer");Observed=true;Clock=0;
            }
            return;
        }
        if(Observed||Returned){
            Clock+=Dt;
            if(!Phase&&D.Id==1&&PlayerCount==2&&!PS->Ready&&!R->IsHidden()&&!Returned){
                UE_LOG(LogTemp,Display,TEXT("ARC_REJOIN_ROBOT"));Returned=true;Clock=0;
            }
            if((Returned&&Clock>(Auth?2.2:1.))||Clock>12)Exit();
            return;
        }
        if(!Phase){
            if(!PS->Ready&&!Frame){
                Host->DriveKey(Auth?"Zero":"Three",true);Host->DriveKey("F",true);Frame=1;
            }
            if(Auth&&ReadyCount==2&&PlayerCount==2){
                Clock+=Dt;
                if(Clock>2){
                    Host->Cursor=7;Host->MapOpen=true;Host->ServerStart();D.Next=Now+1.5;
                }
            }
            return;
        }
        if(D.Id!=7||!D.Next)return;
        double T=Now-D.Next;
        if(T<0)return;
        APlayerController* Peer=nullptr;
        if(Auth)for(auto It=GetWorld()->GetPlayerControllerIterator();It;++It)if(It->Get()!=Host)Peer=It->Get();
        auto Once=[&](int Marker,double Time,TFunction<void()> Do){
            if(Host->SampleStep==Marker&&T>=Time){Do();++Host->SampleStep;}
        };
        Once(0,0,[&](){Host->DriveKey("W",true);});
        Once(1,.78,[&](){Host->DriveKey("W",false);if(Auth){Pos(Host,{583,-225,92});Pos(Peer,{562,60,92},-30);}});
        Once(2,1.52,[&](){if(Auth)Host->DriveKey("E",true);});
        Once(3,2.3,[&](){Host->DriveKey("E",false);Host->DriveKey("W",true);});
        Once(4,4.30,[&](){Host->DriveKey("W",false);if(Auth){Pos(Host,{1666,235,92});Pos(Peer,{1510,-80,92},28);}});
        Once(5,5.15,[&](){if(Auth)Host->DriveKey("E",true);});
        Once(6,6.1,[&](){Host->DriveKey("E",false);if(Auth){Pos(Host,{3650,-375,92},9);Pos(Peer,{3650,375,92},-9);}});
        Once(7,7.15,[&](){Host->DriveKey("E",true);});
        Once(8,9.85,[&](){Host->DriveKey("E",false);if(Auth){Pos(Host,{3940,-88,92});Pos(Peer,{3910,88,92});}Host->DriveKey("W",true);});
        Once(9,11.35,[&](){Host->DriveKey("W",false);if(Auth){Pos(Host,{4450,-24,92});Pos(Peer,{4300,156,92},-23);}});
        Once(10,12.12,[&](){if(Auth)Host->DriveKey("E",true);});
        Once(11,13.10,[&](){UE_LOG(LogTemp,Display,TEXT("ARC_PAIR_RESULT authority=%d stage=%d won=%d"),int(Auth),D.Stage,int(D.Won));});
        if(T<13.65&&T*12>=Frame-1){Shot(FString::Printf(TEXT("%s%04d"),Auth?TEXT("Host"):TEXT("Peer"),Frame-1));++Frame;}
        if(T>14&&!Auth&&!Rejoining){
            Rejoining=true;
            GetGameInstance<UCoopGameInstance>()->ConnectAddress(FText::FromString(TEXT("127.0.0.1:17846")));
        }
        if(T>18&&Auth&&Peer&&Peer->PlayerState&&PlayerCount==2&&!Peer->GetPlayerState<ACoopPlayerState>()->Participates){
            UE_LOG(LogTemp,Display,TEXT("ARC_REJOIN_HOME"));
            Host->InputArc(2);Returned=true;Clock=0;
        }
        if(T>32)Exit();
        return;
    }
    if(Check){
        Clock+=Dt;
        if(Clock<.15)return;
        Clock=0;
        int Index=Frame/3+1;
        if(Index>46){UE_LOG(LogTemp,Display,TEXT("ARC_CHECK_COMPLETE"));Exit();return;}
        if(Frame%3==0){
            Host->GetPlayerState<ACoopPlayerState>()->Participates=Index!=1;
            Phase=Index!=1;ResetBay(Index);
        }else if(Frame%3==1){
            int Free=0,Floor=0;
            FCollisionQueryParams Q(SCENE_QUERY_STAT(ArcCheck),false,R);
            for(int i=0;i<4;i++){
                auto P=Bay().Spawn(i);
                if(!GetWorld()->OverlapBlockingTestByChannel(P,FQuat::Identity,ECC_Pawn,FCollisionShape::MakeCapsule(34,88),Q))Free++;
                if(GetWorld()->LineTraceTestByChannel(P,P-V(0,0,145),ECC_Visibility,Q))Floor++;
            }
            int Stage=D.Stage,Score=D.Score,OwnerID=D.Owner;
            Host->Command(D.Epoch,-100,0);
            bool Block=D.Stage==Stage&&D.Score==Score&&D.Owner==OwnerID;
            UE_LOG(LogTemp,Display,TEXT("ARC_ROOM id=%02d free=%d floor=%d invalid=%d points=%d"),Index,Free,Floor,int(Block),Points().Num());
            if(Index==4){
                auto P=Bay().World({980,0,91});
                bool Tall=GetWorld()->OverlapBlockingTestByChannel(P,FQuat::Identity,ECC_Pawn,FCollisionShape::MakeCapsule(34,88),Q);
                bool Low=GetWorld()->OverlapBlockingTestByChannel(P-V(0,0,28),FQuat::Identity,ECC_Pawn,FCollisionShape::MakeCapsule(34,60),Q);
                UE_LOG(LogTemp,Display,TEXT("ARC_TUNNEL standingBlock=%d lowBlock=%d"),Tall,Low);
            }
            Host->ServerReset();
        }else{
            UE_LOG(LogTemp,Display,TEXT("ARC_RESET id=%02d clean=%d"),Index,D.Id==Index&&D.Stage==0&&D.Owner==-1&&D.Item==-1&&!D.Won&&!D.Expired&&D.Marks.Num()==96);
        }
        ++Frame;return;
    }
    if(Tour){
        Clock+=Dt;
        ACameraActor* Cam=nullptr;
        for(TActorIterator<ACameraActor> It(GetWorld());It;++It){Cam=*It;break;}
        if(!Cam||Clock<3.)return;
        auto* Lens=Cam->GetCameraComponent();
        auto Roof=[&](bool Hide){
            for(TActorIterator<AFacilityRoom> It(GetWorld());It;++It){
                TArray<UInstancedStaticMeshComponent*> Components;It->GetComponents(Components);
                for(auto* C:Components)if(C->ComponentHasTag("Roof"))C->SetHiddenInGame(Hide);
            }
        };
        if(Frame==0){
            Roof(true);Cam->SetActorLocationAndRotation({16750,12650,37200},FRotator(-90,-90,0));
            Lens->SetProjectionMode(ECameraProjectionMode::Orthographic);Lens->SetOrthoWidth(64800);
            Host->SetViewTarget(Cam);
            ++Frame;return;
        }
        if(Frame==1){if(Clock<4.)return;Shot("Plan",false);++Frame;return;}
        if(Frame==2){
            if(Clock<4.55)return;Roof(false);Lens->SetProjectionMode(ECameraProjectionMode::Perspective);Lens->SetFieldOfView(80);
            Host->SetViewTarget(R);Host->MapOpen=true;++Frame;return;
        }
        if(Frame==3){if(Clock<5.)return;Shot("Atlas");++Frame;return;}
        if(Frame<4+46*9){
            const int Id=(Frame-4)/9+1,Tick=(Frame-4)%9;
            if(Tick==0){
                Host->MapOpen=false;Host->GetPlayerState<ACoopPlayerState>()->Participates=Id!=1;Phase=Id!=1;
                ResetBay(Id);
                Host->SetViewTarget(Cam);
                double W=Bay().Size.Y*100;
                Cam->SetActorLocationAndRotation(Bay().World({112,-W*.215,Id==45?935.:465.}),FRotator(Id==45?-8:-16,Bay().Heading+17,0));
            }
            if(Tick==7)Shot(FString::Printf(TEXT("Room%02d"),Id));
            ++Frame;return;
        }
        int ShotNo=Frame-4-46*9;
        const int Rooms[]={1,2,3,5,6,7,10,19,32,33,34,36,42,44,45,46};
        if(ShotNo<UE_ARRAY_COUNT(Rooms)*36){
            int Id=Rooms[ShotNo/36];
            double T=(ShotNo%36)/36.;
            if(ShotNo%36==0){
                Host->GetPlayerState<ACoopPlayerState>()->Participates=Id!=1;Phase=Id!=1;
                ResetBay(Id);Host->SetViewTarget(Cam);
            }
            double Far=Id==1?1510:Id==6?1170:Id==34?545:FMath::Min(2900.,Bay().Size.X*52.);
            V Eye=Bay().World({130+Far*T,-Bay().Size.Y*22.*(1.-T),385.+143.*T});
            V Look=Bay().World({1170+Far*T,0,132});
            Cam->SetActorLocationAndRotation(Eye,(Look-Eye).Rotation());
            if(ShotNo%36>=2)Shot(FString::Printf(TEXT("Fly%04d"),ShotNo/36*34+ShotNo%36-2),false);
        }else if(ShotNo>UE_ARRAY_COUNT(Rooms)*36+10)Exit();
        ++Frame;
    }
#endif
}
