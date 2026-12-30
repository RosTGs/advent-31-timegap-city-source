#include "Facility.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/CharacterMovementComponent.h"

using V=FVector;

// Survey coordinates in centimetres. Two consoles share a local basis aligned to the quay.
V FPortLift::Origin(int Dock){
    return Dock?V(-17845.897,55446.883,0.):V(-34366.575,53006.143,0.);
}
V FPortLift::Point(int Dock,double X,double Y,double Z){
    return Origin(Dock)+FRotator(0.,Heading,0.).RotateVector(V(X,Y,Z));
}
V FPortLift::Pad(int Slot){
    return Point(Slot/2,Slot%2?-380.:380.,513.8,108.);
}
int FPortLift::Station(V Pos){
    if(Pos.Z<58.||Pos.Z>163.)return -1;
    for(int N=0;N<2;++N){
        const V Delta=Pos-Origin(N);
        if(Delta.SizeSquared2D()>FMath::Square(874.))continue;
        const V P=FRotator(0.,Heading,0.).UnrotateVector(Delta);
        if(P.Y<317.||P.Y>563.)continue;
        if(V::DistSquared2D(P,V(P.X<0.?-380.:380.,484.6,0.))<=FMath::Square(163.))return N*2+(P.X<0.?1:0);
    }
    return -1;
}
FCityAddress FPortLift::Address(int Dock){
    FCityAddress A;A.Number=50+Dock;A.Heading=static_cast<float>(Heading+90.);
    A.Label=Dock?TEXT("Восточный причал"):TEXT("Западный причал");
    A.Counter=Origin(Dock);A.Stand=Point(Dock,0.,213.6,16.);
    if(!Dock){
        A.Stop=353;A.Other=65;A.Road=V(-36512.306,43617.694,0.);
        A.Trail={A.Road,V(-36300.,45500.,0.),V(-36500.,49200.,0.),A.Stand};
    }else{
        A.Stop=305;A.Other=62;A.Road=V(-19715.017,47450.507,0.);
        A.Trail={A.Road,V(-19500.,54000.,0.),A.Stand};
    }
    return A;
}
V FPortLift::Goal(int Dock,int Step){
    const V Spots[]={V(-1030.,472.,0.),V(1030.,-487.,0.),V(0.,338.,0.)};
    const V Spot=Spots[FMath::Clamp(Step,0,2)];
    return Dock?V(-Spot.X,Spot.Y,0.):Spot;
}
V FPortLift::Start(int Dock,int Step){
    const V From[]={V(1100.,-706.,0.),V(-205.,659.,0.),V(-1265.,-620.,0.)};
    V Spot=From[FMath::Clamp(Step,0,2)];
    if(Dock)Spot.X=-Spot.X;
    return Spot;
}
int32 AFacilityState::PortRole(int32 User)const{
    if(User<0||!InTown())return -1;
    for(int N=0;N<4;++N)if(Lift(N/2).Occupant(N%2)==User)return N;
    return -1;
}
void AFacilityState::ResetLifts(){
    VisitPort=-1;
    for(int N=0;N<2;++N){
        auto& L=Lift(N);
        L=FPortLift{};
        L.Crate=FPortLift::Start(N,0);
        Stick[N*2]=Stick[N*2+1]=FPortStick{};
    }
}
void AFacilityState::ReleasePilot(int Slot){
    if(!HasAuthority()||Slot<0||Slot>=4)return;
    auto& L=Lift(Slot/2);
    int32& Player=Slot%2?L.Reach:L.Slide;
    if(Player<0)return;
    for(auto& Person:PlayerArray)if(Person&&Person->GetPlayerId()==Player){
        if(auto* Robot=Cast<ACoopCharacter>(Person->GetPawn()))Robot->ShowInteraction(ECoopMotion::Idle,0.);
    }
    Player=-1;
    L.Still=0.;L.Down=0.;L.TiltX=L.TiltY=0.f;
    Stick[Slot]=Stick[Slot^1]=FPortStick{};
    ++L.Control;
    ForceNetUpdate();
}
bool AFacilityState::PortUse(AFacilityController* C,int Op){
    if(!HasAuthority()||!InTown()||!C||!C->PlayerState)return false;
    const int32 User=C->PlayerState->GetPlayerId(),Slot=PortRole(User);
    if(Slot>=0){
        auto& L=Lift(Slot/2);
        if(Op==0||Op==5){ReleasePilot(Slot);return true;}
        if(Op==10&&L.Finished()){
            const int N=Slot/2;
            ++L.Control;++L.Dispatch;
            L.Loaded=0;L.Still=L.Down=L.Land=0.;
            L.Crate=FPortLift::Start(N,0);
            Stick[N*2]=Stick[N*2+1]=FPortStick{};
            ForceNetUpdate();return true;
        }
        return Op!=1&&Op!=6&&Op!=7&&Op!=8&&Op!=12;
    }
    if(Op!=0||User<0)return false;
    auto* R=Cast<ACoopCharacter>(C->GetPawn());
    auto* PS=C->GetPlayerState<ACoopPlayerState>();
    if(!R||!PS||!PS->Participates||R->AtBench()||InCar(PS))return false;
    const int K=FPortLift::Station(R->GetActorLocation());
    if(K<0)return false;
    auto& L=Lift(K/2);
    if(L.Occupant(K%2)>=0||!R->GetCharacterMovement()->IsMovingOnGround()||R->bIsCrouched||Mail.Keeper==User)return true;
    const V P=FPortLift::Pad(K);
    FCollisionQueryParams Params(SCENE_QUERY_STAT(QuayControl),false,R);
    if(GetWorld()->OverlapBlockingTestByChannel(P,FQuat::Identity,ECC_Pawn,FCollisionShape::MakeCapsule(36.f,87.f),Params))return true;
    R->GetCharacterMovement()->StopMovementImmediately();
    if(!R->SetActorLocationAndRotation(P,FRotator(0.,FPortLift::Heading+90.,0.),false,nullptr,ETeleportType::TeleportPhysics))return true;
    R->ForceNetUpdate();
    (K%2?L.Reach:L.Slide)=User;
    ++L.Control;
    Stick[K]=Stick[K^1]=FPortStick{};
    R->ShowInteraction(ECoopMotion::PanelHold,GetServerWorldTimeSeconds()+.91);
    UE_LOG(LogTemp,Display,TEXT("CITY_PORT station=%d operator=%d occupied=%d"),K,User,L.Together()?2:1);
    ForceNetUpdate();return true;
}

void AFacilityController::DockAxis_Implementation(int32 Epoch,int32 Slot,int32 Session,int32 Serial,int32 Direction){
    if(!PlayerState||!GetPawn()||Slot<0||Slot>3||Direction < -1||Direction>1||Serial<=0)return;
    auto* S=GetWorld()->GetGameState<AFacilityState>();
    if(!S||!S->InTown()||Epoch!=S->D.Epoch||S->PortRole(PlayerState->GetPlayerId())!=Slot)return;
    const auto& L=S->Lift(Slot/2);
    if(L.Control!=Session||L.Finished()||L.Down>0.||L.Collecting(S->GetServerWorldTimeSeconds())||FPortLift::Station(GetPawn()->GetActorLocation())!=Slot)return;
    auto& CommandStick=S->Stick[Slot];if(Serial<=CommandStick.Seq)return;
    CommandStick.Direction=Direction;CommandStick.Seq=Serial;CommandStick.Time=S->GetServerWorldTimeSeconds();
}

void AFacilityState::PortStep(float Dt){
    const double Now=GetServerWorldTimeSeconds();
    for(int Slot=0;Slot<4;++Slot){
        const int User=Lift(Slot/2).Occupant(Slot%2);if(User<0)continue;
        bool Active=false;
        for(auto& A:PlayerArray)if(A&&A->GetPlayerId()==User){
            auto* PS=Cast<ACoopPlayerState>(A);
            auto* R=PS?Cast<ACoopCharacter>(PS->GetPawn()):nullptr;
            Active=PS&&PS->Participates&&R&&Mail.Keeper!=User&&!InCar(PS)&&!R->AtBench()&&
                R->GetCharacterMovement()->IsMovingOnGround()&&V::DistSquared(R->GetActorLocation(),FPortLift::Pad(Slot))<FMath::Square(66.);
            break;
        }
        if(!Active)ReleasePilot(Slot);
    }
    for(int Dock=0;Dock<2;++Dock){
        auto& L=Lift(Dock);
        if(L.Finished()||L.Collecting(Now)||(L.Slide<0&&L.Reach<0))continue;
        const V Goal=FPortLift::Goal(Dock,L.Loaded);
        if(L.Down>0.){
            if(!L.Together()){L.Down=L.Still=0.;continue;}
            if(Now<L.Down+FPortLift::Duration)continue;
            L.Down=L.Still=0.;L.Land=Now;
            ++L.Loaded;++L.Control;
            Stick[Dock*2]=Stick[Dock*2+1]=FPortStick{};
            if(L.Finished()){Earnings+=30;StoreCrew();}
            else L.Crate=FPortLift::Start(Dock,L.Loaded);
            UE_LOG(LogTemp,Display,TEXT("CITY_PORT dock=%d pair=%d,%d placed=%d dispatch=%d earnings=%d"),Dock,L.Slide,L.Reach,L.Loaded,L.Dispatch,Earnings);
            ForceNetUpdate();continue;
        }
        // Each operator owns one direction. The server handles acceleration, braking and alignment.
        bool Aligned=L.Together();
        const double Seconds=FMath::Clamp<double>(Dt,0.,.12);
        V Next=L.Crate;
        for(int Side=0;Side<2;++Side){
            auto& Input=Stick[Dock*2+Side];
            const double Max=Side?765.:1375.;
            const int Dir=L.Occupant(Side)>=0&&Now-Input.Time<.229?Input.Direction:0;
            double& Axis=Side?Next.Y:Next.X;
            const double Aim=Side?Goal.Y:Goal.X;
            const double Diff=FMath::Abs(Axis-Aim);
            const double TopSpeed=Dir*(212.+271.*FMath::SmoothStep(58.,405.,Diff));
            Input.Speed=FMath::FInterpConstantTo(Input.Speed,TopSpeed,Seconds,Dir?1450.:2320.);
            Axis=FMath::Clamp(Axis+Input.Speed*Seconds,-Max,Max);
            if(FMath::Abs(Axis)>=Max&&Dir*Axis>0.)Input.Speed=0.;
            float& Lean=Side?L.TiltY:L.TiltX;
            Lean=FMath::FInterpConstantTo(Lean,float(Dir)*14.f,Dt,107.f);
            if(!Dir&&FMath::Abs(Input.Speed)<1.&&FMath::Abs(Aim-Axis)<=FPortLift::Tolerance)
                Axis=FMath::FInterpConstantTo(Axis,Aim,Seconds,186.);
            else Aligned=false;
        }
        L.Crate=Next;
        if(!Aligned)L.Still=0.;
        else if(L.Still<=0.)L.Still=Now;
        else if(Now>=L.Still+FPortLift::Hold){
            L.Crate=Goal;L.Down=Now;ForceNetUpdate();
        }
    }
}

void AFacilityState::PortView(float Dt){
    if(GetNetMode()==NM_DedicatedServer)return;
    constexpr int Count=15;
    if(!DockParts.Num()){
        const TCHAR* Names[]={TEXT("Capsule0"),TEXT("Capsule1"),TEXT("Capsule2"),TEXT("Target0"),TEXT("Target1"),TEXT("Target2"),
            TEXT("Locator"),TEXT("Latch"),TEXT("Guides"),TEXT("Shuttle"),TEXT("Hub"),TEXT("Lever0"),TEXT("Lever0"),TEXT("Lever1"),TEXT("Lever1")};
        static_assert(UE_ARRAY_COUNT(Names)==Count);
        for(int Dock=0;Dock<2;++Dock)for(int I=0;I<Count;++I){
            auto* M=NewObject<UStaticMeshComponent>(this);
            const auto Ref=FString::Printf(TEXT("/Game/TimeGap/City/Models/SM_Freighter%s.SM_Freighter%s"),Names[I],Names[I]);
            M->SetMobility(EComponentMobility::Movable);M->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,*Ref));
            M->SetCollisionEnabled(ECollisionEnabled::NoCollision);M->SetCanEverAffectNavigation(false);
            M->SetGenerateOverlapEvents(false);M->SetWorldRotation(FRotator(0.,FPortLift::Heading,0.));
            if(I>=3&&I<=6)M->SetCastShadow(false);
            M->SetCullDistance(53500.f);
            M->RegisterComponent();DockParts.Add(M);
        }
    }
    const double Now=GetServerWorldTimeSeconds();
    for(int Dock=0;Dock<2;++Dock){
        const auto& L=Lift(Dock);
        const int PhaseId=L.Dispatch*4+L.Loaded;
        if(PhaseId!=PortDisplayPhase[Dock]||V::DistSquared(PortDisplay[Dock],L.Crate)>FMath::Square(235.)){
            PortDisplay[Dock]=L.Crate;
            PortDisplayPhase[Dock]=PhaseId;
        }else PortDisplay[Dock]=FMath::VInterpTo(PortDisplay[Dock],L.Crate,Dt,23.);
        const V At=PortDisplay[Dock];
        constexpr double Base=369.;
        const double Depth=L.Lowered(Now);
        const double Since=L.Land>0.?FMath::Max(0.,Now-L.Land):25.;
        const double LiftAway=FMath::SmoothStep(0.,.71,Since);
        const double MoveAcross=FMath::SmoothStep(.62,2.04,Since);
        const double Settle=FMath::SmoothStep(1.981,2.69,Since);
        const double Grip=FMath::SmoothStep(2.71,FPortLift::Pickup,Since);
        const V Prev=FPortLift::Goal(Dock,L.Loaded-1);
        const V LiftAt=L.Finished()?Prev:FMath::Lerp(Prev,At,MoveAcross);
        const double Height=Base+554.*(1.-Depth)*Grip;
        const double Raised=L.Finished()?1760.*FMath::SmoothStep(0.,1.58,Since):704.*LiftAway*(1.-Settle);
        const double Line=Base+390.+Raised+(L.Finished()?0.:Height-Base);
        auto Part=[&](int Index,bool Visible,V Where,double Scale=1.){
            auto* M=DockParts[Dock*Count+Index].Get();
            if(M->IsVisible()!=Visible)M->SetVisibility(Visible);
            if(!Visible)return;
            const V Pos=FPortLift::Point(Dock,Where.X,Where.Y+3600.,Where.Z);
            if(!M->GetComponentLocation().Equals(Pos,.021))M->SetWorldLocation(Pos);
            if(!FMath::IsNearlyEqual(M->GetComponentScale().Z,Scale,.0002))M->SetWorldScale3D(V(1.,1.,Scale));
        };
        for(int J=0;J<3;++J){
            const V Goal=FPortLift::Goal(Dock,J)+V(0.,0.,Base);
            const bool Current=J==L.Loaded;
            const V Await=FPortLift::Start(Dock,J)+V(0.,0.,Base);
            Part(J,true,Current?V(At.X,At.Y,Height):J<L.Loaded?Goal:Await);
            Part(3+J,Current,Goal);
        }
        Part(6,!L.Finished()&&Depth<.989&&Grip>.02,V(At.X,At.Y,Base),FMath::Max(.026,(1.-Depth)*Grip));
        Part(7,true,V(LiftAt.X,LiftAt.Y,Line));
        Part(8,true,V(LiftAt.X,LiftAt.Y,Line+64.),FMath::Max(.1,(4055.-Line)/100.));
        Part(9,true,V(0.,LiftAt.Y,4220.));
        Part(10,true,V(LiftAt.X,LiftAt.Y,4145.));
        for(int Index=0;Index<4;++Index){
            const int Lane=Index/2;
            auto* Knob=DockParts[Dock*Count+11+Index].Get();
            const V Pos=L.BaseOfStick(2*Dock+Lane,(Index%2)*2-1);
            const auto Rotation=FRotator(0.,FPortLift::Heading,0.).Quaternion()*L.Tilt(Lane).Quaternion();
            if(!Knob->GetComponentLocation().Equals(Pos,.01)||!Knob->GetComponentQuat().Equals(Rotation,1.e-5))
                Knob->SetWorldLocationAndRotation(Pos,Rotation);
        }
    }
}
void AFacilityController::CraneInput(AFacilityState* S,int Slot){
    if(PortViewSlot!=Slot||(!PortCamera.IsValid()&&Slot>=0)){
        if(PortCamera.IsValid())PortCamera->Destroy();
        PortCamera.Reset();
        if(PortViewSlot>=0){
            SetIgnoreMoveInput(false);SetIgnoreLookInput(false);
            if(GetPawn())SetViewTarget(GetPawn());
            if(S->InTown())SetControlRotation(ShoreLook);
        }
        PortViewSlot=-1;
        if(Slot>=0){
            ToggleLens(true);
            const V Eye=FPortLift::Point(Slot/2,0.,1740.,3940.);
            const V Look=FPortLift::Point(Slot/2,0.,3580.,515.);
            auto* Cam=GetWorld()->SpawnActor<ACameraActor>(Eye,(Look-Eye).Rotation());
            if(Cam){
                Cam->GetCameraComponent()->SetFieldOfView(72.f);
                Cam->GetCameraComponent()->bConstrainAspectRatio=false;
                PortCamera=Cam;PortViewSlot=Slot;ShoreLook=GetControlRotation();
                SetIgnoreMoveInput(true);SetIgnoreLookInput(true);
                SetViewTarget(Cam);NextCrane=0.;
            }
        }
    }
    if(Slot<0)return;
    const double Now=GetWorld()->GetTimeSeconds();
    const auto& L=S->Lift(Slot/2);
    if(Now<NextCrane||L.Finished()||L.Down>0.||L.Collecting(S->GetServerWorldTimeSeconds()))return;
    NextCrane=Now+.03;
    const int Dir=Slot%2?int(IsInputKeyDown(EKeys::W))-int(IsInputKeyDown(EKeys::S)):
        int(IsInputKeyDown(EKeys::A))-int(IsInputKeyDown(EKeys::D));
    DockAxis(S->D.Epoch,Slot,L.Control,++SteerSequence,MapOpen?0:Dir);
}
