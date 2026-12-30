#include "Facility.h"
#include "Meridian.h"
#include "CityPilot.h"
#include "Chartroom.h"
#include "CityRig.h"
#include "CityFrames.h"
#include "Sound/SoundWaveProcedural.h"
#include "CityCar.h"
#include "CityVista.h"
#include "TimeGallery.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "UnrealClient.h"
#include "EngineUtils.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/NetDriver.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/HUD.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"

// Local editor game runs only. Host and guest receive identical timed input sheets.
// Only the normal gameplay controllers send network requests.
void AFacilityState::CooperativeQA(float Dt){
#if WITH_EDITOR && !UE_BUILD_SHIPPING
    if(!FParse::Param(FCommandLine::Get(),TEXT("CitySuite"))||!Library||D.Marks.Num()!=96)return;
    auto* C=Cast<AFacilityController>(GetWorld()->GetFirstPlayerController());
    auto* R=C?Cast<ACoopCharacter>(C->GetPawn()):nullptr;
    auto* PS=C?C->GetPlayerState<ACoopPlayerState>():nullptr;
    if(!PS||!R||!C->IsLocalController())return;
    static const FString Session=FPlatformMisc::GetEnvironmentVariable(TEXT("CITY_PROOF_ID"));
    if(Session.Len()!=32)return;
    for(TCHAR K:Session)if(!FChar::IsHexDigit(K))return;
    const bool Host=HasAuthority();
    static const int32 GuestNumber=FCString::Atoi(*FPlatformMisc::GetEnvironmentVariable(TEXT("CITY_SEAT_ID")));
    const FString StationName=Host?TEXT("host"):GuestNumber==2?TEXT("guest2"):GuestNumber==3?TEXT("guest3"):TEXT("guest");
    const FString Directory=FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()/TEXT("QA/Runs")/Session);
    const FString Prefix=Directory/StationName;
    const FString Cmd=Prefix+TEXT(".in");
    // In a test session, record each authored mesh once on the first eligible component.
    // This reports a live assignment, independently of the player's lens and occlusion.
    static const bool AssetStudy=FPlatformMisc::GetEnvironmentVariable(TEXT("CITY_MESH_PROBE"))==TEXT("1");
    if(AssetStudy){
        static TSet<FName> Seen;
        static double NextSample=0.;
        const double Stamp=FPlatformTime::Seconds();
        if(Stamp>=NextSample){
            NextSample=Stamp+.103;
            for(TActorIterator<AActor> It(GetWorld());It;++It){
                if(!IsValid(*It)||It->IsHidden())continue;
                const bool Game=It->IsA<AFacilityState>()||It->IsA<ACoopCharacter>()||It->IsA<ACityCar>()||
                    It->IsA<AArcBody>()||It->IsA<ACityVista>()||It->IsA<AFacilityRoom>();
                if(!Game)continue;
                for(UActorComponent* Part:It->GetComponents()){
                    const auto* Shape=Cast<UStaticMeshComponent>(Part);
                    if(!IsValid(Shape)||!Shape->IsRegistered()||!Shape->IsVisible()||Shape->bHiddenInGame)continue;
                    const UStaticMesh* Asset=Shape->GetStaticMesh();
                    if(!IsValid(Asset)||Seen.Contains(Asset->GetFName()))continue;
                    const auto* Batch=Cast<UInstancedStaticMeshComponent>(Shape);
                    if(Batch&&Batch->GetInstanceCount()==0)continue;
                    if(!Asset->GetPathName().StartsWith(TEXT("/Game/TimeGap/City/Models/SM_")))continue;
                    Seen.Add(Asset->GetFName());
                    UE_LOG(LogTemp,Display,TEXT("CITY_REC_MESH view=%s room=%02d epoch=%d model=%s actor=%s"),
                        *StationName,D.Id,D.Epoch,*Asset->GetName(),*It->GetClass()->GetName());
                }
            }
        }
    }
#if DO_ENABLE_NET_TEST
    // QA limits simulation to Unreal's driver in a single loopback match on this computer.
    static const bool Simulating=FParse::Param(FCommandLine::Get(),TEXT("CityTransitTest"));
    if(Simulating&&PlayerArray.Num()>=2){
        static TWeakObjectPtr<UNetDriver> Applied;
        static double Sample=0;
        if(UNetDriver* Driver=GetWorld()->GetNetDriver()){
            if(Applied.Get()!=Driver){
                const bool Swell=FParse::Param(FCommandLine::Get(),TEXT("CityTransitSwell"));
                FPacketSimulationSettings Settings;
                Settings.PktLag=Swell?65:45;
                Settings.PktLagVariance=Swell?14:4;
                Settings.PktLoss=Swell?1:0;
                Driver->SetPacketSimulationSettings(Settings);
                Applied=Driver;
                const auto& Active=Driver->PacketSimulationSettings;
                UE_LOG(LogTemp,Display,TEXT("CITY_TRANSIT_PROFILE role=%s lag=%d variance=%d loss=%d"),
                    *StationName,Active.PktLag,Active.PktLagVariance,Active.PktLoss);
            }
            const double T=FPlatformTime::Seconds();
            if(T>Sample){
                Sample=T+1.;
                double Worst=0.;
                for(auto& Peer:PlayerArray)if(Peer)Worst=FMath::Max(Worst,double(Peer->GetPingInMilliseconds()));
                UE_LOG(LogTemp,Display,TEXT("CITY_TRANSIT_SAMPLE role=%s room=%02d ms=%.2f"),*StationName,D.Id,Worst);
            }
        }
    }
#endif
    static const bool Record=FParse::Param(FCommandLine::Get(),TEXT("CityFullRecord"));
    static const bool Clip=FParse::Param(FCommandLine::Get(),TEXT("CityStageRecord"));
    static const bool Convoy=FParse::Param(FCommandLine::Get(),TEXT("CityConvoyRecord"));
    static bool Rolling=false;
    static int32 Moves=0,Keys=0,EngineInputs=0,FixturesUsed=0;
    static int32 PlacementCount=0,MapSelections=0,ObservationViews=0;
    if(Convoy&&Rolling){
        static const FString Home=FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()/TEXT("Proof/Sessions")/Session);
        static int32 Take=0;
        static double At=-1.;
        const double Stamp=FPlatformTime::Seconds();
        if(Take<5100&&Stamp-At>=1./23.5&&!FScreenshotRequest::IsScreenshotRequested()){
            const int32 Seat=Host?0:GuestNumber;
            if(Take==0){
                IFileManager::Get().MakeDirectory(*Home,true);
                UE_LOG(LogTemp,Display,TEXT("CITY_CONVOY folder=%s role=%s seat=%d"),*Session,*StationName,Seat);
            }
            CityFrames::Capture(Home/FString::Printf(TEXT("Bus%d_%05d.jpg"),Seat,Take++),true);
            At=Stamp;
        }
    }
    if(!Convoy&&Clip&&!Record&&PlayerArray.Num()>=2&&D.Id>=1&&D.Id<=46&&(D.Id>1||!Phase)){
        static int32 NextImage=0;
        static double RecordTime=-5.;
        static int Wanted=0;
        static const FString Home=FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()/TEXT("Proof/Sessions")/Session);
        const double StampSeconds=FPlatformTime::Seconds();
        if(Wanted!=D.Id){
            Wanted=D.Id;
            IFileManager::Get().MakeDirectory(*Home,true);
            UE_LOG(LogTemp,Display,TEXT("CITY_STAGE id=%02d folder=%s sender=%s"),D.Id,*Session,*StationName);
        }
        if(StampSeconds>=RecordTime+.0318&&!FScreenshotRequest::IsScreenshotRequested()&&NextImage<16400){
            CityFrames::Capture(Home/FString::Printf(TEXT("Bay%02d%s%05d"),D.Id,Host?TEXT("H"):TEXT("G"),NextImage++),true);
            RecordTime=StampSeconds;
        }
    }
    if(Record&&!Convoy&&PlayerArray.Num()>=2){
        static int Shot=0;
        static double RecordedAt=-5.;
        static const bool MemoryBuffer=FPlatformMisc::GetEnvironmentVariable(TEXT("CITY_BUFFER_ID"))==Session;
        static const FString Place=FPaths::ConvertRelativePathToFull(MemoryBuffer?FPaths::ProjectDir()/TEXT("Proof/Sessions")/Session:FPaths::ProjectDir()/TEXT("Proof/Arrival"));
        if(Shot==0){
            IFileManager::Get().MakeDirectory(*Place,true);
            UE_LOG(LogTemp,Display,TEXT("CITY_ARRIVAL folder=%s role=%s ram=%d"),*Session,*StationName,MemoryBuffer);
        }
        double T=FPlatformTime::Seconds();
        if(Shot<4100&&T>=RecordedAt+1./29.&&!FScreenshotRequest::IsScreenshotRequested()){
            CityFrames::Capture(Place/FString::Printf(TEXT("%s%04d.png"),Host?TEXT("Driver"):TEXT("Navigator"),Shot++),true);
            RecordedAt=T;
        }
    }
    static TWeakObjectPtr<ACameraActor> Tripod;
    static int32 CameraEpoch=-1;
    if(Tripod.IsValid()&&D.Epoch!=CameraEpoch){
        C->SetViewTarget(R);
        Tripod->Destroy();Tripod.Reset();
    }
    static FCityPilot Pilot;
    Pilot.Update(this,C,R,Dt);
    static FString Last;
    static int32 Visits=0;
    static double Alive=FPlatformTime::Seconds();
    if(FPlatformTime::Seconds()-Alive>(Last.IsEmpty()?228.:94.)){
        UE_LOG(LogTemp,Error,TEXT("CITY_FAIL QA session timeout %s %d"),*StationName,D.Id);CityFrames::Flush();FPlatformMisc::RequestExit(false);return;
    }
    if(!IFileManager::Get().FileExists(*Cmd))return;
    FString Body;
    if(!FFileHelper::LoadFileToString(Body,*Cmd)||Body.IsEmpty()||Body==Last)return;
    TArray<FString> Lines;Body.ParseIntoArrayLines(Lines,true);
    if(Lines.Num()<2||Lines.Last()!=TEXT("OK"))return;
    Last=Body;Alive=FPlatformTime::Seconds();
    const int32 Serial=FCString::Atoi(*Lines[0]);
    bool Ending=false;
    const auto& B=Bay();
    // Route diagnostics stay in the isolated editor session. Record the server pawn
    // and the corresponding local proxy independently, in centimetres in that bay.
    static const bool TrackStudy=FPlatformMisc::GetEnvironmentVariable(TEXT("CITY_TRACK_PROBE"))==TEXT("1");
    if((TrackStudy||AssetStudy)&&D.Id>=2&&D.Id<=4){
        for(APlayerState* Participant:PlayerArray){
            const auto* Member=Cast<ACoopPlayerState>(Participant);
            const auto* Walker=Member?Cast<ACoopCharacter>(Member->GetPawn()):nullptr;
            if(!Walker||!Member->Participates||(!Host&&Walker!=R))continue;
            const auto Location=B.Local(Walker->GetActorLocation());
            const auto Motion=Walker->GetVelocity();
            UE_LOG(LogTemp,Display,TEXT("CITY_STRIDE room=%d epoch=%d user=%d own=%d xyz=%.3f,%.3f,%.3f speed=%.3f vz=%.3f floor=%d squat=%d state=%d step=%d t=%.4f"),
                D.Id,D.Epoch,Member->GetPlayerId(),int32(Walker==R),Location.X,Location.Y,Location.Z,Motion.Size2D(),Motion.Z,
                int32(Walker->GetCharacterMovement()->IsMovingOnGround()),int32(Walker->bIsCrouched),int32(Walker->MotionState),D.Stage,GetServerWorldTimeSeconds());
        }
    }
    auto Crew=[&](bool Remote)->ACoopCharacter*{
        if(!Remote)return R;
        for(auto& P:PlayerArray)if(P&&P!=PS)return Cast<ACoopCharacter>(P->GetPawn());
        return nullptr;
    };
    for(int32 J=1;J<Lines.Num()-1;J++){
        TArray<FString> P;Lines[J].ParseIntoArrayWS(P);
        if(P.IsEmpty())continue;
        auto Num=[&](int32 I){return P.IsValidIndex(I)?FCString::Atoi(*P[I]):0;};
        auto F=[&](int32 I){return P.IsValidIndex(I)?FCString::Atod(*P[I]):0.;};
        if(P[0]==TEXT("ROLL")&&Convoy)Rolling=Num(1)==1;
        Moves+=P[0]==TEXT("TO")||P[0]==TEXT("WALK");
        Keys+=P[0]==TEXT("KEY");
        EngineInputs+=P[0]==TEXT("GAS");
        FixturesUsed+=P[0]==TEXT("POS")||P[0]==TEXT("MAP")||P[0]==TEXT("EYE");
        PlacementCount+=P[0]==TEXT("POS");
        MapSelections+=P[0]==TEXT("MAP");
        ObservationViews+=P[0]==TEXT("EYE");
        if(P[0]==TEXT("REJOIN")&&!Host&&FPlatformMisc::GetEnvironmentVariable(TEXT("CITY_RECONNECT_TEST"))==TEXT("1")
            &&FPlatformMisc::GetEnvironmentVariable(TEXT("CITY_PILOT_PORT"))==TEXT("17858")){
            UE_LOG(LogTemp,Display,TEXT("CITY_RECONNECT_REQUEST user=%d room=%d epoch=%d"),PS->GetPlayerId(),D.Id,D.Epoch);
            GetGameInstance<UCoopGameInstance>()->ConnectAddress(FText::FromString(TEXT("127.0.0.1:17858")));
        }
        if(P[0]==TEXT("DIALPROBE")&&P.Num()==2&&!Record&&InTown())C->StreetAction(15,Num(1));
        if(P[0]==TEXT("COUNTERPINS")&&C->OrdersOpen&&C->MapOpen&&InTown())C->CheckCounterPins();
        if(P[0]==TEXT("MAPPOINT")&&P.Num()==3&&C->MapOpen&&InTown()&&F(1)>=0&&F(1)<1440&&F(2)>=0&&F(2)<810)
            C->ApplyMapClick(FVector2D(F(1),F(2)));
        if(P[0]==TEXT("KEY")&&P.Num()==3){
            static const TSet<FString> Allowed={TEXT("W"),TEXT("A"),TEXT("S"),TEXT("D"),TEXT("LeftShift"),TEXT("LeftControl"),TEXT("SpaceBar"),
                TEXT("Z"),TEXT("X"),TEXT("C"),TEXT("F"),TEXT("I"),TEXT("E"),TEXT("Q"),TEXT("R"),TEXT("B"),TEXT("K"),TEXT("P"),TEXT("O"),TEXT("L"),TEXT("M"),TEXT("V"),TEXT("G"),TEXT("H"),TEXT("Enter"),TEXT("Home"),
                TEXT("J"),TEXT("N"),TEXT("U"),TEXT("Y"),TEXT("One"),TEXT("Two"),TEXT("Three"),TEXT("Four"),TEXT("Five"),TEXT("Six"),TEXT("Seven"),TEXT("Eight"),TEXT("Nine"),TEXT("Zero"),
                TEXT("Up"),TEXT("Right"),TEXT("Down"),TEXT("Left")};
            if(Allowed.Contains(P[1]))C->DriveKey(FName(*P[1]),Num(2)!=0);
        }
        // Local observation camera. Live gameplay and both pawn cameras continue to tick.
        if(P[0]==TEXT("EYE")&&!Record){
            if(P.Num()==1){
                C->SetViewTarget(R);if(Tripod.IsValid())Tripod->Destroy();Tripod.Reset();
            }else if(P.Num()==8){
                if(!Tripod.IsValid()){
                    FActorSpawnParameters Setup;Setup.ObjectFlags|=RF_Transient;Setup.Owner=C;
                    Tripod=GetWorld()->SpawnActor<ACameraActor>(Setup);
                }
                if(Tripod.IsValid()){
                    const FVector CameraSpot=B.World({F(1),F(2),F(3)});
                    auto Direction=(B.World({F(4),F(5),F(6)})-CameraSpot).Rotation();
                    Tripod->Tags.AddUnique("QA_Observer");
                    Tripod->SetActorLocationAndRotation(CameraSpot,Direction);
                    Tripod->GetCameraComponent()->SetFieldOfView(FMath::Clamp(F(7),16.,118.));
                    Tripod->GetCameraComponent()->bConstrainAspectRatio=false;
                    C->SetViewTarget(Tripod.Get());CameraEpoch=D.Epoch;
                }
            }
        }
        if(P[0]==TEXT("MAP")&&Host&&Num(1)>0&&Num(1)<=46){
            C->MapOpen=true;C->Cursor=Num(1);
        }
        if(P[0]==TEXT("STEER")&&(Num(1)==8||Num(1)==9))C->InputArc(Num(1));
        if(P[0]==TEXT("GAS")&&P.Num()==4&&InTown()){
            if(auto* Car=InCar(PS)){
                C->Steering(Car,F(1),F(2),Num(3)!=0);
                C->NextDrive=GetWorld()->GetTimeSeconds()+.225;
            }
        }
        if(P[0]==TEXT("WALK")&&P.Num()==5)Pilot.Begin(-1,FVector(F(1),F(2),0),F(3),Num(4)!=0);
        if(P[0]==TEXT("TO")&&P.Num()==5&&Num(1)>=0&&Num(1)<96)Pilot.Begin(Num(1),FVector(F(2),F(3),0),19.,Num(4)!=0);
        if(P[0]==TEXT("STOP"))Pilot.Halt(0);
        if(P[0]==TEXT("TRACE")&&Pilot.RouteCount==0){
            Pilot.Walked=Pilot.PeakStep=0;Pilot.Last=Pilot.P;
        }
        if(P[0]==TEXT("POS")&&(P.Num()==7||P.Num()==8)){
            bool Peer=Num(1)!=0;
            if(!Host&&!Peer)continue;
            auto* Pawn=Crew(Host&&Peer);
            if(P.Num()==8){
                Pawn=nullptr;
                for(APlayerState* State:PlayerArray)if(State&&State->GetPlayerId()==Num(7)&&(Host||State==PS)){
                    Pawn=Cast<ACoopCharacter>(State->GetPawn());break;
                }
            }
            auto Q=FVector(F(2),F(3),F(4));
            if(!Pawn||Q.Z<20||Q.Z>B.Size.Z*100+150)continue;
            if(Q.X<1||Q.X>B.Size.X*100||FMath::Abs(Q.Y)>B.Size.Y*50){
                if(!InTown()||Pawn->AtBench()||PortRole(Pawn->GetPlayerState()?Pawn->GetPlayerState()->GetPlayerId():-1)>=0)continue;
                if(FPlatformMisc::GetEnvironmentVariable(TEXT("CITY_FREIGHT_STUDY"))==TEXT("1")){
                    if(FPortLift::Station(B.World(Q))<0)continue;
                }else{
                    if(FPlatformMisc::GetEnvironmentVariable(TEXT("CITY_SEAT_STUDY"))!=TEXT("1"))continue;
                    FStreetRest TestSlot;
                    BenchNear(B.World(Q),TestSlot);
                    if(!CityBenches.ContainsByPredicate([&](const FTransform& T){return FVector::DistSquared(T.GetLocation(),B.World(Q))<FMath::Square(400.);}))continue;
                }
            }
            Pawn->GetCharacterMovement()->StopMovementImmediately();
            if(D.Id==39){
                FHitResult Bed;
                const FVector X=B.World({Q.X,Q.Y,0.});
                if(GetWorld()->LineTraceSingleByChannel(Bed,X+FVector(0.,0.,160.),X-FVector(0.,0.,20.),ECC_WorldStatic,
                        FCollisionQueryParams(SCENE_QUERY_STAT(CityDigSpawn),false,Pawn))&&Bed.GetComponent()->ComponentHasTag("DigSurface"))
                    Q.Z+=Bed.ImpactPoint.Z-X.Z+8.;
            }
            Pawn->SetActorLocationAndRotation(B.World(Q),FRotator(0,B.Heading+F(5),0),false,nullptr,ETeleportType::TeleportPhysics);
            if(Pawn==R)C->SetControlRotation(FRotator(F(6),B.Heading+F(5),0));
            if(Host)Pawn->ForceNetUpdate();
        }
        if(P[0]==TEXT("DUPLICATE")&&P.Num()==4&&InTown()&&FPlatformMisc::GetEnvironmentVariable(TEXT("CITY_FREIGHT_STUDY"))==TEXT("1")){
            const int Slot=Num(1);
            if(Slot>=0&&Slot<4)C->DockAxis(D.Epoch,Slot,Lift(Slot/2).Control-Num(2),1000000,Num(3));
        }
        if(P[0]==TEXT("FARCASE")&&InTown()&&Num(1)>0&&Num(1)<=46)C->StreetAction(9,Num(1));
#if WITH_EDITOR
        if(P[0]==TEXT("TESTFRAMES"))C->StartTestFrames(Num(1),Num(2));
#endif
        if(P[0]==TEXT("STALE")&&D.Id==14){
            C->Pulse(D.Epoch-1);
            if(Host)for(auto It=GetWorld()->GetPlayerControllerIterator();It;++It){
                auto* Receiver=Cast<AFacilityController>(It->Get());
                if(Receiver&&Receiver!=C)Receiver->Hear(D.Epoch-1,PS->GetPlayerId(),TArray<uint8>{0,0},.35f,true);
            }
        }
        if(P[0]==TEXT("FACE"))C->SetControlRotation(FRotator(F(2),B.Heading+F(1),0));
        if(P[0]==TEXT("SHOT")&&P.Num()>1&&!Record&&!Clip){
            const int Number=Num(1);
            if(D.Id==37){
                
                for(USceneComponent* Component:Props)if(auto* Rig=Cast<UCityRig>(Component);Rig&&Rig->Seat==4&&Rig->LeftMix>.99f){
                    const int Side=Rig->ComponentTags.Contains("Turf1")?0:1;
                    if(!IsValid(Mowers[Side]))continue;
                    const auto Chair=Mowers[Side]->GetComponentTransform();
                    const double Left=FVector::Distance(Rig->GetSocketLocation("hand_l"),Chair.TransformPosition({-25.3,-29.1,133.4}));
                    const double Right=FVector::Distance(Rig->GetSocketLocation("hand_r"),Chair.TransformPosition({-25.3,29.1,133.4}));
                    UE_LOG(LogTemp,Display,TEXT("CITY_MOWER role=%s shot=%03d side=%d left=%.3f right=%.3f reach=%.3f pedal=%.3f"),*StationName,Number,Side,Left,Right,Rig->HandError,Rig->PedalError);
                }
            }
            if(auto* Skin=R->FindComponentByClass<UCityRig>()){
                auto Err=[&](FName Hand,const FVector& Goal,float Alpha){
                    if(Alpha<.98f)return -1.;
                    return FVector::Distance(Skin->GetSocketLocation(Hand),R->GetActorTransform().TransformPosition(Goal));
                };
                if(Terminals.Cell&&Skin->PropName=="Flux"){
                    auto& Cartridge=*Terminals.Cell;
                    const FVector Grip=Cartridge.GetComponentTransform().TransformPosition({0.,3.5,67.2});
                    const auto Right=Skin->GetSocketLocation("hand_r");
                    const auto Left=Cartridge.GetComponentTransform().InverseTransformPosition(Skin->GetSocketLocation("hand_l"));
                    UE_LOG(LogTemp,Display,TEXT("CITY_CELL shot=%d role=%s handle=%.3f side=%.3f z=%.3f"),Number,*StationName,(Right-Grip).Size(),Left.Size2D(),Left.Z);
                }
                if((D.Id==6||D.Id==7)&&Skin->PropName=="Sync"){
                    auto* Pad=Terminals.Palm[D.Owner==PS->GetPlayerId()?0:1];
                    if(Pad){
                        const auto Screen=Pad->GetComponentTransform();
                        auto Offset=[&](FName Name){return Screen.InverseTransformPosition(Skin->GetSocketLocation(Name));};
                        UE_LOG(LogTemp,Display,TEXT("CITY_PALM shot=%d role=%s wrist=%s finger=%s"),Number,*StationName,*Offset("hand_r").ToCompactString(),*Offset("ring_03_r").ToCompactString());
                    }
                }
                if(D.Id==45&&PS){
                    const auto UID=PS->GetPlayerId();
                    if(auto* Bar=Fixtures.FindRef(FName(TEXT("Pole"),UID+1)))if(auto* Blade=Fixtures.FindRef(FName(TEXT("Tine"),UID+1))){
                        auto* Hit=D.Pickups.FindByPredicate([UID](const FMaterialPickup& Piece){return Piece.User==UID;});
                        auto Here=B.Local(Blade->GetComponentLocation());
                        double EndGap=FVector::Distance(Bar->GetComponentTransform().TransformPosition({100.,0.,0.}),Blade->GetComponentTransform().TransformPosition({-12.6,0.,-1.1}));
                        UE_LOG(LogTemp,Display,TEXT("CITY_GLASS shot=%d role=%s deck=%.2f worker=%.2f pane=%d glass=%.4f tip=%.4f score=%d"),Number,*StationName,DeckHeight(),B.Local(R->GetActorLocation()).Z,Hit?Hit->Key:-1,1648.7-Here.X-4.55,EndGap,D.Score);
                    }
                }
                if(D.Id==46&&TideDisplay.Net&&TideDisplay.Prism){
                    const FVector Rim=B.Local(TideDisplay.Net->GetComponentTransform().TransformPosition({148.1,0.,8.6}));
                    const FVector Point=B.Local(TideDisplay.Prism->GetComponentLocation());
                    UE_LOG(LogTemp,Display,TEXT("CITY_TIDE shot=%d role=%s rim=%s prism=%s offsetXY=%.3f mass=%d"),Number,*StationName,*Rim.ToCompactString(),*Point.ToCompactString(),FVector::Dist2D(Rim,Point),D.Stock);
                }
                const FVector PoseAt=B.Local(R->GetActorLocation());
                UE_LOG(LogTemp,Display,TEXT("CITY_ACTION_POSE role=%s room=%02d shot=%03d prop=%s handL=%.3f handR=%.3f reach=%.3f x=%.2f y=%.2f z=%.2f"),
                   *StationName,D.Id,Number,Skin->PropName.IsEmpty()?TEXT("-"):*Skin->PropName,Err("hand_l",Skin->LeftGoal,Skin->LeftMix),Err("hand_r",Skin->RightGoal,Skin->RightMix),Skin->HandError,PoseAt.X,PoseAt.Y,PoseAt.Z);
            }
            const FString Shape=FPlatformMisc::GetEnvironmentVariable(TEXT("CITY_CAPTURE"));
            const FString Folder=Shape==TEXT("wide")?TEXT("Proof/CanvasWide"):Shape==TEXT("classic")?TEXT("Proof/CanvasClassic"):
                FPlatformMisc::GetEnvironmentVariable(TEXT("CITY_QUARTET"))==TEXT("1")?TEXT("Proof/Quartet"):TEXT("Proof/Actions");
            FString File=FPaths::ProjectDir()/Folder/FString::Printf(TEXT("%02d-%s-%03d.png"),D.Id,*StationName,Number);
            IFileManager::Get().MakeDirectory(*FPaths::GetPath(File),true);
            CityFrames::Capture(FPaths::ConvertRelativePathToFull(File),Num(2)!=0,true);
        }
        if(P[0]==TEXT("REPORT")){
            ++Visits;
            UE_LOG(LogTemp,Display,TEXT("CITY_SUITE_ROOM role=%s room=%02d pass=%d epoch=%d state=%d count=%d won=%d"),
                *StationName,Num(1),Num(2),D.Epoch,D.Stage,D.Score,D.Won);
        }
        if(P[0]==TEXT("END")){
            UE_LOG(LogTemp,Display,TEXT("CITY_RIG_FIXTURES role=%s placements=%d selections=%d cameras=%d"),
                *StationName,PlacementCount,MapSelections,ObservationViews);
            UE_LOG(LogTemp,Display,TEXT("CITY_INPUTS role=%s moves=%d keys=%d steering=%d fixtures=%d"),*StationName,Moves,Keys,EngineInputs,FixturesUsed);
            UE_LOG(LogTemp,Display,TEXT("CITY_SUITE_END role=%s rooms=%d pass=%d"),*StationName,Visits,Num(1));Ending=true;
        }
    }
    FString Output=FString::FromInt(Serial)+TEXT("\n");
    auto String=[&](const TCHAR* Label,FString Value){
        Value.ReplaceInline(TEXT("\t"),TEXT(" "));Value.ReplaceInline(TEXT("\n"),TEXT(" "));
        Output+=Label;Output+=TEXT("\t");Output+=Value;Output+=TEXT("\n");
    };
    auto Scalar=[&](const TCHAR* Label,double Value){String(Label,FString::Printf(TEXT("%.5f"),Value));};
    auto Vector=[&](const TCHAR* Label,const FVector& V){String(Label,FString::Printf(TEXT("%.3f %.3f %.3f"),V.X,V.Y,V.Z));};
    auto Array=[&](const TCHAR* Label,const auto& V){
        FString Line;for(auto Value:V)Line+=FString::FromInt(Value)+TEXT(" ");
        String(Label,Line);
    };
    Scalar(TEXT("nav"),Pilot.State);Scalar(TEXT("travelled"),Pilot.Walked);Scalar(TEXT("longest"),Pilot.PeakStep);Scalar(TEXT("paths"),Pilot.RouteCount);
    if(const auto* Skin=R->FindComponentByClass<UCityRig>()){
        Scalar(TEXT("bay_shell"),Skin->WearingWorkshopShell());
        Scalar(TEXT("shell_height"),Skin->HelmetHeight());
        if(D.Id==4){
            const auto O=Skin->ShellCeiling();
            Scalar(TEXT("surface_top"),O.X);Scalar(TEXT("box_top"),O.Y);Scalar(TEXT("shell_vertices"),O.Z);
            if(auto* PilotFriend=Crew(true))if(const auto* SkinFriend=PilotFriend->FindComponentByClass<UCityRig>()){
                const auto O2=SkinFriend->ShellCeiling();
                Scalar(TEXT("other_top"),O2.X);Scalar(TEXT("other_box"),O2.Y);Scalar(TEXT("other_vertices"),O2.Z);
            }
        }
    }
    if(Host&&!Record&&!Clip&&!Convoy&&D.Id>1){
        for(const APlayerState* Who:PlayerArray)if(Who&&Who!=PS&&Who->GetPawn()){
            const int32 Num=Who->GetPlayerId();
            const FVector Here=B.Local(Who->GetPawn()->GetActorLocation());
            Scalar(*FString::Printf(TEXT("auth_x%d"),Num),Here.X);
            Scalar(*FString::Printf(TEXT("auth_y%d"),Num),Here.Y);
            Scalar(*FString::Printf(TEXT("auth_key%d"),Num),Nearest(Who->GetPawn()));
        }
    }
    Scalar(TEXT("step_height"),R->GetCharacterMovement()->MaxStepHeight);
    Scalar(TEXT("ground"),R->GetCharacterMovement()->IsMovingOnGround());Scalar(TEXT("crouch"),R->bIsCrouched);
    Scalar(TEXT("id"),D.Id);Scalar(TEXT("epoch"),D.Epoch);Scalar(TEXT("stage"),D.Stage);Scalar(TEXT("stock"),D.Stock);
    Scalar(TEXT("tool"),D.Tool);Scalar(TEXT("item"),D.Item);Scalar(TEXT("seed"),D.Seed);Scalar(TEXT("won"),D.Won);
    Scalar(TEXT("reward"),D.Reward);Scalar(TEXT("score"),D.Score);Scalar(TEXT("owner"),D.Owner);Scalar(TEXT("partner"),D.Partner);Scalar(TEXT("third"),D.Third);
    Scalar(TEXT("consents"),D.Consents);Scalar(TEXT("until"),D.Until);Scalar(TEXT("next"),D.Next);Scalar(TEXT("expired"),D.Expired);
    Vector(TEXT("rig"),D.Rig);Array(TEXT("marks"),D.Marks);Array(TEXT("holders"),D.Holders);Scalar(TEXT("speed"),D.Speed);
    int FlowCount=0;for(const auto& Spray:D.Streams)if(Spray.End>GetServerWorldTimeSeconds())++FlowCount;
    Scalar(TEXT("streams"),FlowCount);Scalar(TEXT("repeat"),C->ToolEpoch==D.Epoch);
    Scalar(TEXT("turn"),D.Turn);Scalar(TEXT("player_id"),PS->GetPlayerId());Scalar(TEXT("ready"),PS->Ready);Scalar(TEXT("participates"),PS->Participates);
    if(FPlatformMisc::GetEnvironmentVariable(TEXT("CITY_RECONNECT_TEST"))==TEXT("1")){
        int32 Shadows=0,Viewers=0;
        for(APlayerState* User:PlayerArray)if(const auto* Person=Cast<ACoopPlayerState>(User);Person&&!Person->Participates&&Phase){
            if(auto* Body0=Person->GetPawn()){
                ++Viewers;
                if(!Body0->IsHidden()||Body0->GetActorEnableCollision())++Shadows;
            }
        }
        Scalar(TEXT("following"),C->Following);Scalar(TEXT("seen_robot"),C->SeenRobot);
        Scalar(TEXT("shadows"),Shadows);Scalar(TEXT("viewers"),Viewers);
        Scalar(TEXT("hidden"),R->IsHidden());Scalar(TEXT("body_collision"),R->GetActorEnableCollision());
        Scalar(TEXT("watching"),C->GetViewTarget()&&C->GetViewTarget()->IsA<ACameraActor>());
        Scalar(TEXT("return_camera"),C->GetViewTarget()==R);
    }
    if(FPlatformMisc::GetEnvironmentVariable(TEXT("CITY_CASES"))==TEXT("BENCH")||
       FPlatformMisc::GetEnvironmentVariable(TEXT("CITY_SEAT_STUDY"))==TEXT("1")){
        int Occupants=0,Waves=0;
        for(const APlayerState* SeatUser:PlayerArray){
            const auto* Actor=SeatUser?Cast<ACoopCharacter>(SeatUser->GetPawn()):nullptr;
            if(Actor&&Actor->AtBench()){
                ++Occupants;
                if(auto* Rig=Actor->FindComponentByClass<UCityRig>())Waves+=Rig->PropName==TEXT("Wave");
            }
        }
        FStreetRest Next;
        Scalar(TEXT("bench_occupants"),Occupants);Scalar(TEXT("bench_here"),R->AtBench());
        Scalar(TEXT("bench_available"),BenchNear(R->GetActorLocation(),Next));
        Scalar(TEXT("bench_trace"),CityBenches.Num());Scalar(TEXT("bench_wave"),Waves);
        Scalar(TEXT("bench_solid"),R->GetActorEnableCollision());
        Scalar(TEXT("bench_yaw"),R->GetActorRotation().Yaw);
        Vector(TEXT("bench_slot"),R->Rest.World);
        if(auto* Rig=R->FindComponentByClass<UCityRig>()){
            Scalar(TEXT("bench_prop"),Rig->Seat);Scalar(TEXT("bench_grip"),Rig->HandError);Scalar(TEXT("bench_pedal"),Rig->PedalError);
            Vector(TEXT("bench_hip"),Rig->GetSocketLocation(TEXT("pelvis")));
            Vector(TEXT("bench_hand"),Rig->GetSocketLocation(TEXT("hand_r")));
            Scalar(TEXT("bench_footl"),Rig->SoleReport(false).Y);Scalar(TEXT("bench_footr"),Rig->SoleReport(true).Y);
        }
    }
    if(InTown()&&FPlatformMisc::GetEnvironmentVariable(TEXT("CITY_CASES"))==TEXT("HELLO")){
        Scalar(TEXT("helloCount"),Greetings.Num());
        if(auto* Walker=Strollers.Find(4);Walker&&Walker->Body.IsValid()&&Walker->Suit.IsValid()){
            const auto Loc=Walker->Body->GetComponentLocation();
            Scalar(TEXT("walkerX"),Loc.X);Scalar(TEXT("walkerY"),Loc.Y);
            Scalar(TEXT("walkerWalk"),Walker->InMotion);Scalar(TEXT("walkerMix"),Walker->Suit->RightMix);
            Scalar(TEXT("walkerReach"),Walker->Suit->HandError);
            Scalar(TEXT("walkerHand"),Walker->Suit->GetSocketLocation(TEXT("hand_r")).Z-Loc.Z);
            Scalar(TEXT("walkerYaw"),Walker->Face);
            Scalar(TEXT("walkerYield"),Walker->YieldSide);
        }
        if(auto* Suit=R->FindComponentByClass<UCityRig>()){
            Scalar(TEXT("waving"),Suit->RightMix);
            Scalar(TEXT("signalHand"),Suit->GetSocketLocation(TEXT("hand_r")).Z-R->GetActorLocation().Z);
        }
        if(Greetings.Num()){
            Scalar(TEXT("waveUser"),Greetings.Last().Player);
            Scalar(TEXT("waveWalk"),Greetings.Last().Walk);
            Scalar(TEXT("waveStart"),Greetings.Last().Start);
        }
    }
    if(D.Id==39){
        const auto& Walk=R->GetCharacterMovement()->CurrentFloor;
        Scalar(TEXT("digGrounded"),Walk.IsWalkableFloor());
        Scalar(TEXT("digFloor"),Walk.HitResult.GetComponent()&&Walk.HitResult.GetComponent()->ComponentHasTag("DigSurface"));
        const int Trial=D.Holders.IndexOfByKey(PS->GetPlayerId());
        if(Trial>=0)if(auto* Cart=Fixtures.FindRef(FName(TEXT("Cart"),Trial+1))){
            const auto Wheel=Cart->GetComponentTransform().TransformPosition({62.6,0,23.9});
            FHitResult Hit;
            if(GetWorld()->LineTraceSingleByChannel(Hit,Wheel+FVector(0.,0.,157.),Wheel-FVector(0.,0.,204.),ECC_WorldStatic,FCollisionQueryParams(SCENE_QUERY_STAT(QuarryWatch),false,R))){
                const bool Dig=Hit.GetComponent()&&Hit.GetComponent()->ComponentHasTag("DigSurface");
                const double Height=Dig?Hit.ImpactPoint.Z+1.6:B.World({0.,0.,4.63}).Z;
                Scalar(TEXT("digWheelRest"),Wheel.Z-Height-24.86*Cart->GetComponentScale().Z);
                Scalar(TEXT("digWheelBed"),Dig);
            }
        }
    }
    Scalar(TEXT("merit"),PS->Merit);Scalar(TEXT("helmet"),PS->CityHelmet);Scalar(TEXT("preset"),PS->Preset);Scalar(TEXT("improvements"),Improvements);Scalar(TEXT("earnings"),Earnings);
    Scalar(TEXT("journal"),JournalState);Scalar(TEXT("showcase"),Showcase);Scalar(TEXT("best"),BestCargo);
    Scalar(TEXT("paint"),Fleet.Num()&&Fleet[0]?Fleet[0]->LastShow:-1);
    auto* Lamps=Fixtures.FindRef("NestLamps");
    auto* Trophy=Fixtures.FindRef("HarbourCup");
    int VisibleBulbs=0;
    if(Lamps&&Lamps->IsVisible())for(const auto& Part:Lamps->GetAttachChildren())VisibleBulbs+=Part&&Part->IsVisible();
    Scalar(TEXT("base_lights"),VisibleBulbs);Scalar(TEXT("city_prize"),Trophy&&Trophy->IsVisible());
    if(D.Id==1&&FPlatformMisc::GetEnvironmentVariable(TEXT("CITY_CASES"))==TEXT("CHART")){
        auto Lit=[&](FName Key){auto* Piece=Fixtures.FindRef(Key);return Piece&&Piece->IsVisible();};
        int32 ReadyPads=0,ReadyTags=0,On=0;
        for(int j=0;j<4;j++)ReadyPads+=Lit(FName("PadStatus",2*j+2));
        for(int j=0;j<10;j++)ReadyTags+=Lit(FName("BoothStatus",3*j+3));
        for(int j=1;j<=46;j++)On+=Lit(FName("ProgressPin",j));
        Scalar(TEXT("chart"),Chartroom::Close(R->GetActorLocation()));
        Scalar(TEXT("pads"),ReadyPads);Scalar(TEXT("tags"),ReadyTags);Scalar(TEXT("pins"),On);
        const int Aim=FMath::Clamp(C->MapOpen?C->Cursor:Target,1,46);
        if(auto* Marker=Fixtures.FindRef("DestinationPin")){
            Scalar(TEXT("pin_gap"),FVector::Dist2D(Marker->GetComponentLocation(),Chartroom::Mark(Library->Bays[Aim-1].Entry)));
        }
    }
    Scalar(TEXT("player_count"),PlayerCount);Scalar(TEXT("ready_count"),ReadyCount);Scalar(TEXT("phase"),Phase);Scalar(TEXT("participants"),ParticipantCount);
    Scalar(TEXT("hold_end"),HoldEnd);Scalar(TEXT("panel_a"),PanelAActive);Scalar(TEXT("panel_b"),PanelBActive);
    Scalar(TEXT("streams_live"),C->StreamsLive);Scalar(TEXT("streams_peak"),C->StreamsPeak);
    Scalar(TEXT("streams_played"),C->StreamsPlayed);Scalar(TEXT("streams_muted"),C->StreamsMuted);
#if WITH_EDITOR
    if(D.Id>=13&&D.Id<=15){
        Scalar(TEXT("test_sent"),C->TestSent);Scalar(TEXT("test_rx"),C->TestReceived);Scalar(TEXT("test_peak"),C->TestPeak);
        Scalar(TEXT("test_ratio"),C->TestRatio);Scalar(TEXT("test_gates"),C->TestSignals);
    }
#endif
    Scalar(TEXT("probe_old"),C->ProbeOld);Scalar(TEXT("probe_drops"),C->ProbeDrops);
    Scalar(TEXT("muted"),C->Muted);Scalar(TEXT("speaking"),C->Speaking);Scalar(TEXT("handset"),C->RadioOn);
    int32 PathCount=0;TSet<const USoundWaveProcedural*> Channels;
    for(const auto& Pair:C->Feeds){
        if(Pair.Value.Audio)Channels.Add(Pair.Value.Audio.Get());
        if(Pair.Value.IsTest)++PathCount;
    }
    Scalar(TEXT("paths"),PathCount);Scalar(TEXT("waves"),Channels.Num());
    int32 TestsVisible=0,SpeechVisible=0;
    auto CountBadge=[&](const FCityVoiceFeed& Feed){
        if(auto* Badge=Feed.Badge.Get();Badge&&Badge->IsRegistered()&&Badge->GetStaticMesh()&&Badge->IsVisible()){
            const FName Asset=Badge->GetStaticMesh()->GetFName();
            if(Asset==TEXT("SM_ToneLab"))++TestsVisible;
            if(Asset==TEXT("SM_ToneLive"))++SpeechVisible;
        }
    };
    for(const auto& Pair:C->Feeds)CountBadge(Pair.Value);
    Scalar(TEXT("tone_in"),TestsVisible);
    CountBadge(C->Outgoing);
    Scalar(TEXT("tone_all"),TestsVisible);Scalar(TEXT("tone_voice"),SpeechVisible);
    Scalar(TEXT("probe_count"),C->ProbeCount);Scalar(TEXT("probe_muted"),C->ProbeMuted);Scalar(TEXT("probe_gain"),C->ProbeGain);
    Scalar(TEXT("clock"),GetServerWorldTimeSeconds());Scalar(TEXT("motion"),R->MotionState);Scalar(TEXT("nearest"),Nearest(R));
    Scalar(TEXT("carrier"),Carrier?Carrier->GetPlayerId():-1);Scalar(TEXT("menu"),C->MapOpen);Scalar(TEXT("map_focus"),C->Cursor);Scalar(TEXT("look"),C->DriverCamera);
    Scalar(TEXT("flags_white"),StreetFlagTotals[0]);Scalar(TEXT("flags_amber"),StreetFlagTotals[1]);Scalar(TEXT("flags_green"),StreetFlagTotals[2]);
    Scalar(TEXT("flags_goal"),MarkedGoal);
    Scalar(TEXT("dial_white"),MeridianTotals[0]);Scalar(TEXT("dial_amber"),MeridianTotals[1]);Scalar(TEXT("dial_green"),MeridianTotals[2]);
    if(C&&C->GetPawn())Scalar(TEXT("dial_read"),Meridian::Read(C->GetPawn()->GetActorLocation()));
    if(D.Id==11){
        int Lit=0,Total=0;
        for(int j=1;j<=10;++j)if(auto* Dot=Fixtures.FindRef(FName("TowMeter",j))){
            ++Total;Lit+=Dot->IsVisible();
        }
        Scalar(TEXT("ray_parts"),Total);Scalar(TEXT("ray_lit"),Lit);
        Scalar(TEXT("ray_console"),D.OnTug(PS->GetPlayerId()));
        Scalar(TEXT("ray_beam"),LightBeam&&LightBeam->IsVisible());
        if(auto* Hands=R->FindComponentByClass<UCityRig>()){
            Scalar(TEXT("ray_hands"),FMath::Min(Hands->LeftMix,Hands->RightMix));
            Scalar(TEXT("ray_reach"),Hands->HandError);
        }
    }
    if(D.Id==16){
        int Pairs=0,Front=0,Back=0;
        for(int j=1;j<=12;++j){
            const auto* FrontSlice=Fixtures.FindRef(FName("ClockGlass",j));
            const auto* BackSlice=Fixtures.FindRef(FName("ClockGlass",j+12));
            if(FrontSlice&&BackSlice)++Pairs;
            if(FrontSlice&&FrontSlice->IsVisible())++Front;
            if(BackSlice&&BackSlice->IsVisible())++Back;
        }
        Scalar(TEXT("sectors"),Front);Scalar(TEXT("reverse_sectors"),Back);Scalar(TEXT("sector_pairs"),Pairs);
    }
    String(TEXT("private_note"),C->PrivateNote);String(TEXT("notice"),D.Notice);String(TEXT("completed"),LexToString(Completed));
    Scalar(TEXT("beacon"),Beacon.Visit);Scalar(TEXT("bearing"),Beacon.Bearing());
    Scalar(TEXT("watch"),Beacon.Step);Scalar(TEXT("lo"),Beacon.Lower);Scalar(TEXT("hi"),Beacon.Upper);
    Scalar(TEXT("flare"),Beacon.Flash);Scalar(TEXT("sync"),Beacon.Sync);Scalar(TEXT("lamp"),Beacon.Paid);
    Scalar(TEXT("pad"),FHarbourWatch::StationAt(R->GetActorLocation()));
    Scalar(TEXT("gallery"),VisitGallery);
    if(FPlatformMisc::GetEnvironmentVariable(TEXT("CITY_FREIGHT_STUDY"))==TEXT("1")||
        FPlatformMisc::GetEnvironmentVariable(TEXT("CITY_CASES"))==TEXT("FREIGHT")){
        const int Slot=PortRole(PS->GetPlayerId());
        Scalar(TEXT("quay_goal"),VisitPort);Scalar(TEXT("quay_station"),FPortLift::Station(R->GetActorLocation()));
        Scalar(TEXT("quay_role"),Slot);Scalar(TEXT("quay_view"),C->PortViewSlot);
        Scalar(TEXT("quay_camera"),C->PortCamera.IsValid()&&C->GetViewTarget()==C->PortCamera.Get());
        Scalar(TEXT("quay_parts"),DockParts.Num());
        for(int j=0;j<2;++j){
            const auto& Crane=Lift(j);
            auto Field=[&](const TCHAR* Name,double Value){Scalar(*FString::Printf(TEXT("quay_%d_%s"),j,Name),Value);};
            Field(TEXT("count"),Crane.Loaded);Field(TEXT("dispatch"),Crane.Dispatch);
            Field(TEXT("x"),Crane.Crate.X);Field(TEXT("y"),Crane.Crate.Y);
            const FVector TargetPos=FPortLift::Goal(j,Crane.Loaded);
            Field(TEXT("u"),TargetPos.X);Field(TEXT("v"),TargetPos.Y);
            Field(TEXT("slide"),Crane.Slide);Field(TEXT("reach"),Crane.Reach);
            Field(TEXT("down"),Crane.Down);Field(TEXT("hold"),Crane.Still);
            Field(TEXT("loaded"),Crane.Finished());Field(TEXT("session"),Crane.Control);
            Field(TEXT("pickup"),Crane.Collecting(GetServerWorldTimeSeconds()));
            Field(TEXT("tiltX"),Crane.TiltX);Field(TEXT("tiltY"),Crane.TiltY);
            Field(TEXT("land"),Crane.Land);
            if(DockParts.Num()==30){
                int Boxes=0,Glow=0;
                for(int I=0;I<3;++I){
                    auto* BoxPart=DockParts[j*15+I].Get();
                    Boxes+=BoxPart->GetStaticMesh()!=nullptr&&BoxPart->IsVisible();
                    Glow+=DockParts[j*15+3+I]->IsVisible();
                }
                Field(TEXT("boxes"),Boxes);Field(TEXT("frames"),Glow);
                Field(TEXT("z"),DockParts[j*15+FMath::Min(Crane.Loaded,2)]->GetComponentLocation().Z);
            }
        }
        if(auto* Rig=R->FindComponentByClass<UCityRig>()){
            Scalar(TEXT("quay_pose"),FMath::Min(Rig->LeftMix,Rig->RightMix));Scalar(TEXT("quay_limit"),Rig->HandError);
            if(Slot>=0){
                for(int Side:{-1,1}){
                    const auto Grip=Lift(Slot/2).Grip(Slot,Side);
                    const auto Hand=Rig->GetSocketLocation(Side>0?TEXT("hand_r"):TEXT("hand_l"))+R->GetActorRotation().RotateVector(FVector(6.,-2.*Side,-2.));
                    Scalar(Side<0?TEXT("quay_left"):TEXT("quay_right"),FVector::Dist(Grip,Hand));
                }
            }
        }
    }
    Scalar(TEXT("cabinet"),TimeGallery::Sample(R->GetActorLocation()));
    int32 WonCases=0;
    if(D.Id==1&&InTown())for(int N=1;N<=46;N++){
        if(auto* Case=Fixtures.FindRef(FName("Badge",N));Case&&Case->IsVisible())++WonCases;
    }
    Scalar(TEXT("awards"),WonCases);
    Scalar(TEXT("vista"),VisitTower);Scalar(TEXT("optic"),C->Lookout);
    if(Vista){
        Scalar(TEXT("vista_z"),Vista->CabinZ());Scalar(TEXT("vista_m"),Vista->Trip.Moving);
        Scalar(TEXT("vista_up"),Vista->Trip.Upper);Scalar(TEXT("vista_n"),Vista->Trip.Crew.Num());
        Scalar(TEXT("vista_cam"),ACityVista::Viewpoint(R->GetActorLocation()));
    }
    Scalar(TEXT("city"),InTown());Scalar(TEXT("goal"),Target);Scalar(TEXT("post"),Mail.Goal());Scalar(TEXT("source"),Mail.Collect);Scalar(TEXT("dest"),Mail.Deliver);
    Scalar(TEXT("keeper"),Mail.Keeper);Scalar(TEXT("passed"),Mail.Passed);Scalar(TEXT("deliveries"),Mail.Count);Scalar(TEXT("counter"),CounterNear(R->GetActorLocation(),249));
    Scalar(TEXT("parcel"),PostBox&&PostBox->IsVisible());
    Scalar(TEXT("post_receipt"),Mail.LastOffice);Scalar(TEXT("post_reward"),Mail.LastReward);
    Scalar(TEXT("post_ticket"),Mail.ReceiptEnd>GetServerWorldTimeSeconds());
    Scalar(TEXT("post_tab"),C->OrdersOpen);Scalar(TEXT("post_cursor"),C->PostCursor);Scalar(TEXT("post_from"),C->PostSender);
    Scalar(TEXT("post_total"),Library?Library->Counters.Num():0);
    Vector(TEXT("world"),R->GetActorLocation());
    auto* Ride=InCar(PS);
    Scalar(TEXT("seat"),Ride?Ride->SeatIndex(PS):-1);Scalar(TEXT("aboard"),Ride?Ride->Count():0);
    Scalar(TEXT("roof_berth"),Ride&&Ride->AtLift());
    Scalar(TEXT("roof_cycle"),Ride&&Ride->Lifting());
    Scalar(TEXT("roof_open"),Ride&&Ride->Berth.Raised);
    Vector(TEXT("roof_pos"),Ride?Ride->SunCap->GetComponentLocation():FVector::ZeroVector);
    Vector(TEXT("roof_park"),Ride?FVector(Ride->Berth.Slot):FVector::ZeroVector);
    Scalar(TEXT("roof_magnet"),Ride?Ride->MagneticHead->GetComponentLocation().Z:0.);
    Scalar(TEXT("roof_model"),Ride&&Ride->SunCap->GetStaticMesh()&&Ride->Spindle->GetStaticMesh()&&Ride->MagneticHead->GetStaticMesh()&&Ride->Pistons->GetStaticMesh());
    int ActiveBelts=0,ParkedBelts=0;
    if(Ride)for(const auto& H:Ride->Harness)if(H&&H->IsVisible()&&H->GetStaticMesh()){
        const FString AssetName=H->GetStaticMesh()->GetName();
        ActiveBelts+=AssetName.StartsWith(TEXT("SM_Harness"));
        ParkedBelts+=AssetName.StartsWith(TEXT("SM_ParkHarness"));
    }
    Scalar(TEXT("belt_busy"),ActiveBelts);Scalar(TEXT("belt_free"),ParkedBelts);
    Scalar(TEXT("loaded"),Ride&&PostBox&&PostBox->IsVisible()&&PostBox->GetAttachParent()==Ride->Carriage.Get());
    Scalar(TEXT("rear"),Ride&&Ride->ParkingActive);Scalar(TEXT("rearFrames"),Ride?Ride->ParkingFrames:0);
    Scalar(TEXT("clearance"),Ride?Ride->RearGapCm:0);
    Scalar(TEXT("crewBrake"),Ride&&Ride->Motion.CrewBrake);
    Scalar(TEXT("redLight"),Ride&&Ride->Motion.BrakeLamp);
    Scalar(TEXT("velocity"),Ride?Ride->RoadSpeed():0);Scalar(TEXT("heading"),Ride?Ride->GetActorRotation().Yaw:R->GetActorRotation().Yaw);
    Scalar(TEXT("slope"),Ride?Ride->RoadPitch:0);Scalar(TEXT("bank"),Ride?Ride->RoadRoll:0);
    Scalar(TEXT("gap"),Ride?Ride->TireGap:-1.);Scalar(TEXT("wheels"),Ride?Ride->GroundedTires:0);
    Vector(TEXT("rover"),Ride?Ride->GetActorLocation():FVector::ZeroVector);
    auto* Near=Closest(R,50000.);
    Vector(TEXT("park"),Near?Near->GetActorLocation():FVector::ZeroVector);
    Scalar(TEXT("park_angle"),Near?Near->GetActorRotation().Yaw:0.);
    if(InTown()){
        Scalar(TEXT("turns"),C->Route.Num());
        for(int idx=0;idx<C->Route.Num();++idx)Vector(*FString::Printf(TEXT("road%d"),idx),C->Route[idx]);
    }
    Vector(TEXT("pos"),B.Local(R->GetActorLocation()));Vector(TEXT("vel"),R->GetVelocity());Vector(TEXT("size"),B.Size);
    if(auto* Other=Crew(true)){
        Vector(TEXT("remote"),B.Local(Other->GetActorLocation()));
        if(auto* Member=Other->GetPlayerState<ACoopPlayerState>())Scalar(TEXT("remote_preset"),Member->Preset);
    }
    for(const auto& P:Points())if(P.Active)Vector(*FString::Printf(TEXT("p%d"),P.Key),P.P);
    Output+=TEXT("OK\n");
    auto Final=Prefix+FString::Printf(TEXT(".%d.out"),Serial),Temp=Prefix+TEXT(".part");
    FFileHelper::SaveStringToFile(Output,*Temp,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    if(!IFileManager::Get().Move(*Final,*Temp,true,true,false,true))Last.Empty();
    if(Ending){CityFrames::Flush();FPlatformMisc::RequestExit(false);}
#endif
}
