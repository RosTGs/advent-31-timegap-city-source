#include "Facility.h"
#include "CityCar.h"
#include "EffectProbe.h"
#include "CityVista.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Net/UnrealNetwork.h"
#include "Camera/CameraActor.h"
#include "UObject/ConstructorHelpers.h"

AFacilityMode::AFacilityMode(){
    GameStateClass=AFacilityState::StaticClass();
    PlayerControllerClass=AFacilityController::StaticClass();
    HUDClass=AFacilityHUD::StaticClass();
}
void AFacilityMode::BeginPlay(){AGameModeBase::BeginPlay();}
void AFacilityMode::Logout(AController* Exiting){
    if(auto* S=GetGameState<AFacilityState>())S->Disconnect(Cast<APlayerController>(Exiting));
    AGameModeBase::Logout(Exiting);
}
void AFacilityMode::StartArc(APlayerController* C){
    auto* S=GetGameState<AFacilityState>();
    if(!C || !C->IsLocalController()||!S|| !S->Library)return;
    const bool Starting=S->Phase==0;
    if(Starting){
        for(APlayerState* P:S->PlayerArray)if(auto* PS=Cast<ACoopPlayerState>(P); PS&&!PS->Ready)return;
        for(APlayerState* P:S->PlayerArray)if(auto* PS=Cast<ACoopPlayerState>(P)){PS->Participates=true;PS->ForceNetUpdate();}
        S->Phase=1;S->EnteredCity();
    }
    auto* Host=Cast<AFacilityController>(C);
    if(Host && Host->MapOpen){ Host->MapOpen=false;S->ResetBay(Host->Cursor); }
    else if(Starting)S->StartCity();
    else if(S->D.Won)S->ReturnToRoad();
}
AFacilityState::AFacilityState(){
    PrimaryActorTick.bCanEverTick=true; PrimaryActorTick.bStartWithTickEnabled=true;
    SetNetUpdateFrequency(25);
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("StageRoot")));
    // The movement base must have the same network identity across mask changes.
    LiftDeck=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LiftDeck"));
    LiftDeck->SetupAttachment(RootComponent);
    LiftDeck->SetMobility(EComponentMobility::Movable);
    LiftDeck->SetCollisionProfileName(TEXT("BlockAll"));
    LiftDeck->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    LiftDeck->SetHiddenInGame(true);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> DeckMesh(TEXT("/Engine/BasicShapes/Cube"));
    LiftDeck->SetStaticMesh(DeckMesh.Object);
    // Stable subobjects give a climbing player the same movement base on every peer.
    for(int32 J=0;J<6;J++){
        UStaticMeshComponent* Bed=CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("PlotFloor_%02d"),J));
        Bed->SetupAttachment(RootComponent);
        Bed->SetMobility(EComponentMobility::Movable);
        Bed->SetCanEverAffectNavigation(false);
        Bed->SetGenerateOverlapEvents(false);
        Bed->SetVisibility(false);Bed->SetHiddenInGame(true);Bed->SetCastShadow(false);
        Bed->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Bed->SetCollisionResponseToAllChannels(ECR_Ignore);
        Bed->SetCollisionResponseToChannel(ECC_Pawn,ECR_Block);
        Bed->SetCollisionResponseToChannel(ECC_WorldStatic,ECR_Block);
        Bed->ComponentTags.Add("DigSurface");
        PlotFloor[J]=Bed;
    }
}
void AFacilityState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps)const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AFacilityState,D);
    DOREPLIFETIME(AFacilityState,Bodies);
    DOREPLIFETIME(AFacilityState,Fleet);
    DOREPLIFETIME(AFacilityState,Greetings);
    DOREPLIFETIME(AFacilityState,Vista);
    DOREPLIFETIME(AFacilityState,VisitTower);
    DOREPLIFETIME(AFacilityState,VisitGallery);
    DOREPLIFETIME(AFacilityState,Beacon);
    DOREPLIFETIME(AFacilityState,WestLift);
    DOREPLIFETIME(AFacilityState,EastLift);
    DOREPLIFETIME(AFacilityState,VisitPort);
    DOREPLIFETIME(AFacilityState,Mail);
    DOREPLIFETIME(AFacilityState,Completed);
    DOREPLIFETIME(AFacilityState,Target);
    DOREPLIFETIME(AFacilityState,Previous);
    DOREPLIFETIME(AFacilityState,Earnings);
    DOREPLIFETIME(AFacilityState,BestCargo);
    DOREPLIFETIME(AFacilityState,Improvements);
    DOREPLIFETIME(AFacilityState,JournalState);
    DOREPLIFETIME(AFacilityState,Showcase);
}
void AFacilityState::BeginPlay(){
    Super::BeginPlay();
    SetActorHiddenInGame(false);
    Library=LoadObject<UFacilityCatalog>(nullptr,TEXT("/Game/TimeGap/City/DA_City.DA_City"));
    if(Library&&Library->Bays.Num()==46){
        if(HasAuthority()){
            FActorSpawnParameters Spawn;Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            Vista=GetWorld()->SpawnActor<ACityVista>(ACityVista::Origin(),FRotator(0,ACityVista::Azimuth,0),Spawn);
            ResetBay(1);StationCars();LoadCrew();
        }
        UE_LOG(LogTemp,Display,TEXT("ARC_CATALOG %d"),Library->Bays.Num());
    }else Library=nullptr;
}
const FFacilityBay& AFacilityState::Bay()const{
    static const FFacilityBay Empty{};
    return Library && Library->Bays.IsValidIndex(D.Id-1)?Library->Bays[D.Id-1]:Empty;
}
void AFacilityState::ResetBay(int Id){
    if(!HasAuthority()||!Library||!Library->Bays.IsValidIndex(Id-1))return;
    for(AArcBody* B:Bodies)if(IsValid(B))B->Destroy();
    Bodies.Reset();
    VisitTower=false;VisitGallery=false;ResetLifts();
    const bool Paid=Beacon.Paid;Beacon=FHarbourWatch();Beacon.Paid=Paid;
    if(Vista)Vista->ResetTrip();
    Mail.Clear();
    int Epoch=D.Epoch+1;
    D=FRunData();D.Id=Id;D.Epoch=Epoch;D.Marks.Init(0,96);D.Holders.Init(-1,24);D.Seed=FMath::RandRange(0,999);
    Secret=FMath::RandRange(0,2); Agent=-1;Accepted.Reset();Jumps.Reset();Anchors.Reset();
    HoldEnd=0;PanelAActive=PanelBActive=false; Carrier=nullptr; Objective=0;
    if(Id==1)Phase=0;
    D.Rig={820,0,0};LastSignal=DrivePulse=-10;WheelAngle=0;
    if(Id==9)D.Rig.Z=88;
    if(Id==37)D.Rig={750,750,0};
    if(Id==22||Id==23)D.Until=GetServerWorldTimeSeconds()+(Id==22?105.:54.);
    if(Id==25)D.Stock=2;
    if(Id==26&&(Improvements&1))D.Notice=TEXT("Установлен резак базы   •   +1 к выходу сырья");
    if(Id==45)D.Rig={1400,0,0};
    const auto& B=Bay(); int i=0;
    for(auto It=GetWorld()->GetPlayerControllerIterator();It;++It){
        auto* C=Cast<AFacilityController>(It->Get());
        if(!C)continue;
        auto* PS=C->GetPlayerState<ACoopPlayerState>();
        if(!PS)continue;
        if(auto* Car=InCar(PS))Car->ExitSeat(C,true);
        if(Id==1){PS->Participates=false;PS->Ready=false;PS->ForceNetUpdate();}
        if(PS->Participates&&Agent==-1)Agent=PS->GetPlayerId();
        C->Whisper(Id==27 && PS->GetPlayerId()==Agent?FString::Printf(TEXT("Личная цель   •   Сверьте метку %d"),Secret+1):FString());
        // A station reset only moves members currently playing. The lobby admits everyone again.
        if(Id!=1&&!PS->Participates)continue;
        if(auto* P=Cast<ACoopCharacter>(C->GetPawn())){
            if(P->AtBench()){
                P->Rest=FStreetRest{};P->Rest.World=B.Spawn(i);P->Rest.Heading=B.Heading;
                P->ApplyRest();
            }
            P->SetBase(static_cast<FMovementBaseInterfaceData*>(nullptr));P->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
            P->GetCharacterMovement()->SetMovementMode(MOVE_Walking);P->GetCharacterMovement()->StopMovementImmediately();
            P->ShowInteraction(ECoopMotion::Idle,0);
            P->SetActorHiddenInGame(false);P->SetActorEnableCollision(true);
            P->SetActorLocationAndRotation(B.Spawn(i++),FRotator(0,B.Heading,0),false,nullptr,ETeleportType::TeleportPhysics);
            C->SetControlRotation(FRotator(-13,B.Heading,0)); C->ClientSetRotation(FRotator(-13,B.Heading,0),true);
            P->ForceNetUpdate();
        }
    }
    for(TActorIterator<ACameraActor> It(GetWorld());It;++It){
        It->SetActorLocationAndRotation(B.World({70,-320,540}),FRotator(-22,B.Heading+16,0));
    }
    if(Id==8||Id==29||Id==30)for(int j=0;j<2;j++){
        auto* Object=GetWorld()->SpawnActor<AArcBody>(B.World({800,j?450.:-450.,155}),FRotator(0,B.Heading,0));
        if(Object){Object->Style=(Id==30?4:Id==29?2:0)+j;Object->ApplyStyle();Bodies.Add(Object);Object->ForceNetUpdate();}
    }
    UE_LOG(LogTemp,Display,TEXT("ARC_ENTER %02d epoch=%d %s"),Id,D.Epoch,*B.Code);ForceNetUpdate();
}
void AFacilityState::Disconnect(APlayerController* C){
    const auto* Member=C?C->GetPlayerState<ACoopPlayerState>():nullptr;
    if(!Member||!Member->Participates)return;
    if(auto* Car=InCar(C->PlayerState))Car->ExitSeat(Cast<AFacilityController>(C),true);
    const int DockSeat=PortRole(C->PlayerState->GetPlayerId());
    if(DockSeat>=0)ReleasePilot(DockSeat);
    if(Mail.Keeper==C->PlayerState->GetPlayerId()){Mail.Clear();ForceNetUpdate();}
    if(D.Won)return;
    int User=C->PlayerState->GetPlayerId();
    if(InTown())return;
    if((D.Id==5||D.Id==7)&&D.Stage==1&&D.Third==User&&Carrier!=C->PlayerState){
        D.Third=-1;D.Until=0;D.Notice=TEXT("Ячейка у курьера   •   выберите другого напарника");ForceNetUpdate();return;
    }
    const bool LostTask=D.Pickups.ContainsByPredicate([User](const FMaterialPickup& Pickup){return Pickup.User==User;});
    if(D.Owner==User||D.Partner==User||D.Third==User||D.Holders.Contains(User)||D.Id==40||(D.Id==27&&Agent==User)||LostTask||Carrier==C->PlayerState){
        UE_LOG(LogTemp,Display,TEXT("CITY_ROLE_LEFT room=%d member=%d restart=1"),D.Id,User);
        ResetBay(D.Id);
    }
}
void AFacilityState::Win(const FString& Text){
    if(D.Won)return;
    const uint64 Bit=uint64(1)<<(D.Id-1);
    D.Reward=(Completed&Bit)?0:100;
    if(D.Id==16&&D.Score==2)D.Reward+=25;
    if(D.Id==25)Improvements|=3;
    if(D.Id==23&&D.Score>BestCargo){
        D.Reward+=(D.Score-BestCargo)*45;BestCargo=D.Score;
    }
    Earnings+=D.Reward;
    Completed|=Bit;StoreCrew();
    D.Won=true;D.Notice=Text;D.Until=0;HoldEnd=0;Carrier=nullptr;ForceNetUpdate();
    UE_LOG(LogTemp,Display,TEXT("ARC_WIN %02d epoch=%d"),D.Id,D.Epoch);
}
bool AFacilityState::Line(APawn* Pawn,FVector P)const{
    if(!Pawn)return false;
    FCollisionQueryParams Q(SCENE_QUERY_STAT(ArcLine),false,Pawn);
    Q.AddIgnoredActor(this);
    for(AArcBody* B:Bodies)if(B)Q.AddIgnoredActor(B);
    for(APlayerState* PS:PlayerArray)if(PS&&PS->GetPawn())Q.AddIgnoredActor(PS->GetPawn());
    return !GetWorld()->LineTraceTestByChannel(Pawn->GetActorLocation()+FVector(0,0,38),Bay().World(P),ECC_Visibility,Q);
}
FVector AFacilityState::Station(int Key)const{
    if(D.ReadyForView())for(auto& P:Points())if(P.Key==Key&&P.Active)return P.P;
    return FVector(-10000,0,0);
}
ACoopPlayerState* AFacilityState::ExchangePeer(int32 Requested)const{
    APawn* From=Carrier?Carrier->GetPawn():nullptr;
    if(!From)return nullptr;
    ACoopPlayerState* Answer=nullptr;
    double Range=230.;
    for(APlayerState* Candidate:PlayerArray){
        auto* Other=Cast<ACoopPlayerState>(Candidate);
        if(!Other||!Other->Participates||Other==Carrier.Get()||!Other->GetPawn())continue;
        if(Requested>=0&&Other->GetPlayerId()!=Requested)continue;
        FVector End=Other->GetPawn()->GetActorLocation();
        double Distance=(From->GetActorLocation()-End).Size();
        auto Local=Bay().Local(End);
        if(Distance>Range||Local.X<0||Local.X>Bay().Size.X*100||FMath::Abs(Local.Y)>Bay().Size.Y*50)continue;
        if(Line(From,Local)&&Line(Other->GetPawn(),Bay().Local(From->GetActorLocation()))){Answer=Other;Range=Distance;}
    }
    return Answer;
}
int AFacilityState::Nearest(APawn* Pawn,FPoint46* Found)const{
    if(!Pawn||D.Won||D.Expired||!D.ReadyForView())return -1;
    double Min=1.e6;int Key=-1;
    FVector Pos=Bay().Local(Pawn->GetActorLocation());
    for(auto& P:Points()){
        if((D.Id==5||D.Id==7)&&D.Stage==1){
            auto* Viewer=Pawn->GetPlayerState();
            if(P.Key==5&&(!Viewer||D.Third!=Viewer->GetPlayerId()||D.Until<GetServerWorldTimeSeconds()))continue;
            if(P.Key==1&&Viewer!=Carrier.Get())continue;
        }
        if(D.Id==19&&Pawn->GetPlayerState()){
            const bool Carrying=D.Holders.Contains(Pawn->GetPlayerState()->GetPlayerId());
            if(Carrying&&(P.Key<3||P.Key==5))continue;
            if(P.Key==3||P.Key==4)P.Name=Carrying?TEXT("Погрузить на борт"):TEXT("Снять верхний ящик");
        }
        if(Pawn->GetPlayerState()&&!D.WorkerTarget(P.Key,Pawn->GetPlayerState()->GetPlayerId()))continue;
        if(D.Id==39&&P.Key<6&&Pawn->GetPlayerState()&&D.Holders.Contains(Pawn->GetPlayerState()->GetPlayerId()))continue;
        if(D.Id==27&&P.Key<3&&Pawn->GetPlayerState()&&((P.Key==2)!=D.Holders.Contains(Pawn->GetPlayerState()->GetPlayerId())))continue;
        if(((D.Id==28&&P.Key<3)||(D.Id==29&&P.Key<2))&&Pawn->GetPlayerState()&&D.Holders.Contains(Pawn->GetPlayerState()->GetPlayerId()))continue;
        if(D.Id==22&&P.Key!=20&&Pawn->GetPlayerState()){
            bool Loaded=D.Holders.Contains(Pawn->GetPlayerState()->GetPlayerId());
            if((P.Key==3)!=Loaded)continue;
        }
        if((D.Id==35||D.Id==38)&&P.Key<14&&Pawn->GetPlayerState()&&(P.Key>=12)!=D.Holders.Contains(Pawn->GetPlayerState()->GetPlayerId()))continue;
        double Dist=(Pos-P.P).Size();
        if(!P.Active||Dist>P.Range||Dist>=Min||!Line(Pawn,P.P))continue;
        Key=P.Key;Min=Dist;if(Found)*Found=P;
    }
    return Key;
}
void AFacilityState::Act(AFacilityController* C,int Key,int Cmd){
    if(!HasAuthority()||!C||!C->GetPawn()||!Library||Phase!=1||D.Won||D.Expired)return;
    auto* PS=C->GetPlayerState<ACoopPlayerState>();if(!PS||!PS->Participates)return;
    auto* Robot=Cast<ACoopCharacter>(C->GetPawn());if(!Robot)return;
    const int User=PS->GetPlayerId(),Id=D.Id;double Now=GetServerWorldTimeSeconds();
    if(Cmd==1){
        if(Id==6||Id==7){
            if(User==D.Owner||User==D.Partner){
                if(User==D.Owner)D.Owner=-1;else D.Partner=-1;
                HoldEnd=0;Robot->ShowInteraction(ECoopMotion::Idle,0);Anchors.Remove(User);
            }
        }
        return;
    }
    if(Cmd==0 && (Key<0||Key!=Nearest(Robot)))return;
    auto P=Bay().Local(Robot->GetActorLocation());
    if(P.X<0||P.X>Bay().Size.X*100||FMath::Abs(P.Y)>Bay().Size.Y*50)return;
    if(Id>7){Work(C,Key,Cmd);ForceNetUpdate();return;}
    if((Id==5||Id==7)&&D.Stage==1&&Cmd==3&&PS==Carrier.Get()){
        if(D.Third>=0){D.Third=-1;D.Until=0;D.Notice=TEXT("Ячейка остаётся у курьера");}
        else if(auto* Recipient=ExchangePeer()){
            D.Third=Recipient->GetPlayerId();D.Until=Now+5.;
            D.Notice=TEXT("Передача   •   напарник принимает ячейку клавишей E");
        }else D.Notice=TEXT("Для передачи встаньте рядом   •   до 2,3 м");
        ForceNetUpdate();return;
    }
    if(Cmd!=0)return;
    if((Id==5||Id==7)&&D.Stage==0&&Key==0){
        D.Rig={710,-225,92};D.Next=Now+.49;
        D.Stage=1;Carrier=PS;Robot->ShowInteraction(ECoopMotion::Pickup,Now+.74);D.Notice=TEXT("Ячейка закреплена  •  Следуйте к гнезду");
    }else if((Id==5||Id==7)&&D.Stage==1&&Key==5&&D.Third==User&&Now<=D.Until&&ExchangePeer(User)==PS){
        auto* Giver=Cast<ACoopCharacter>(Carrier->GetPawn());if(!Giver)return;
        D.Rig=Bay().Local(Giver->GetActorTransform().TransformPosition(FVector(39,0,7)));
        D.Next=Now+.49;D.Until=0.;D.Third=-1;++D.Tool;
        Giver->ShowInteraction(ECoopMotion::Deposit,Now+.57);
        Carrier=PS;Robot->ShowInteraction(ECoopMotion::Pickup,Now+.64);
        D.Notice=TEXT("Ячейка передана   •   отнесите её к гнезду");
    }else if((Id==5||Id==7)&&D.Stage==1&&Key==1&&Carrier==PS){
        D.Rig=Bay().Local(Robot->GetActorTransform().TransformPosition(FVector(39,0,7)));
        D.Next=Now+.49;D.Until=0.;D.Third=-1;
        D.Stage=2;Carrier=nullptr;Robot->ShowInteraction(ECoopMotion::Deposit,Now+.6);
        D.Notice=TEXT("Питание подано  •  Займите панели");
        if(Id==5)Win();
    }else if((Id==6||Id==7)&&(Key==2||Key==3)&&D.Stage==(Id==6?0:2)){
        int& Slot=Key==2?D.Owner:D.Partner;
        if(Slot!=-1||User==D.Owner||User==D.Partner)return;
        Slot=User;Anchors.Add(User,P);
        Robot->ShowInteraction(ECoopMotion::PanelHold,Now+.32);
    }else if((Id==6||Id==7)&&Key==4&&D.Stage==3&&P.X>Bay().Size.X*100-530){
        Robot->ShowInteraction(ECoopMotion::Exit,Now+.54);Win();
    }
    ForceNetUpdate();
}
void AFacilityState::Tick(float Dt){
    Super::Tick(Dt);
    if(!Library||!D.ReadyForView())return;
    if(HasAuthority()){
        int n=0,r=0,p=0;
        for(APlayerState* A:PlayerArray)if(auto* PS=Cast<ACoopPlayerState>(A)){++n;r+=PS->Ready;p+=PS->Participates;}
        TravelGuard();
        if(InTown()){BeaconStep();PortStep(Dt);}
        if(auto* Game=GetGameInstance<UCoopGameInstance>())Game->UpdateLocalListing(n);
        ReadyCount=r;PlayerCount=n;ParticipantCount=p;
        if(Phase==1&&!D.Won&&!D.Expired)Step(FMath::Min(Dt,.12f));
    }
#if WITH_EDITOR && !UE_BUILD_SHIPPING
    FCityEffectProbe Probe(*this);
#endif
    Render();
    AnimateProps(Dt);
#if WITH_EDITOR && !UE_BUILD_SHIPPING
    Probe.Finish(*this);
#endif
    LightCity();
    PopulateWalks();
    UpdateWaySigns();
    PostalView();
    BeaconView();PortView(Dt);
#if !UE_BUILD_SHIPPING
    Scenario(Dt);
    CityQA(Dt);
    DriveQA(Dt);
    WalkQA(Dt);
    FilmQA(Dt);
    CooperativeQA(Dt);
#endif
}
void AFacilityState::Step(float Dt){
    const int Id=D.Id;double Now=GetServerWorldTimeSeconds();
    if(Id>7){Work(nullptr,-1,-1);return;}
    if((Id==5||Id==7)&&D.Third>=0&&D.Stage==1&&(Now>D.Until||!ExchangePeer(D.Third))){
        D.Third=-1;D.Until=0;D.Notice=TEXT("Передача завершена   •   ячейка у прежнего курьера");ForceNetUpdate();
    }
    for(APlayerState* A:PlayerArray){
        auto* PS=Cast<ACoopPlayerState>(A);
        auto* R=PS?Cast<ACoopCharacter>(PS->GetPawn()):nullptr;
        if(!PS||!PS->Participates||!R)continue;
        const int User=PS->GetPlayerId();
        auto P=Bay().Local(R->GetActorLocation());
        double Speed=R->GetVelocity().Size2D();
        bool Ground=R->GetCharacterMovement()->IsMovingOnGround();
        if(Id==2&&D.Stage<4){
            auto G=Points()[D.Stage].P;
            if((G-P).Size2D()<134 && Ground && (D.Stage==0?(Speed>40&&Speed<330):Speed>360)){
                ++D.Stage;if(D.Stage==4)Win();
            }
        }
        if(Id==3&&D.Stage<3){
            double X=850+650*D.Stage;
            if(!Ground&&P.X<X&&P.X>X-430&&P.Z>136&&FMath::Abs(P.Y)<365)Jumps.Add(User,X);
            if(Ground&&Jumps.FindRef(User)==X){
                if(P.X>X+40&&P.X<X+478&&P.Z<112&&FMath::Abs(P.Y)<365){++D.Stage;if(D.Stage==3)Win();}
                Jumps.Remove(User);
            }
        }
        if(Id==4){
            if(FMath::Abs(P.Y)<149&&R->bIsCrouched&&Ground){
                if(P.X>640&&P.X<760&&D.Stage==0){D.Owner=User;D.Stage=1;}
                if(D.Owner==User&&P.X>1160&&P.X<1290&&D.Stage==1)D.Stage=2;
            }
            if(D.Owner==User&&P.X>1350&&P.X<1720&&!R->bIsCrouched&&D.Stage==2)Win();
        }
        if((Id==6||Id==7)&&(D.Owner==User||D.Partner==User)){
            if((P-Anchors.FindRef(User)).Size()>16||Speed>25||Nearest(R)!=(D.Owner==User?2:3)){
                Act(Cast<AFacilityController>(R->GetController()),-1,1);
                D.Notice=TEXT("Отсчёт сброшен  •  Стойте у панели");
            }else R->ShowInteraction(ECoopMotion::PanelHold,Now+.3);
        }
    }
    if(Id==6||Id==7){
        PanelAActive=D.Owner!=-1;PanelBActive=D.Partner!=-1;
        if((PanelAActive&&PanelBActive)||(Id==7&&ParticipantCount==1&&(PanelAActive||PanelBActive))){
            if(HoldEnd==0)HoldEnd=Now+2.;
            else if(Now>=HoldEnd){
                D.Stage=3;D.DoorTime=Now;D.Owner=D.Partner=-1;HoldEnd=0;PanelAActive=PanelBActive=false;
                D.Notice=TEXT("Шлюз открыт  •  Выход за дверью");
            }
        }else HoldEnd=0;
    }
}
