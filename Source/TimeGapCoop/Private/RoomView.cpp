#include "RoomView.h"
#include "Pier.h"
#include "Loft.h"
#include "ToolGeometry.h"
#include "CityRig.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Animation/AnimationAsset.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/PlayerState.h"
#include "Engine/GameInstance.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "GameFramework/PlayerController.h"
#include "Misc/App.h"

APawn* FRoomView::Player(int32 Id){
    for(APlayerState* PS:S.PlayerArray)if(PS&&PS->GetPlayerId()==Id)return PS->GetPawn();
    return nullptr;
}
UStaticMeshComponent* FRoomView::At(const FString& Name,V Point,double Yaw,V Scale,bool Solid,double Pitch,double Roll){
    FString Path=Name==TEXT("Block")?TEXT("/Engine/BasicShapes/Cube.Cube"):FString::Printf(TEXT("/Game/TimeGap/City/Models/SM_%s.SM_%s"),*Name,*Name);
    UStaticMesh* Asset=LoadObject<UStaticMesh>(nullptr,*Path);
    if(!Asset){UE_LOG(LogTemp,Error,TEXT("CITY_INTERACT_MISSING %02d %s"),D.Id,*Name);return nullptr;}
    auto* C=NewObject<UStaticMeshComponent>(&S);S.Props.Add(C);
    C->SetMobility(EComponentMobility::Movable);C->SetStaticMesh(Asset);
    C->SetCanEverAffectNavigation(false);C->SetGenerateOverlapEvents(false);
    C->SetCollisionProfileName(Solid?"BlockAllDynamic":"NoCollision");
    C->SetWorldTransform(FTransform(FRotator(Pitch,Heading+Yaw,Roll),B.World(Point),Scale));
    C->RegisterComponent();return C;
}
UStaticMeshComponent* FRoomView::Box(V Point,V Dim,double Yaw,bool IgnoreCamera){
    auto* C=At("Block",Point,Yaw,Dim/100.,true);
    if(C){C->SetHiddenInGame(true);C->SetVisibility(false);C->SetCastShadow(false);if(IgnoreCamera)C->SetCollisionResponseToChannel(ECC_Camera,ECR_Ignore);}
    return C;
}
UStaticMeshComponent* FRoomView::Hand(int32 Owner,const FString& Key,V Offset,double Yaw,double Scale,double Pitch){
    auto* P=Player(Owner);if(!P)return nullptr;
    auto* C=At(Key,V::ZeroVector,0,V(Scale));if(C){
        C->AttachToComponent(P->GetRootComponent(),FAttachmentTransformRules::KeepWorldTransform);
        C->SetRelativeLocationAndRotation(Offset,FRotator(Pitch,Yaw,0));
        C->SetLightingChannels(true,true,false);
        C->ComponentTags.Add("CityProp");C->ComponentTags.Add(FName(*Key));
        // These props keep the same mount through a turn. Animated mechanisms
        // and floor tools calculate their own attachment frame in each stroke.
        if(Key.StartsWith(TEXT("Mini"))||Key.StartsWith(TEXT("Weight"))||
            Key==TEXT("QuotaCase")||Key==TEXT("MassCase")||Key==TEXT("Beanie")||
            Key.StartsWith(TEXT("Beach"))||Key.StartsWith(TEXT("PowerPack"))||
            Key==TEXT("BonusCan")||Key==TEXT("Talkie")||Key==TEXT("Pan")||
            (D.Id==27&&Key==TEXT("Parcel"))||Key==TEXT("WritingDesk")||Key==TEXT("Lounge"))
            S.FixedHolds.Add(C,C->GetRelativeTransform());
    }return C;
}
UTextRenderComponent* FRoomView::Print(V Point,const FString& Text,float H,double Yaw,FColor Color){
    auto* C=NewObject<UTextRenderComponent>(&S);S.Props.Add(C);
    C->SetWorldLocationAndRotation(B.World(Point),FRotator(0,Heading+Yaw,0));
    C->SetWorldSize(H);C->SetText(FText::FromString(Text));C->SetTextRenderColor(Color);
    C->SetHorizontalAlignment(EHTA_Center);C->SetVerticalAlignment(EVRTA_TextCenter);
    C->SetCollisionEnabled(ECollisionEnabled::NoCollision);C->SetCastShadow(false);
    C->RegisterComponent();return C;
}
UPointLightComponent* FRoomView::Lamp(V Point,FColor Color,float Lumens,float Radius){
    auto* C=NewObject<UPointLightComponent>(&S);S.Props.Add(C);
    C->SetMobility(EComponentMobility::Movable);C->SetWorldLocation(B.World(Point));C->SetCastShadows(false);
    C->SetAttenuationRadius(Radius);C->SetIntensityUnits(ELightUnits::Lumens);C->SetIntensity(Lumens);
    C->SetLightColor(FLinearColor::FromSRGBColor(Color));C->RegisterComponent();return C;
}
void FRoomView::Spin(UStaticMeshComponent* C,FRotator Speed){
    if(C)S.Rotors.Add(C,Speed);
}
void FRoomView::Mark(V Point,bool Live,bool Done,float Scale){
    At(Done?"MarkerDone":Live?"MarkerLive":"MarkerWait",Point,0,V(Scale,Scale,1));
}
void FRoomView::Campus(){
    if(D.Id==1){
        IndexTable();
        if(auto* G=S.GetGameInstance<UCoopGameInstance>())for(int i=0;i<G->Appearances.Num()&&i<10;i++){
            const auto& Def=G->Appearances[i]; if(!Def.Mesh||!Def.Idle)continue;
            auto* Demo=NewObject<USkeletalMeshComponent>(&S);
            Demo->SetSkeletalMeshAsset(Def.Mesh);Demo->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Demo->SetWorldLocationAndRotation(B.World({537.+(i%5)*171.,i<5?-448.:448.,36}),FRotator(0,i<5?89:-89,0));
            Demo->SetWorldScale3D(V(.956));Demo->RegisterComponent();Demo->PlayAnimation(Def.Idle,true);
            if(auto* Rig=UCityRig::Fit(Demo,i))S.Props.Add(Rig);
            S.Props.Add(Demo);
        }
        return;
    }
    if(D.Id==2)for(auto& P:S.Points()){
        V Q(P.P.X,P.P.Y,6);
        At(P.Active?"FlagLive":P.Key<D.Stage?"FlagDone":"FlagWait",Q);
        Mark(Q+V(0,0,3),P.Active,P.Key<D.Stage,1.23f);
    }
    if(D.Id==3)for(auto& P:S.Points()){
        for(int k=-1;k<=1;k++)At(P.Active?"MarkerLive":P.Key<D.Stage?"MarkerDone":"MarkerWait",{P.P.X,k*201.,16},0,V(1.02,.69,1));
    }
    if(D.Id==4){Mark({1530,0,10},D.Stage==2,D.Won);return;}
    if(D.Id==5||D.Id==7){
        const V Q(710,-225,6),R(D.Id==5?1680.:1790.,235,6);
        At(D.Stage==0?"SocketLive":"SocketDone",Q);
        At(D.Stage==0?"SocketWait":D.Stage==1?"SocketLive":"SocketDone",R);
        Mark(Q+V(0,0,3),D.Stage==0,D.Stage>=1,1.25f);Mark(R+V(0,0,3),D.Stage==1,D.Stage>=2,1.25f);
        if(D.Stage==0||D.Stage>=2)S.Terminals.Cell=At("Flux",(D.Stage==0?Q:R)+V(0,0,86));
        else if(S.Carrier)S.Terminals.Cell=Hand(S.Carrier->GetPlayerId(),"Flux",V(39,0,7),0,.83);
    }
    if(D.Id==6||D.Id==7){
        for(int s:{-1,1}){
            bool Held=(s<0?S.PanelAActive:S.PanelBActive)||D.Stage>=3;
            const V P={L-1020,s*375.,6};
            At(Held?"SyncDone":(D.Id==6||D.Stage>=2)?"SyncLive":"SyncWait",P);
            int j=s>0;
            auto& Unit=S.Terminals;
            Unit.Palm[j]=At(Held?"PalmDone":(D.Id==6||D.Stage>=2)?"PalmLive":"PalmWait",P+V(-26.6,0,115));
            Unit.Arm[j]=At("SyncShaft",P+V(7,0,115),180);
            if(Unit.Session!=D.Epoch){
                Unit.Contact[j]=B.World(P+V(-26.6,0,115));Unit.Facing[j]=FRotator(0,Heading,0);
                if(j)Unit.Session=D.Epoch;
            }
            for(int i=0;i<10;++i){
                double T=(i+.52)/10.;
                Unit.Charge[j][i]=At("SyncTrace",P+V(360.*T,-205.*s*T,5.6),-s*29.66);
            }
            Mark(P+V(-39,0,3),D.Id==6||D.Stage>=2,Held,1.27f);
            if(Held)Lamp(P+V(-42,0,118),FColor(74,255,125),7.f,128.f);
            auto* Leaf=At(D.Id==7?(s<0?"GlassLockLeft":"GlassLockRight"):(s<0?"LockLeft":"LockRight"),V(L-560,s*116.52,237),0,V(1),true);
            if(Leaf)S.Shutters.Add(Leaf,s);
        }
        At("Aperture",{L-215,0,6});
        Mark({L-235,0,10},D.Stage>=3,D.Won,1.25);
    }
}
// Each local player sees a live feed of the working quay from a separate camera.
// Keep the window independent of prop changes while players carry items or hold controls.
void AFacilityState::HarbourWindow(){
    if(GetNetMode()==NM_DedicatedServer||!FApp::CanEverRender()||FParse::Param(FCommandLine::Get(),TEXT("nullrhi")))return;
    const bool Berth=D.Id==23,Cabin=D.Id==41;
    const bool Arch=D.Id==17||D.Id==19||D.Id==20||D.Id==21||D.Id==27||D.Id==29||D.Id==31||D.Id==35||D.Id==37||D.Id==38||Berth;
    const int32 Location=(D.Id==45||D.Id==46||Cabin||Arch||(D.Id>=7&&D.Id<=9))?D.Id:0;
    if(QuaySite!=Location){
        if(QuayView)QuayView->DestroyComponent();
        if(QuayPane)QuayPane->DestroyComponent();
        QuayView=nullptr;QuayPane=nullptr;QuayTarget=nullptr;QuayTime=-1.;QuaySite=Location;
    }
    if(!Location)return;
    if(Location==45||Location==46){FRoomView(*this).Mirror();return;}
    const bool Transit=Location==7,Paired=Location==9;
    const double Aperture=Berth?1435.:Arch?FMath::Min(Bay().Size.Y*50.-91.6,(Bay().Size.Z-1.41)*125.):0.;
    const FVector Edge=Cabin?FVector::ZeroVector:Berth?FVector(4934,0,19.7):Arch?FVector(Bay().Size.X*100.-72.1,0,20.4):Paired?FVector(3139,0,18):Transit?FVector(4733,0,11):FVector(1211,747,46);
    const double Yaw=(Cabin||Transit||Paired||Arch)?0.:90.;
    const double Width=Cabin?100.:Arch?Aperture*2.:Paired?1860.:Transit?1200.:1680., Height=Cabin?100.:Arch?Aperture*.8:(Transit||Paired)?750.:672.;
    if(!QuayView){
        auto* Asset=LoadObject<UStaticMesh>(nullptr,Cabin?TEXT("/Game/TimeGap/City/Models/SM_CaptainView.SM_CaptainView"):TEXT("/Game/TimeGap/City/Models/SM_PortWindow.SM_PortWindow"));
        if(!Asset)return;
        QuayTarget=NewObject<UTextureRenderTarget2D>(this);
        QuayTarget->ClearColor=FLinearColor(.33f,.68f,.79f);
        QuayTarget->RenderTargetFormat=RTF_RGBA16f;
        QuayTarget->InitAutoFormat(Transit?1024:1280,Transit?640:512);
        QuayTarget->UpdateResourceImmediate();
        QuayPane=NewObject<UStaticMeshComponent>(this);
        QuayPane->SetMobility(EComponentMobility::Movable);
        QuayPane->SetCanEverAffectNavigation(false);
        QuayPane->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        QuayPane->SetCastShadow(false);QuayPane->SetStaticMesh(Asset);
        QuayPane->SetWorldTransform(FTransform(FRotator(0,Bay().Heading+Yaw,0),Bay().World(Edge),FVector(1.,Width/100.,Height/100.)));
        QuayPane->RegisterComponent();
        if(auto* Mat=QuayPane->CreateDynamicMaterialInstance(0))Mat->SetTextureParameterValue(TEXT("Harbour"),QuayTarget);
        QuayView=NewObject<USceneCaptureComponent2D>(this);
        QuayView->TextureTarget=QuayTarget;
        QuayView->CaptureSource=SCS_SceneColorHDR;
        QuayView->bCaptureEveryFrame=false;QuayView->bCaptureOnMovement=false;
        QuayView->ShowFlags.SetMotionBlur(false);
        QuayView->ShowFlags.SetDynamicShadows(false);
        QuayView->HideComponent(QuayPane);
        QuayView->RegisterComponent();
    }
    const double Now=GetWorld()->GetTimeSeconds();
    if(Now<QuayTime)return;
    auto* PC=GetWorld()->GetFirstPlayerController();
    if(!PC)return;
    FVector Eye;FRotator Look;PC->GetPlayerViewPoint(Eye,Look);
    const FVector Relative=FRotator(0,Yaw,0).UnrotateVector(Bay().Local(Eye)-(Cabin?FVector(2116.,0.,163.):Edge));
    if(QuayTime>=0&&(Relative.X>200.||Relative.Size()>6350.||!QuayPane->WasRecentlyRendered(.34f)))return;
    const double Dist=FMath::Max(500.,-Relative.X+450.);
    const double Pan=FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan2(-Relative.Y,Dist)),-19.,19.);
    const double Rise=FMath::Clamp((170.-Relative.Z)*.011,-7.,3.);
    const FVector Origin=Cabin?FVector(-52420.,59875.,441.):Location==38?FVector(-51910,60342,507):Location==37?FVector(-49446,58548,1239):Location==35?FVector(-55375,59321,1196):Location==31?FVector(-54750,61600,1491):Location==29?FVector(-51484,59201,1116):Location==27?FVector(-51100,59600,811):Berth?FVector(-48700,66800,611):Arch?FVector(-51300+1070*(Location-19),59500,877):Paired?FVector(-53100,60100,915):Transit?FVector(-54600,60700,1260):FVector(-49400,59600,897);
    const FRotator Route(0,Cabin?-19.:Location==38?-26.:Location==37?-6.:Location==35?-11.:Location==31?-14.:Location==29?-37.:Location==27?-31.:Berth?162.73:Arch?-26.-(Location-17)*3.7:Paired?-29.:Transit?-21.:-33.,0);
    const FVector Shift=Route.RotateVector(FVector(0,.27*Relative.Y,.18*(Relative.Z-170.)));
    QuayView->FOVAngle=Cabin?101.f:Berth?73.f:Arch?69.f:Paired?63.f:Transit?48.f:74.f;
    const double Horizon=FMath::RadiansToDegrees(FMath::Atan((.5-FMath::Clamp(Relative.Z/Height,.064,.795))*.8*FMath::Tan(FMath::DegreesToRadians(.5*QuayView->FOVAngle))));
    QuayView->SetWorldLocationAndRotation(Origin+Shift,FRotator(Cabin?2.17+Rise:Berth?Horizon-.65:(Transit?6.8:3.12)+Rise,Route.Yaw+Pan,0));
    QuayView->CaptureScene();
    QuayTime=Now+.082;
}
void FRoomView::Collection(){
    // Each operator has a separate short-lived event. Local visuals recover mid-flight after a state update.
    const double Now=S.GetServerWorldTimeSeconds();
    for(int i=0;i<D.Pickups.Num();++i){
        const auto& Hit=D.Pickups[i];
        if(!Hit.AtSlot(24)||Now>=Hit.End)continue;
        FString Model;
        switch(D.Id){
        case 32:Model="DustPatch";break;
        case 33:continue;
        case 36:Model="Hay";break;
        case 38:Model=(Hit.Key%2?"Salvage1":"Salvage0");break;
        case 39:Model="Soil";break;
        case 43:Model="Scrap";break;
        default:continue;
        }
        if(auto* Mesh=At(Model,Hit.Point,Hit.Key*137.,V(.16))){
            Mesh->SetCastShadow(false);
            S.Inflight.Add(Mesh,i);
        }
    }
}
void AFacilityState::AnimateTerminal(float Delta){
    const auto& B=Bay();
    const double Now=GetServerWorldTimeSeconds();
    auto& Unit=Terminals;
    if(IsValid(Unit.Cell)&&D.Stage>0){
        const bool InHand=D.Stage==1;
        APawn* Bearer=InHand&&Carrier?Carrier->GetPawn():nullptr;
        if(!InHand||Bearer){
            const FVector Start=B.World(D.Rig);
            const auto CartridgeMount=CityTool::BodyFrame(Cast<ACharacter>(Bearer));
            const FVector End=InHand?Bearer->GetActorTransform().TransformPosition(CartridgeMount.TransformPosition({39.,0.,7.})):B.World({D.Id==5?1680.:1790.,235.,92.});
            if(InHand)Unit.Cell->SetRelativeRotation(CartridgeMount.GetRotation());
            const double T=(Start-End).Size()>320.?1.:FMath::Clamp(1.-(D.Next-Now)/.49,0.,1.);
            const double Alpha=T*T*(3.-2.*T);
            if(T<1.||Unit.Cell->GetComponentLocation().Equals(End,.001)==false){
                Unit.Cell->SetWorldLocation(FMath::Lerp(Start,End,Alpha)+FVector(0,0,FMath::Sin(UE_PI*T)*17.));
            }
            const double Scale=InHand?(D.Tool==0?1.-Alpha*.17:.83):.83+Alpha*.17;
            if(!FMath::IsNearlyEqual(Unit.Cell->GetRelativeScale3D().X,Scale,.00001))Unit.Cell->SetRelativeScale3D(FVector(Scale));
        }
    }
    if(D.Id==5)return;
    FRoomView Room(*this);
    for(int j=0;j<2;++j){
        if(!IsValid(Unit.Palm[j])||!IsValid(Unit.Arm[j]))continue;
        const FVector P(B.Size.X*100-1020,j?375.:-375.,121.);
        const int Contact=j?D.Partner:D.Owner;
        APawn* Pawn=Contact>=0?Room.Player(Contact):nullptr;
        FVector ContactSpot=Pawn?Pawn->GetActorTransform().TransformPosition(FVector(36.7,17,31)):B.World(P+FVector(-26.6,0,0));
        const FRotator Turn(0,Pawn?Pawn->GetActorRotation().Yaw:B.Heading,0);
        Unit.Contact[j]=FMath::VInterpTo(Unit.Contact[j],ContactSpot,Delta,15.);
        Unit.Facing[j]=FMath::RInterpTo(Unit.Facing[j],Turn,Delta,16.);
        Unit.Palm[j]->SetWorldLocationAndRotation(Unit.Contact[j],Unit.Facing[j]);
        const auto Socket=B.World(P+FVector(7,0,0));
        const auto Link=Unit.Contact[j]+Unit.Facing[j].Vector()*16.-Socket;
        Unit.Arm[j]->SetWorldTransform(FTransform(Link.Rotation(),Socket,FVector(FMath::Max(.02,Link.Size()/100.),1,1)));
        const double Progress=D.Stage==3?1.:HoldEnd>0?1.-(HoldEnd-Now)*.5:0.;
        for(int i=0;i<10;++i)if(auto* Dot=Unit.Charge[j][i]){
            bool Lit=Progress>=(i+.45)*.1;
            if(Dot->IsVisible()!=Lit)Dot->SetVisibility(Lit);
        }
    }
}
void AFacilityState::AnimatePort(float Delta){
    const double Now=GetServerWorldTimeSeconds();
    const auto& B=Bay();
    if(D.Id==8){
        if(IsValid(PortParts.Head)){
            const double Time=D.DoorTime>0.?Now-D.DoorTime:-1.;
            const double Phase01=FMath::Clamp((Time-.34)/1.23,0.,1.);
            const double Pulse=FMath::Square(FMath::Sin(UE_PI*Phase01));
            PortParts.Head->SetWorldLocationAndRotation(B.World({1088.,450.,377.-87.*Pulse}),FRotator(0.,B.Heading+Phase01*210.,0.));
        }
        for(int j=0;j<11;++j)if(auto* Part=PortParts.Chips[j]){
            const double T=FMath::Clamp(Now-D.Next+.97,0.,.97);
            const double Flight=.423+(j*7%11)*.024;
            const double Radius=36.+(j*19%79);
            const double Elapsed=FMath::Min(T,Flight);
            double Z=490.*Elapsed*(Flight-Elapsed)+28.*(1.-Elapsed/Flight);
            const double Bounce=FMath::Clamp(T-Flight,0.,.206);
            Z+=490.*Bounce*(.206-Bounce);
            const double Fraction=(Elapsed+.352*Bounce)/(Flight+.352*.206);
            const double Direction=D.Seed%360+137.53*j;
            const auto Offset=FRotator(0.,Direction,0.).RotateVector({Radius*Fraction,0.,Z+6.});
            const FRotator Orientation(360.*Fraction+7.*FMath::Sin(j*4.),B.Heading+Direction+120.*Fraction,-360.*Fraction+16.*FMath::Cos(j*5.33));
            Part->SetWorldLocationAndRotation(B.World(D.Rig+Offset),Orientation);
        }
    }else if(D.Id==12&&PortParts.Pack){
        const bool Replace=D.Stage==3;
        auto* Holder=Replace?nullptr:FRoomView(*this).Player(D.Owner);
        if(!Replace&&!Holder)return;
        FVector A=B.World(D.Rig);
        FVector End=Replace?B.World({890.,-492.,136.}):Holder->GetActorTransform().TransformPosition({51,0,29});
        const double T=FMath::Clamp(1.-(D.Next-Now)/(Replace?.59:.47),0.,1.);
        const double U=T*T*(3.-2.*T);
        if((A-End).Size()<310.||T>=1.)PortParts.Pack->SetWorldLocation(FMath::Lerp(A,End,U)+FVector(0,0,16.*FMath::Sin(T*UE_PI)));
        else PortParts.Pack->SetWorldLocation(End);
    }
}

void FRoomView::PositionTool(ACoopCharacter* Robot,UStaticMeshComponent* Tool,const FTransform& T,double Now){
    double Cycle=FMath::Clamp((Robot->MotionEnd()-Now)/.46,0.,1.);
    double Active=FMath::Sin(Cycle*UE_PI);
    double Turn=FMath::Sin(Cycle*UE_PI*2)*Active;
    FVector Location=T.GetLocation();
    FRotator Pose=T.Rotator()+FRotator(-7*Active,12*Turn,0);
    CityTool::Swing(Tool,Robot,T,Active,Turn,Location,Pose,D.Id==32&&D.Tool);
    if(auto* Jet=S.Nozzles.FindRef(Tool)){
        const auto Mount=CityTool::BodyFrame(Robot);
        Location=Mount.TransformPosition(T.GetLocation()+FVector(.5*Active,5.*Turn,Active));
        const auto* PS=Robot->GetPlayerState();
        const auto* Flow=PS?D.Streams.FindByPredicate([PS](const FWashStroke& Event){return Event.User==PS->GetPlayerId();}):nullptr;
        const bool ActiveSpray=Flow&&Flow->End>Now;
        Jet->SetVisibility(ActiveSpray);
        if(ActiveSpray){
            const double PhaseTime=FMath::Clamp((Flow->End-Now)/.54,0.,1.);
            const double Sweep=FMath::Sin(PhaseTime*UE_PI*2.)*FMath::Sin(PhaseTime*UE_PI);
            const FVector TargetPoint=B.World(Flow->Impact+FVector(0,Sweep*(Flow->Wide?80.:24.),0));
            const FVector Palm=Mount.TransformPosition({24.,22.+Sweep*3.,19.});
            const FVector LocalAim=Robot->GetActorTransform().InverseTransformPosition(TargetPoint)-Palm;
            Pose=LocalAim.Rotation();
            Pose.Pitch-=FMath::RadiansToDegrees(FMath::Atan2(9.6,83.6));
            Location=Palm-Pose.RotateVector(FVector(-9.,0.,-8.)*T.GetScale3D());
            Tool->SetRelativeLocationAndRotation(Location,Pose);
            const auto Nozzle=Tool->GetComponentTransform();
            const FVector Mouth=Nozzle.TransformPosition({74.6,0,1.6});
            auto Origin=Nozzle.GetLocation();
            if(FVector::Dist(Origin,TargetPoint)>65.)Origin=Mouth;
            const FVector Direction=TargetPoint-Origin;
            const double Spread=(Flow->Wide?3.05:1.05)*(.9+.09*FMath::Sin(Now*58.));
            Jet->SetWorldTransform(FTransform(FRotator(Direction.Rotation().Pitch,Direction.Rotation().Yaw,FMath::Fmod(Now*395.,360.)),Origin,{FMath::Max(.012,Direction.Size()/100.),Spread,Spread}));
            return;
        }
    }
    Tool->SetRelativeLocationAndRotation(Location,Pose);
}

void AFacilityState::AnimateProps(float Delta){
    if(D.Id==1)FRoomView(*this).UpdateTable();
    if(Loft::Active(D)&&!HasAuthority()){
        if(auto* Worker=FRoomView(*this).Player(D.Owner)){
            const auto Pose=Loft::Sample(D,GetServerWorldTimeSeconds());
            Worker->SetActorLocationAndRotation(Bay().World(Pose.Origin),FRotator(0,Bay().Heading,0),false,nullptr,ETeleportType::TeleportPhysics);
        }
    }
    if(D.Id==8||D.Id==12)AnimatePort(Delta);
    if(D.Id>=19&&D.Id<=24)AnimateWharf(Delta);
    if(D.Id>=25&&D.Id<=31)AnimateWorkshop(Delta);
    if(D.Id==15&&(D.Until>0||D.Won)){
        const double Life=FMath::Clamp(GetServerWorldTimeSeconds()-D.Until+6.,0.,6.);
        for(int j=0;j<7;++j)if(auto* Arc=Fixtures.FindRef(FName("Echo",j+1))){
            const double Rise=FMath::Clamp((Life-j*.106)/.22,0.,1.);
            const double Wave=FMath::Sin(Life*4.5-j*.735);
            const double Scale=.874+.116*Rise+.011*Wave;
            Arc->SetRelativeScale3D({1.,Scale,Scale});Arc->SetVisibility(Rise>.05);
        }
    }
    if(D.Id==17&&D.Stage==2){
        const double T=GetServerWorldTimeSeconds();
        auto* Source=FRoomView(*this).Player(D.Partner);
        if(Source){
            const auto End=Bay().World(D.Rig-FVector(0,0,35.));
            if(auto* Link=Fixtures.FindRef("Pulse")){
                const auto Start=Source->GetActorTransform().TransformPosition({39.,0.,-6.});
                const auto Beam=End-Start;
                Link->SetWorldTransform(FTransform(Beam.Rotation(),Start,FVector(Beam.Size()/100.,1.,1.)));
            }
            if(auto* Ring=Fixtures.FindRef("Halo")){
                double Progress=FMath::Clamp(1.-(D.Next-T)/1.58,0.,1.);
                Ring->SetWorldTransform(FTransform(FRotator(0,T*81.,0),End+FVector(0,0,49.*Progress-38.),FVector(1.-.45*Progress)));
            }
        }
    }
    if(D.Id==18&&!HasAuthority()&&D.Partner>=0&&D.Owner>=0&&!D.Won){
        auto Room=FRoomView(*this);
        APawn* Passenger=Room.Player(D.Owner);
        APawn* Holder=Room.Player(D.Partner);
        if(Passenger&&Holder)Passenger->SetActorLocationAndRotation(Holder->GetActorTransform().TransformPosition({-43.,0.,82.}),Holder->GetActorRotation(),false,nullptr,ETeleportType::TeleportPhysics);
    }
    if(D.Id>=5&&D.Id<=7)AnimateTerminal(Delta);
    HarbourWindow();
    if(!Inflight.IsEmpty()){
        const double Now=GetServerWorldTimeSeconds();
        for(const auto& Pair:Inflight){
            auto* Mesh=Pair.Key;
            if(!IsValid(Mesh)||!D.Pickups.IsValidIndex(Pair.Value))continue;
            const auto& Hit=D.Pickups[Pair.Value];
            if(!Hit.AtSlot(24)||Hit.End<=Now){Mesh->SetVisibility(false);continue;}
            auto* Pawn=FRoomView(*this).Player(Hit.User);
            if(!Pawn){Mesh->SetVisibility(false);continue;}
            const double T=FMath::Clamp(1.-(Hit.End-Now)/.47,0.,1.);
            const double Alpha=T*T*(3.-2.*T);
            const FVector GripTarget=D.Id==43?FVector(88,23,-11):D.Id==38?FVector(78,29,-55):D.Id==39?FVector(115,0,3):FVector(46,-14,12);
            const FVector A=Bay().World(Hit.Point),B=Pawn->GetActorTransform().TransformPosition(GripTarget);
            const double Radius=D.Id==32?.41:D.Id==39?.248:D.Id==33?.433:D.Id==36?.58:1.;
            const FVector Arc=FMath::Lerp(A,B,Alpha)+FVector(0.,0.,FMath::Sin(T*UE_PI)*(D.Id==38?39.:61.));
            Mesh->SetWorldTransform(FTransform(FRotator(61*T,Bay().Heading+Hit.Key*137.+T*187.,47.*T),Arc,FVector(Radius*(1.-.978*Alpha))));
            Mesh->SetVisibility(true);
        }
    }
    for(auto& Pair:Implements)if(IsValid(Pair.Key)&&Pair.Key->GetAttachParent()){
        auto* Robot=Cast<ACoopCharacter>(Pair.Key->GetAttachParent()->GetOwner());
        if(!Robot)continue;
        const double Now=GetServerWorldTimeSeconds();
        FRoomView(*this).PositionTool(Robot,Pair.Key,Pair.Value,Now);
    }
    if(D.Id>=32&&D.Id<=35)AnimateDome(Delta);
    if(D.Id>=36&&D.Id<=40)FRoomView(*this).GardenStep(Delta);
    if(D.Id>=41&&D.Id<=44)FRoomView(*this).RestoreStep(Delta);
    if(D.Id==45&&LiftDeck&&D.Speed!=0){
        double H=DeckHeight();
        LiftDeck->SetWorldLocation(Bay().World({1400,0,H-4.}));
        if(!HasAuthority())for(auto& PS:PlayerArray)if(PS&&D.Holders.Contains(PS->GetPlayerId())){
            APawn* P=PS->GetPawn();
            if(P&&P->IsLocallyControlled()){
                FVector Q=Bay().Local(P->GetActorLocation());Q.Z=H+98.;
                P->SetActorLocation(Bay().World(Q),false,nullptr,ETeleportType::TeleportPhysics);
            }
        }
    }
    if(D.Id==46)UpdateTide();
    if(D.Id==45||D.Id==46)FRoomView(*this).ShoreStep(Delta);
    if(D.Id==37)for(int i=0;i<2;i++)if(IsValid(Mowers[i])){
        const double X=i?D.Rig.Y:D.Rig.X, Y=(i?572.:-572.)+(i?D.Turn:D.Rig.Z);
        FVector World=Bay().World({X,Y,7});
        auto* C=Mowers[i];
        FVector Smooth=FVector::Dist(C->GetComponentLocation(),World)>278?World:FMath::VInterpTo(C->GetComponentLocation(),World,Delta,18.);
        const FVector DeltaWorld=Smooth-C->GetComponentLocation();
        const FVector Travel=FRotator(0,Bay().Heading,0).UnrotateVector(DeltaWorld);
        RollDistance[i]+=FMath::Clamp(Travel.X,-50.,50.);
        const double Yaw=FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan2(Travel.Y,FMath::Max(Travel.X,.8))),-14.,14.);
        RollAngle[i]=FMath::FInterpTo(RollAngle[i],Yaw,double(Delta),8.);
        C->SetWorldLocationAndRotation(Smooth,FRotator(0.,Bay().Heading+RollAngle[i],0.));
        const double Tread=FMath::Fmod(-FMath::RadiansToDegrees(RollDistance[i]/31.4),360.);
        for(int j=0;j<Tyres[i].Num();++j)Tyres[i][j]->SetRelativeRotation(FRotator(Tread,j%2?RollAngle[i]*.65:0.,0.));
        for(int j=0;j<Brushes[i].Num();++j)Brushes[i][j]->SetRelativeRotation(FRotator(0,Tread*(j==1?2.3:-2.3),0));
        for(int j=0;j<21;++j){
            const int k=i*21+j;
            if(!Turf.IsValidIndex(k))continue;
            auto& Tile=Turf[k];
            if(Tile.Prior==D.Marks[k])continue;
            Tile.Prior=D.Marks[k];
            const double Offset=Tile.Prior?int8(D.Marks[42+k])*4.:0.;
            if(Tile.Swath){
                Tile.Swath->SetWorldLocation(Bay().World({935.+370.*j,(i?572.:-572.)+Offset,7.}));
                Tile.Swath->SetVisibility(Tile.Prior!=0);
            }
            if(Tile.Row){
                Tile.Row->SetVisibility(!Tile.Prior||FMath::Abs(Offset)>211.);
                Tile.Row->SetWorldScale3D(FVector(1.,Tile.Prior?.869:1.,1.));
            }
        }
        if(!HasAuthority()&&D.Marks[86+i]<21){
            auto* P=FRoomView(*this).Player(i?D.Partner:D.Owner);
            if(P&&P->IsLocallyControlled())P->SetActorLocation(Smooth+FRotator(0,Bay().Heading,0).RotateVector({-35,0,130}),false,nullptr,ETeleportType::TeleportPhysics);
        }
    }
    if(DispatchBox){
        double Phase01=1.-FMath::Clamp((D.Next-GetServerWorldTimeSeconds())/4.24,0.,1.);
        double X=740+3850*Phase01, T=(X-740)*.00229;
        DispatchBox->SetWorldLocationAndRotation(Bay().World({X,-823.+171.7*FMath::Sin(T),146}),FRotator(0,Bay().Heading+FMath::RadiansToDegrees(FMath::Atan(.393*FMath::Cos(T))),0));
    }
    if(HandClock&&D.Id==16){
        double Frac=D.Until>0?FMath::Clamp((D.Until-GetServerWorldTimeSeconds())/11.5,0.,1.):D.Won?0.:1.;
        HandClock->SetWorldRotation(FRotator(0,Bay().Heading,360*Frac));
        if(auto* Back=Fixtures.FindRef(FName("RearMinute"))){
            Back->SetWorldRotation(FRotator(0,Bay().Heading+180,360*Frac));
        }
        const int Visible=D.Won?12:FMath::CeilToInt(12.*Frac);
        for(int j=0;j<24;++j){
            if(auto* Slice=Fixtures.FindRef(FName("ClockGlass",j+1))){
                if(Slice->IsVisible()!=(j%12<Visible))Slice->SetVisibility(j%12<Visible);
            }
        }
    }
    if(Chassis){
        const bool Carry=D.Id==9;
        FVector Q=D.Rig;
        float Angle=0,Pitch=0;
        if(Carry){
            Angle=D.Turn;
            double Span=1.;
            if(!D.Won&&D.Stage==2){
                // Draw the bar between the two rendered carriers, including network smoothing of the second pawn.
                APawn* Left=FRoomView(*this).Player(D.Owner);
                APawn* Right=FRoomView(*this).Player(D.Partner);
                if(Left&&Right){
                    auto Visible=[&](APawn* BearerPawn){
                        const FVector Shift=CityTool::BodyFrame(Cast<ACharacter>(BearerPawn)).GetLocation();
                        return Bay().Local(BearerPawn->GetActorTransform().TransformPosition(Shift));
                    };
                    const FVector P=Visible(Left),R=Visible(Right);
                    Span=FMath::Clamp(FVector::Dist2D(P,R)/430.,.62,1.42);
                    Angle=FMath::Clamp(float((R-P).Rotation().Yaw-90.),-36.f,36.f);
                    Q=(P+R)*.5+FRotator(0,Angle,0).RotateVector({59,0,0});Q.Z=111;
                    const FRotator Facing(0,Bay().Heading+Angle,0);
                    for(auto* Pawn:{Left,Right})Pawn->SetActorRotation(Facing);
                }
            }
            Chassis->SetWorldScale3D({1.,Span,1.});
        }
        else{
            Q.Z+=6;
            if(D.Id==11&&Q.X>=3400.&&Q.X<7300.)Pitch=9.33f;
            if(!HasAuthority())AlignCrew();
            if(DeckGear[0])DeckGear[0]->SetRelativeRotation(FRotator(-33.,0.,D.Id==10?D.Turn*.041:0.));
            if(D.Id==11){
                const double Left=FMath::Clamp(D.Until-GetServerWorldTimeSeconds(),0.,10.);
                for(int j=0;j<10;++j)if(auto* Dot=Fixtures.FindRef(FName("TowMeter",j+1))){
                    const bool Lit=Left>j;
                    if(Dot->IsVisible()!=Lit)Dot->SetVisibility(Lit);
                }
                const double Pulse=FMath::Clamp((10.-Left)*1.75,0.,1.);
                if(DeckGear[1])DeckGear[1]->SetRelativeRotation(FRotator(19.-12.*FMath::Sin(UE_PI*Pulse),0.,0.));
            }else if(DeckGear[1])DeckGear[1]->SetRelativeRotation(FRotator(D.Speed>0.?13.:23.,0.,0.));
            if(DeckGear[2])DeckGear[2]->SetRelativeRotation(FRotator(D.Speed>0.?15.:25.,0.,0.));
            WheelAngle=FMath::Fmod(WheelAngle-FMath::RadiansToDegrees(D.Speed*Delta/36.),360.);
            for(int j=0;j<RunningWheels.Num();j++)RunningWheels[j]->SetRelativeRotation(FRotator(WheelAngle,j>1&&D.Id==10?D.Turn*.021f:0.,0.));
        }
        auto Pose=FRotator(Pitch,Bay().Heading+Angle,0);
        Chassis->SetWorldLocationAndRotation(Bay().World(Q),Pose);
        if(!Carry&&LiftDeck){
            const FVector Centre=Chassis->GetComponentTransform().TransformPosition({0.,0.,34.3});
            LiftDeck->SetWorldLocationAndRotation(Centre,Pose,false,nullptr,ETeleportType::TeleportPhysics);
        }
        if(LightBeam){
            FVector Start=Chassis->GetComponentTransform().TransformPosition({182,0,122});
            FVector Ray=Bay().World({10200,0,917})-Start;
            LightBeam->SetWorldTransform(FTransform(Ray.Rotation(),(Start),{Ray.Size()/100.,1,1}));
        }
    }
    for(auto& Item:Rotors)if(IsValid(Item.Key))Item.Key->AddLocalRotation(Item.Value*Delta);
    if(!Shutters.IsEmpty()){
        float F=D.Stage>=3?FMath::Clamp((GetServerWorldTimeSeconds()-D.DoorTime)/.91,0.,1.):0.;
        double Slide=F*F*(3.-2.*F)*243.;
        for(auto& Item:Shutters)if(IsValid(Item.Key)){
            FVector To=Bay().World({Bay().Size.X*100-560,Item.Value*(116.52+Slide),237});
            Item.Key->SetWorldLocation(To);
        }
    }
}

void FRoomView::Physics(){
    const int I=D.Id;
    const auto& M=D.Marks;
    if(I==8){
        Mark({1740,-450,39},D.Item==0,M[0]!=0,1.43f);
        if(M[0])At("MassCase",{1740,-450,79});
        S.PortParts.Head=At("ReaderHead",{1088.,450.,377.});
        if(M[1]){
            At("Pieces",D.Rig,D.Seed%360);
            for(int j=0;j<11;++j)S.PortParts.Chips[j]=At(FString::Printf(TEXT("Chip%d"),j%3),D.Rig,0,V(.68+.14*(j%5)));
        }
        if(D.Item==0)Hand(D.Owner,"MassCase",{79,0,12},0,.92);
    }
    if(I==9){
        S.Chassis=At("Tandem",D.Rig);
        Mark({820,-215,8},D.Owner<0,D.Owner>=0);
        Mark({820,215,8},D.Partner<0,D.Partner>=0);
        Mark({L-500,0,8},D.Stage==2,D.Won,1.38f);
    }
    if(I==10||I==11){
        S.Chassis=At(I==10?"VectorDeck":"RayDeck",D.Rig+V(0,0,6));
        if(S.Chassis){
            const auto Link=[&](UStaticMeshComponent* Part,V Position){
                if(Part){
                    Part->AttachToComponent(S.Chassis,FAttachmentTransformRules::KeepWorldTransform);
                    Part->SetRelativeLocationAndRotation(Position,FRotator::ZeroRotator);
                }
            };
            // The supporting surface outlives cosmetic rebuilds so CharacterMovement always resolves its network base.
            auto* Foot=S.LiftDeck.Get();
            Foot->SetHiddenInGame(true,false);Foot->SetCastShadow(false);
            Foot->SetCollisionResponseToChannel(ECC_Camera,ECR_Ignore);
            const FRotator Rotation(I==11&&D.Rig.X>=3400.&&D.Rig.X<7300.?9.33:0.,Heading,0.);
            const V Centre=B.World(D.Rig+V(0,0,6))+Rotation.RotateVector({0.,0.,34.3});
            Foot->SetWorldTransform(FTransform(Rotation,Centre,{3.94,I==10?6.71:3.11,.657}),false,nullptr,ETeleportType::TeleportPhysics);
            Foot->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
            auto* PC=S.GetWorld()->GetFirstPlayerController();
            const auto Driver=PC&&PC->PlayerState?PC->PlayerState->GetPlayerId():-100;
            const bool InCab=Driver==D.Third||D.OnTug(Driver);
            if(I==11){
                if(!InCab||D.Won)Link(At("RayCanopy",D.Rig),V::ZeroVector);
                Link(At("TugMachinery",D.Rig),V::ZeroVector);
                for(int j=0;j<10;++j){
                    if(auto* Dot=At(j<3?"TugLow":"TugHigh",D.Rig)){
                        Link(Dot,{7.73,61.1+j*6.2,156.4});
                        Dot->SetCastShadow(false);
                        S.Fixtures.Add(FName("TowMeter",j+1),Dot);
                    }
                }
            }
        }
        if(S.Chassis)for(int j=0;j<(I==10?3:2);++j){
            auto* Gear=At(j==0?"ShuttleHelm":j==1?"PushBar":"SafetyBar",D.Rig);
            if(!Gear)continue;
            S.DeckGear[j]=Gear;
            Gear->AttachToComponent(S.Chassis,FAttachmentTransformRules::KeepWorldTransform);
            Gear->SetRelativeLocationAndRotation(j==0?V(-57.,I==10?-244.:0.,184.2):V(-37.6,I==11?89.:(j-1)*244.,130.9),FRotator(j==0?-33.:I==11?19.:23.,0.,0.));
            Gear->SetRelativeScale3D(j==0?V(1.34):V::OneVector);
        }
        if(S.Chassis)for(int x:{-1,1})for(int s:{-1,1}){
            auto* W=At("RoadWheel",D.Rig);
            if(W){
                W->AttachToComponent(S.Chassis,FAttachmentTransformRules::KeepWorldTransform);
                W->SetRelativeLocationAndRotation(V(112.5*x,s*(I==10?325.:145.),36),FRotator::ZeroRotator);
                S.RunningWheels.Add(W);
            }
        }
        if(I==10){
            for(int j=0;j<3;++j){
                double X=2400+j*2650,Y0=j%2?420.:-420.;
                Mark({X,Y0,10},D.Score==j,D.Score>j,1.48f);
            }
        }else{
            At("TowNode",{2850,-570,7});Mark({2850,-570,10},D.Stage==0,D.Stage>0);
            At(D.Stage==0?"SyncWait":D.Stage==1?"SyncLive":"SyncDone",{1260,510,7});
            At(D.Stage==0?"PalmWait":D.Stage==1?"PalmLive":"PalmDone",{1233.4,510,122});
            At("SyncShaft",{1267,510,122},180,V(.21,1,1));
            Mark({1260,510,10},D.Stage>=1,D.Stage>=2);
            if(D.Stage>=2&&D.Until>S.GetServerWorldTimeSeconds()&&!D.Won)S.LightBeam=At("TractorBeam",{0,0,0});
        }
    }
    if(I==12){
        Mark({890,-485,9},D.Stage!=1,D.Won,1.3f);
        if(D.Item>=1)S.PortParts.Pack=Hand(D.Owner,FString::Printf(TEXT("PowerPack%d"),D.Item-1),{51,0,29},0,.91);
        if(D.Stock>0)At(FString::Printf(TEXT("ServiceCode%d"),D.Won?3:D.Stock-1),{890,-511,193},-90);
        for(int j=0;j<3;j++){
            V P(855.+390*j,501,115);
            if(D.Item!=j+1&&(!D.Won||D.Stock!=j+1))At(FString::Printf(TEXT("PowerPack%d"),j),P,-90);
            Mark(P-V(0,0,15),D.Stage==1,D.Won&&D.Stock==j+1,.59f);
            if(D.Won&&D.Stock==j+1)S.PortParts.Pack=At(FString::Printf(TEXT("PowerPack%d"),j),{890,-492,136},-90);
        }
        Lamp({890,-471,169},D.Won?FColor(100,255,80):FColor(255,101,60),24,217);
    }
}

void FRoomView::Support(){
    auto& M=D.Marks;
    switch(D.Id){
    case 13:{
        Mark({850,-510,9},D.Stage==0,D.Stage>0);
        auto* PC=Cast<AFacilityController>(S.GetWorld()->GetFirstPlayerController());
        const bool Reading=PC&&PC->PlayerState&&D.Stage>0&&D.Owner==PC->PlayerState->GetPlayerId();
        if(Reading)Hand(D.Owner,"Talkie",{25,19,34},18,1.18,7);
        for(int k=0;k<3;++k){
            const auto Sign=Reading?PC->GlyphOrder[k]:0;
            At(Sign>0&&Sign<=3?FString::Printf(TEXT("Message%d"),Sign-1):FString(TEXT("Waiting")),{891,-510.+104*(k-1),232.2});
        }
        for(int j=0;j<3;j++){
            double X=855+j*390;
            At(FString::Printf(TEXT("Glyph%d%s"),j,M[j]?TEXT("On"):TEXT("")),{X,501,6});
            Mark({X,501,9},D.Stage==1,M[j]>0);
            Print({X+13.,501,189},FString::FromInt(j+1),35.);
        }
        break;}
    case 14:
        Mark({1164,-380,10},D.Stage==0,D.Stage>0);Mark({1164,380,10},D.Stage==1,D.Stage>1);
        for(auto& PS:S.PlayerArray)if(PS&&PS->GetPawn()&&M[PS->GetPlayerId()%64]){
            Hand(PS->GetPlayerId(),"Talkie",{25,19,34},18,1.18,7);
        }
        break;
    case 15:
        At("Aperture",{L-320,0,6});Mark({L-320,0,9},D.Until>0,D.Won);
        if(D.Until>0||D.Won)for(int j=0;j<7;++j){
            V P(590.+j*243.9,0,124);
            S.Fixtures.Add(FName("Echo",j+1),At("EchoWave",P+V(-37.,0,0)));
            if(j%2==0)Lamp(P+V(0,0,123),FColor(79,253,255),74,668);
        }
        break;
    case 16:
        for(int j=0;j<2;j++){
            double Y0=j?820.:-820.;
            At(M[j]?"Plunger2":j?"Plunger1":"Plunger0",{3670,Y0,228});
            Mark({3670,Y0,231},true,M[j]!=0,1.612f);
        }
        S.HandClock=At("Minute",{1810,0,860.2});
        S.Fixtures.Add(FName("RearMinute"),At("Minute",{1980,0,860.2},180.));
        for(int j=0;j<24;++j){
            const auto Angle=(j<12)?0.:180.;
            auto* Slice=At(D.Won?"FinishedSeconds":j%12<6?"AmberSeconds":"SeaSeconds",{j<12?1824.:1966.,0.,860.2},Angle,V(1.),false,0.,30.*(j%12));
            if(Slice){Slice->SetCastShadow(false);S.Fixtures.Add(FName("ClockGlass",j+1),Slice);}
        }
        break;
    case 17:
        Mark({1100,0,43},D.Owner<0,D.Won,1.65f);
        if(D.Owner>=0&&!D.Won){
            At("Approve",{D.Rig.X,D.Rig.Y,186});
            if(D.Stage==2){
                S.Fixtures.Add("Pulse",At("RescueLink",D.Rig));
                S.Fixtures.Add("Halo",At("RescueHalo",D.Rig));
            }
            Lamp({D.Rig.X,D.Rig.Y,145},FColor(72,211,196),18,217);
        }
        break;
    case 18:
        Mark({860,0,42},D.Owner<0,D.Owner>=0,1.67f);
        Mark({2210,0,36},D.Partner>=0,D.Won,1.72f);
        if(D.Owner>=0&&!D.Won)Hand(D.Owner,"Approve",{0,0,113},0,.7);
        break;
    }
}

void FRoomView::Workshop(){
    const auto& M=D.Marks;
    switch(D.Id){
    case 25:{
        auto* Top=At("MillTop",{983,-391,110},0,V(M[0]?1.38:.91));
        if(M[0])Spin(Top,FRotator(0,83,0));
        for(int j=0;j<3;j++){
            V Q(1558.8+j*156.4,390,358.3+(j%2)*54.8);
            At(M[1]?"StarLamp":"QuietLamp",Q,0,V(.712));
            if(M[1])Lamp(Q-V(0,0,47),FColor(255,177,82),112,463);
        }
        Mark({871,-390,11},true,M[0]!=0);Mark({1407,390,14},true,M[1]!=0);
        break;
    }
    case 26:{
        auto* Drill=At("Auger",{1149,-373,176});
        if(D.Item>=0)Spin(Drill,FRotator(0,0,D.Tool?270:138));
        else if(D.Tool)Spin(Drill,FRotator(0,0,26));
        const bool Deposit=D.Item<0&&D.Third>=0&&D.DoorTime>0&&S.GetServerWorldTimeSeconds()<D.DoorTime+.888;
        if(D.Item>=0||Deposit){
            int Count=Deposit?int(M[5]):D.Item;
            auto* Basket=Hand(Deposit?D.Third:D.Owner,"Pan",{39,0,22},0,.714);
            if(Basket)S.Fixtures.Add("Barrel",Basket);
            for(int j=0;j<FMath::Min(Count,6);++j){
                S.Fixtures.Add(FName("Rock",j+1),At("Geode",{1079,-373,108},j*138,V(j?.32:.493)));
            }
            if(Deposit)Lamp({1687,465,214},FColor(78,255,199),102,354);
        }
        for(int i=0;i<FMath::Min(D.Stock,7);i++){
            auto* Medal=At("Token",{1622,369.+i*31.,64},0,V(.904),false,13);
            if(Deposit&&i>=D.Stock-M[5])S.Fixtures.Add(FName("Gold",i+1),Medal);
        }
        Mark({812,-373,8},D.Item<0,D.Won);
        Mark({1579,465,9},D.Item>=0,D.Won,1.26f);
        Mark({2390,-250,8},D.Stock>=2,D.Tool>0);
        break;
    }
    case 27:{
        bool Shipping=false;
        for(int i=0;i<2;i++){
            V Q(800,i?373:-373,66);
            const int U=D.Holders.IsValidIndex(i)?D.Holders[i]:-1;
            if(M[i])At("Parcel",{1886,i?-53.:55.,129},0);
            else if(U>=0){Hand(U,"Parcel",{39,0,24},0,.735);Shipping=true;}
            else At("Parcel",Q);
            Mark(Q-V(0,0,24),U<0,M[i]!=0);
        }
        if(auto* PC=Cast<AFacilityController>(S.GetWorld()->GetFirstPlayerController())){
            if(!D.Won&&PC->PlayerState&&PC->PrivateNote.StartsWith(TEXT("Личная находка"))){
                const int U=PC->PlayerState->GetPlayerId();
                if(!D.Holders.Contains(U))Hand(U,"MemoryStar",{39.,22.,37.},0,1.,18.);
            }
        }
        Mark({1763,0,9},Shipping,D.Won,1.41f);
        break;
    }
    case 28:{
        int Slot=0;
        for(int j=0;j<3;j++){
            V P(801,395.*(j-1),111);
            if(M[j])P=V(1597,Slot++?87:-87,106);
            const int U=D.Holders.IsValidIndex(j)?D.Holders[j]:-1;
            auto Name=FString::Printf(TEXT("Node%d"),j);
            auto* Part=U>=0?Hand(U,Name,{38.,0.,16.},0,.385):At(Name,P);
            if(j==1&&Part){
                if(auto* Rotor=At("Propeller28",P)){
                    Rotor->AttachToComponent(Part,FAttachmentTransformRules::SnapToTargetIncludingScale);
                    Rotor->SetRelativeLocation({-10.7,0,100});
                    Spin(Rotor,FRotator(0,0,D.Won?303.:M[j]?88.:21.));
                }
            }
            Mark({698,395.*(j-1),8},U<0&&D.Stage<2,M[j]!=0);
        }
        V Lock(1674,0,427.7);
        auto* Gate=At("PortalKey",Lock);
        for(int i=0;i<2;i++)S.Fixtures.Add(FName("Leaf",i+1),At(i?"VaultLeaf1":"VaultLeaf0",V(1602.,0,427.7)));
        if(D.Won){
            Spin(Gate,FRotator(0,0,D.Tool==1?56:-94));
            S.Fixtures.Add("LensRay",At("Cable",{1597,-87,205}));
            S.Fixtures.Add("DriveRay",At("Cable",{1597,87,207}));
            Lamp(Lock-V(123,0,0),D.Tool==1?FColor(255,193,57):FColor(47,251,245),159,610);
        }
        Mark({1493,0,9},D.Stage==2||D.Holders.ContainsByPredicate([](int U){return U>=0;}),D.Won);
        break;
    }
    case 29:
        for(int j=0;j<2;++j)if(D.Holders.IsValidIndex(j)&&D.Holders[j]>=0){
            Hand(D.Holders[j],j?"Beach1":"Beach0",{51.5,0,29.},0,.837);
        }
        if(D.Partner>=0)S.Fixtures.Add("Rally",At(FString::Printf(TEXT("Rally%d"),M[2]),{1700,-425,160}));
        S.Fixtures.Add("Updraft",At("AirLoop",{2050,350,46}));
        Mark({1634,-425,8},true);
        Mark({2050,350,46},true,false,1.426f);
        break;
    case 30:
        for(int j=0;j<2;j++){
            V P(3400,j?450.:-450.,19);
            Mark(P,M[j+16]!=0,M[j]!=0,2.06f);
            if(M[j+16]){
                S.Fixtures.Add(FName("BlockDock",j+1),At("FrameCheck",P));
                Lamp(V(2315,j?450.:-450.,174.),FColor(52,245,181),112,453);
            }
            for(int k=0;k<2;++k){
                auto* Ray=At("Cable",{800,j?450.:-450.,67});
                if(Ray){Ray->SetCastShadow(false);Ray->SetVisibility(false);S.Fixtures.Add(FName("Thrust",j*2+k+1),Ray);}
            }
        }
        break;
    case 31:{
        auto* Wheel=At("Windlass",{1512,-582.1,401.3});
        S.Fixtures.Add("Wheel31",Wheel);
        if(D.Partner>=0)Lamp({1429,-667,445},FColor(91,241,198),31,314);
        S.Fixtures.Add("CraneHead",At(D.Won?"Sleepy1":"Sleepy0",{1587,257,367}));
        if(D.Won||D.Stage==1){
            S.Fixtures.Add("Knit",At("Beanie",{1587,257,446}));
            if(!D.Won){
                S.Fixtures.Add("Hoist",At("CraneBeam",{1557,257,744}));
                S.Fixtures.Add("HoistGlow",At("Cable",{1557,257,750}));
            }
            for(int j=-1;j<=1;j++)Lamp({1482,257.+178*j,427},FColor(255,193,103),D.Tool?62:31,321);
        }else if(D.Item>=0)Hand(D.Owner,"Beanie",{45.5,0,17.},0,.156);
        else At("Beanie",{772,-287,85},0,V(.438));
        Mark({669,-287,9},D.Item<0&&D.Stage==0,D.Won);
        Mark({1418,257,9},D.Item>=0,D.Won,1.21f);
        Mark({1411,-582,298},true,D.Partner>=0,1.137f);
        break;
    }
    }
}

void FRoomView::Equip(const FString& Key,V Location,double Pitch,double Scale,bool Backpack){
    for(auto& PS:S.PlayerArray){
        auto* P=Cast<ACoopPlayerState>(PS.Get());
        if(!P||!P->Participates||!P->GetPawn())continue;
        int U=P->GetPlayerId();
        if(Backpack)Hand(U,D.Id==32?"DosePack":"Backpack",{-36,0,22},0,.82);
        if(auto* C=Hand(U,Key,Location,0,Scale,Pitch)){
            S.Implements.Add(C,C->GetRelativeTransform());
            if(Key=="Hose")if(auto* Jet=At("Spray",V::ZeroVector)){
                Jet->SetVisibility(false);
                S.Nozzles.Add(C,Jet);
                if(D.Id==42&&D.Marks[32+U%32])if(auto* Fan=At("FanJet",V::ZeroVector)){
                    Fan->AttachToComponent(C,FAttachmentTransformRules::SnapToTargetIncludingScale);
                    Fan->SetRelativeLocation({74.,0.,0.});
                }
            }
        }
    }
}
void FRoomView::Nature(){
    const auto& M=D.Marks;
    switch(D.Id){
    case 36:
        Equip("Trimmer",{102,29,-79},0,1.14,true);
        for(int i=0;i<24;i++){
            V P(945.+(i/4)*955.,657.*(i%4-1.5),6.6);
            At(M[i]?"Clipped":i%2?"Stand1":"Stand0",P);
            if(M[i]==1)At("Hay",P+V(0,0,10));
            if(M[i]==2&&D.Seed%24==i&&!D.Stock){
                At("Cache",P+V(0,0,21),27);
                Mark(P+V(0,0,15),true,false,1.42f);
                Lamp(P+V(0,0,75),FColor(255,191,62),63,311);
            }
        }break;
    case 37:
        S.Turf.SetNum(42);
        for(int i=0;i<2;i++){
            const int U=i?D.Partner:D.Owner;
            double Y0=i?572:-572;
            V Start(i?D.Rig.Y:D.Rig.X,Y0+(i?D.Turn:D.Rig.Z),7);
            auto* Kart=S.Mowers[i]=At("PushMower",Start);
            if(!Kart)continue;
            for(int s:{-1,1}){
                for(int ax:{-1,1})if(auto* Wheel=At("LawnTyre",Start+V(ax*78.6,s*91.6,31.4))){
                    Wheel->AttachToComponent(Kart,FAttachmentTransformRules::KeepWorldTransform);
                    S.Tyres[i].Add(Wheel);
                }
                if(auto* Brush=At("LawnBrush",Start+V(47.1,s*64.9,12.4))){
                    Brush->AttachToComponent(Kart,FAttachmentTransformRules::KeepWorldTransform);
                    S.Brushes[i].Add(Brush);
                }
            }
            if(U>=0&&M[86+i]<21){
                const auto* G=S.GetGameInstance<UCoopGameInstance>();
                for(const auto& Item:S.PlayerArray)if(const auto* Rider=Cast<ACoopPlayerState>(Item.Get());Rider&&Rider->GetPlayerId()==U&&G&&G->Appearances.IsValidIndex(Rider->Preset)){
                    const auto& Def=G->Appearances[Rider->Preset];
                    if(!Def.Mesh||!Def.Idle)break;
                    auto* ChassisBody=NewObject<USkeletalMeshComponent>(&S);
                    ChassisBody->SetCollisionEnabled(ECollisionEnabled::NoCollision);ChassisBody->SetGenerateOverlapEvents(false);
                    ChassisBody->SetCanEverAffectNavigation(false);
                    ChassisBody->SetupAttachment(Kart);
                    ChassisBody->SetSkeletalMeshAsset(Def.Mesh);
                    ChassisBody->SetRelativeLocationAndRotation({-42.,0.,6.4},FRotator(0,-90,0));
                    ChassisBody->SetRelativeScale3D(V(Rider->Preset==3?.906:Rider->Preset==7?.924:.974));
                    ChassisBody->RegisterComponent();ChassisBody->PlayAnimation(Def.Idle,true);
                    if(auto* Rig=UCityRig::Fit(ChassisBody,Rider->Preset)){
                        Rig->Seat=4;Rig->Helmet=Rider->CityHelmet;Rig->AddTickPrerequisiteActor(&S);
                        Rig->ComponentTags.Add(FName(i?"Turf2":"Turf1"));
                        S.Props.Add(Rig);
                    }
                    S.Props.Add(ChassisBody);break;
                }
            }
            if(U<0)Mark(Start+V(-122,0,2),true);
            for(int j=0;j<21;j++){
                auto& Tile=S.Turf[i*21+j];
                const V P(935.+370*j,Y0,7);
                if(j!=5&&j!=13)Tile.Row=At("ShortRows",P);
                Tile.Swath=At("Slash",P);
                if(Tile.Swath)Tile.Swath->SetVisibility(false);
            }
        }break;
    case 38:
        Equip("Vacuum",{91,27,-77},0,1.136,true);
        for(int j=0;j<10;j++){
            V Pos(815.+j/2*490,j%2?500:-500,8);
            int U=D.Holders.IsValidIndex(j)?D.Holders[j]:-1;
            if(!M[j]&&U<0){
                for(int k=0;k<6;k++)At(j%2?"Salvage1":"Salvage0",Pos+V(86*FMath::Cos(2.*k),77*FMath::Sin(k*3.75),15),k*77.,V(1),false,91);
                Mark(Pos,true,false,1.7f);
            }else if(U>=0)Hand(U,j%2?"Salvage1":"Salvage0",{27,-26,23},11,1.09);
            const V Planter(Pos.X,j%2?849.1:-849.1,34);
            S.Fixtures.Add(FName("Growth",j+1),At(M[j]?"Pioneer":"Seedling",Planter,j*143.));
            if(M[j])S.Fixtures.Add(FName("Roses",j+1),At("Mulch",Planter,j*38.));
        }
        for(int s:{-1,1})Mark({3517,470.*s,9},true,D.Won,1.29f);
        break;
    case 39:{
        for(int j=0;j<6;j++){
            V Q(896.+j/2*698,j%2?305:-305,6);
            if(M[j]<2){
                const V Size(1.,1.,M[j]?.39:.86);
                At("Soil",Q,73*j,Size);
                auto* Surface=S.PlotFloor[j].Get();
                if(!Surface->GetStaticMesh()){
                    Surface->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Game/TimeGap/City/Models/SM_DigRamp.SM_DigRamp")));
                }
                if(Surface->GetStaticMesh()){
                    Surface->SetWorldTransform(FTransform(FRotator(0.,Heading+73.*j,0.),B.World(Q),Size),false,nullptr,ETeleportType::TeleportPhysics);
                    Surface->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
                }else UE_LOG(LogTemp,Error,TEXT("CITY_INTERACT_MISSING 39 DigRamp"));
            }
            Mark(Q+V(0,0,3),true,M[j]==2,2.354f);
        }
        for(auto& PS:S.PlayerArray)if(PS&&PS->GetPawn()){
            int U=PS->GetPlayerId();
            if(D.Holders.Contains(U)){
                const int Trial=D.Holders.IndexOfByKey(U);
                auto* Barrow=Hand(U,"Wheelbarrow",{150,0,-85},0,.987,-3.34);
                if(Barrow){
                    S.Fixtures.Add(FName("Cart",Trial+1),Barrow);
                    if(auto* Rolling=At("BarrowTyre",V::ZeroVector)){
                        Rolling->AttachToComponent(Barrow,FAttachmentTransformRules::SnapToTargetIncludingScale);
                        Rolling->SetRelativeLocation({62.6,0,23.9});
                        S.Fixtures.Add(FName("Drumwheel",Trial+1),Rolling);
                    }
                    if(auto* Sample=At("Soil",V::ZeroVector)){
                        Sample->AttachToComponent(Barrow,FAttachmentTransformRules::SnapToTargetIncludingScale);
                        Sample->SetRelativeLocation({2.,0.,91.});
                        Sample->SetRelativeScale3D({.227,.187,.24});
                    }
                }
            }else if(auto* Spade=Hand(U,"Spade",{96,24,-78},0,.92))S.Implements.Add(Spade,Spade->GetRelativeTransform());
        }
        auto* Screen=At("Sieve",{3359,0,144});
        if(D.Stock>0){
            S.Fixtures.Add("Screen",Screen);
            S.Fixtures.Add("Sorting",At("Soil",{3359,0,145},0,V(.413)));
            for(int k=0;k<13;++k)S.Fixtures.Add(FName("Stonefall",k+1),At("Clod",{3359,0,149}));
        }
        Mark({3136,0,9},D.Item>=0&&!D.Stock,D.Stock>0,1.34f);
        Mark({3909,0,9},D.Stage==2,D.Won,1.14f);
        if(D.Won){Spin(At("Amethyst",{4081,0,127}),FRotator(0,26.,0));Lamp({4011,0,209},FColor(189,82,246),73,341);}
        break;
    }
    case 40:{
        int j=0;
        for(auto& PS:S.PlayerArray)if(auto* P=Cast<ACoopPlayerState>(PS.Get());P&&P->Participates){
            double Offset=(j++-(S.ParticipantCount-1)*.5)*92.;
            At(M[32+P->GetPlayerId()%32]?"OptIn1":"OptIn0",{829,Offset,177});
        }
        for(int32 k=0;k<12;++k){
            At(M[k]?"VoteDrop1":"VoteDrop0",{780.7,(k-5.5)*26.3,59.2});
        }
        if(D.Stage){
            Equip("Mop",{112,27,-84});
            for(int k=0;k<12;k++)if(!M[k])At("Boots",{1063.+401*(k/3),429.*(k%3-1),8},47*k-14.);
        }else Mark({706,0,9},true,false,1.23f);
        break;
    }
    }
    GardenSet();
}

void FRoomView::Harbour(){
    if(D.Id==45){
        double H=S.DeckHeight();
        auto* Foot=S.LiftDeck.Get();
        Foot->SetHiddenInGame(true,false);Foot->SetCastShadow(false);
        Foot->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
        Foot->SetCollisionResponseToChannel(ECC_Camera,ECR_Ignore);
        Foot->SetWorldTransform(FTransform(FRotator(0,Heading,0),B.World({1400,0,H-4}),{5.46,8.50,.18}),false,nullptr,ETeleportType::TeleportPhysics);
        auto Bind=[&](UStaticMeshComponent* C){
            if(C)C->AttachToComponent(Foot,FAttachmentTransformRules::KeepWorldTransform);
        };
        Bind(At("LiftCage",{1400,0,H+1.4}));
        for(int s:{-1,1}){
            Bind(Box({1400,411.*s,H+75},{539,24,157},0,true));
            Bind(Box({1141,279.*s,H+71},{22,269,142},0,true));
        }
        if(H>0||D.Stage||D.Speed!=0){
            Bind(At("LiftLatch",{1141,0,H+2}));
            Bind(Box({1141,0,H+75},{24,315,155},0,true));
        }
        Equip("Roller",{33,23,42},0,1.05);
        Shoreside();
        return;
    }
    if(D.Id==46){
        const double Now=S.GetServerWorldTimeSeconds();
        auto& Kit=S.TideDisplay;
        const bool Active=D.Owner>=0, Haul=Tide::Scooping(D,Now);
        const int Handler=Tide::Hand(D,Now);
        if(Active){
            Kit.Rod=Hand(D.Owner,"Rod",{36,22,21},0,.854);
            for(auto& Span:Kit.Line)Span=At("Lead",{1114,-223,163});
        }else At("Rod",Tide::RodPeg(),14);
        if(Handler>=0)Kit.Net=Hand(Handler,"Net",{36,19,19},0,1.018);
        else At("Net",Tide::NetPeg(),-14);
        if(Active||Haul){
            Kit.Prism=At("Catch",{1398,0,51},0,V(.74));
            Spin(Kit.Prism,FRotator(0,61,0));
        }
        Mark({Tide::RodX,Tide::RodY,9},!Active&&D.Next<=Now,D.Won);
        Mark({Tide::NetX,Tide::NetY,9},D.Stage==2,D.Won);
        const int Visible=D.Score-((Haul&&D.Tool==1)?1:0);
        for(int j=0;j<Visible;j++)At("Catch",Tide::Basket(j),j*113.,V(.64+.056*D.Marks[j]),false,36);
        Print({756,-654,119},FString::Printf(TEXT("%d / 6 KG"),D.Stock),31,180,FColor::White);
        if(D.Stage==2)Lamp({1243,28,127},FColor(29,248,225),99,551);
        Shoreside();
    }
}
