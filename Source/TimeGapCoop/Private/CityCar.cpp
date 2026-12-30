#include "CityCar.h"
#include "Facility.h"
#include "CityRig.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Animation/AnimationAsset.h"
#include "Engine/GameInstance.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Camera/CameraTypes.h"
#include "Net/UnrealNetwork.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"

using V=FVector;
namespace {
UStaticMesh* CarPart(FString Key){
    return LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Game/TimeGap/City/Models/SM_%s.SM_%s"),*Key,*Key));
}
}
ACityCar::ACityCar(){
    bReplicates=true;bAlwaysRelevant=true;
    SetReplicateMovement(false);SetNetUpdateFrequency(32.f);SetMinNetUpdateFrequency(20.f);
    PrimaryActorTick.bCanEverTick=true;
    Hull=CreateDefaultSubobject<UBoxComponent>("Envelope");SetRootComponent(Hull);
    Hull->InitBoxExtent(V(177,96,85));Hull->SetCollisionProfileName("BlockAllDynamic");
    Hull->SetCollisionResponseToChannel(ECC_Camera,ECR_Block);Hull->SetGenerateOverlapEvents(false);
    Hull->SetCanEverAffectNavigation(false);Hull->CanCharacterStepUpOn=ECB_No;
    auto part=[&](FName Label,USceneComponent* Parent){
        auto* M=CreateDefaultSubobject<UStaticMeshComponent>(Label);M->SetupAttachment(Parent);
        M->SetMobility(EComponentMobility::Movable);M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        M->SetCanEverAffectNavigation(false);M->SetGenerateOverlapEvents(false);return M;
    };
    Carriage=part("Coach",Hull);Carriage->SetRelativeLocation(V(0,0,-105));
    for(int i=0;i<4;i++){
        auto* W=part(*FString::Printf(TEXT("Tire%d"),i),Hull);
        W->SetRelativeLocation(V(i<2?116.1:-116.1,i%2?81.5:-81.5,-64.3));W->SetRelativeScale3D(V(1.134,1.117,1.134));Wheels.Add(W);
        auto* P=part(*FString::Printf(TEXT("Rider%d"),i),Carriage);P->SetRelativeLocation(RiderPoint(i));
        P->SetVisibility(false);Riders.Add(P);
        auto* Belt=part(*FString::Printf(TEXT("Sash%d"),i),Carriage);
        Belt->SetRelativeLocation(RiderPoint(i));Belt->SetVisibility(false);Harness.Add(Belt);
    }
    SunCap=part("Roof",Carriage);
    Spindle=part("GarageHead",Hull);
    Spindle->SetAbsolute(true,true,false);
    MagneticHead=part("GarageMagnet",Spindle);
    Pistons=part("GarageRods",Spindle);
    StopLights=part("TailBrake",Carriage);
    ReverseLights=part("TailReverse",Carriage);
    Indicator=part("TailSignal",Carriage);
    for(auto* M:{StopLights.Get(),ReverseLights.Get(),Indicator.Get()}){M->SetVisibility(false);M->SetCastShadow(false);}
    Helm=part("Helm",Carriage);
    Helm->SetRelativeLocationAndRotation(V(69.2,-38.2,122.4),FRotator(-26,0,0));
    Seats.Init(-1,4);
}
V ACityCar::RiderPoint(int I)const{return V(I<2?38.6:-45.6,I%2?38.2:-38.2,71.8);}
void ACityCar::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps)const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ACityCar,Seats);DOREPLIFETIME(ACityCar,Motion);DOREPLIFETIME(ACityCar,Berth);
}
void ACityCar::BeginPlay(){
    Super::BeginPlay();
    Carriage->SetStaticMesh(CarPart("ShuttleOpen"));
    SunCap->SetStaticMesh(CarPart("SunCap"));
    Spindle->SetStaticMesh(CarPart("SunSpindle"));
    MagneticHead->SetStaticMesh(CarPart("SunLatch"));
    Pistons->SetStaticMesh(CarPart("SunPistons"));
    for(int32 Slot=0;Slot<Carriage->GetNumMaterials();++Slot){
        if(auto* Surface=Carriage->GetMaterial(Slot);Surface&&Surface->GetFName()==TEXT("M_MotorPaint")){
            FinishMID=Carriage->CreateDynamicMaterialInstance(Slot,Surface);break;
        }
    }
    if(FinishMID)for(int32 Slot=0;Slot<SunCap->GetNumMaterials();++Slot)
        if(auto* Surface=SunCap->GetMaterial(Slot);Surface&&Surface->GetFName()==TEXT("M_MotorPaint"))SunCap->SetMaterial(Slot,FinishMID);
    Helm->SetStaticMesh(CarPart("ShuttleHelm"));
    StopLights->SetStaticMesh(CarPart("BrakePair"));
    ReverseLights->SetStaticMesh(CarPart("BackPair"));
    Indicator->SetStaticMesh(CarPart("TurnAmber"));
    for(int i=0;i<4;i++){
        Riders[i]->SetStaticMesh(CarPart(i==0?"Pilot":"Crew"));
        Wheels[i]->SetStaticMesh(CarPart("RoadWheel"));
        auto* Folded=CarPart(i%2?"ParkHarnessR":"ParkHarnessL");
        Harness[i]->SetStaticMesh(Folded);Harness[i]->SetVisibility(Folded!=nullptr);
    }
    SpawnPoint=GetActorLocation();SpawnAngle=GetActorRotation().Yaw;
    if(HasAuthority()){Berth.Slot=SpawnPoint;Motion.Generation=1;Snapshot();}
    UpdateCanopy();
}
int32 ACityCar::SeatIndex(const APlayerState* Passenger)const{
    return Passenger?Seats.IndexOfByKey(Passenger->GetPlayerId()):INDEX_NONE;
}
int ACityCar::Count()const{int Sum=0;for(int32 ID:Seats)Sum+=ID>=0;return Sum;}
void ACityCar::Dock(V P,float Yaw){
    if(!HasAuthority()||Count())return;
    if(P.Equals(Berth.Slot,1.)){Berth.Raised=false;Berth.Switched=-100.;}
    ++Motion.Generation;Motion.Speed=Motion.Steer=WheelIn=GasIn=0;Stop=true;Motion.CrewBrake=false;
    BodyRoll=BodyPitch=FilteredAccel=PreviousSpeed=0;
    Carriage->SetRelativeLocationAndRotation(V(0,0,-105),FRotator::ZeroRotator);
    RoadPitch=RoadRoll=0.f;
    for(int I=0;I<4;++I)Wheels[I]->SetRelativeLocation({I<2?116.1:-116.1,I%2?81.5:-81.5,-64.3});
    SetActorLocationAndRotation(P,FRotator(0,Yaw,0),false,nullptr,ETeleportType::TeleportPhysics);
    Snapshot();ForceNetUpdate();
}
bool ACityCar::Board(AFacilityController* C){
    if(!HasAuthority()||!C||!C->PlayerState||Seats.Num()!=4||FMath::Abs(Motion.Speed)>70.f)return false;
    auto* P=Cast<ACoopCharacter>(C->GetPawn());
    auto* S=GetWorld()->GetGameState<AFacilityState>();
    if(!P||!S||!S->InTown()||!C->GetPlayerState<ACoopPlayerState>()->Participates||S->InCar(C->PlayerState))return false;
    int I=Seats.IndexOfByKey(-1);if(I<0||FVector::Dist(GetActorLocation(),P->GetActorLocation())>355)return false;
    FCollisionQueryParams Ray(SCENE_QUERY_STAT(CarEnter),false,this);Ray.AddIgnoredActor(P);
    for(APlayerState* PS:S->PlayerArray)if(PS&&PS->GetPawn())Ray.AddIgnoredActor(PS->GetPawn());
    if(GetWorld()->LineTraceTestByChannel(P->GetActorLocation(),GetActorLocation(),ECC_Visibility,Ray))return false;
    Seats[I]=C->PlayerState->GetPlayerId();P->SetInVehicle(true);
    P->AttachToActor(this,FAttachmentTransformRules::SnapToTargetNotIncludingScale);
    P->SetActorRelativeLocation(RiderPoint(I)-V(0,0,50));P->ForceNetUpdate();
    C->ClientSetRotation(FRotator(-12,GetActorRotation().Yaw,0),true);
    UE_LOG(LogTemp,Display,TEXT("CITY_BOARD player=%d slot=%d car=%s"),Seats[I],I,*GetName());
    ForceNetUpdate();return true;
}
bool ACityCar::ExitSeat(AFacilityController* C,bool Forced){
    if(!HasAuthority()||!C)return false;
    const int I=SeatIndex(C->PlayerState);
    if(I<0||(!Forced&&FMath::Abs(Motion.Speed)>85))return false;
    V Out=GetActorLocation();bool Ok=Forced;
    auto* P=Cast<ACoopCharacter>(C->GetPawn());
    if(P&&!Forced){
        FCollisionQueryParams Ray(SCENE_QUERY_STAT(CarExit),false,this);Ray.AddIgnoredActor(P);
        for(int k=0;k<10&&!Ok;++k){
            double Side=(I%2?1:-1)*(k%2? -1:1);
            V Base=GetActorTransform().TransformPosition(V(k>=8?-272.:(I<2?45.:-45.)+(k/2==2?-96.:k/2==3?96.:0.),Side*(k>=8?51.:k/2==1?237.:171.),0));
            FHitResult Hit;
            if(GetWorld()->LineTraceSingleByChannel(Hit,Base+V(0,0,80),Base-V(0,0,202),ECC_Visibility,Ray)&&Hit.ImpactNormal.Z>.79){
                V Pos=Hit.Location+V(0,0,94);
                if(!GetWorld()->OverlapBlockingTestByChannel(Pos,FQuat::Identity,ECC_Pawn,FCollisionShape::MakeCapsule(36,90),Ray)
                  &&!GetWorld()->LineTraceTestByChannel(GetActorLocation(),Pos,ECC_Visibility,Ray)){Out=Pos;Ok=true;}
            }
        }
    }
    if(!Ok)return false;
    UE_LOG(LogTemp,Display,TEXT("CITY_EXIT player=%d slot=%d forced=%d car=%s"),Seats[I],I,Forced,*GetName());
    Seats[I]=-1;
    if(I==0){Motion.Speed=WheelIn=GasIn=0;Stop=true;Motion.CrewBrake=false;}
    if(P){
        P->SetInVehicle(false);P->SetActorLocationAndRotation(Out,GetActorRotation(),false,nullptr,ETeleportType::TeleportPhysics);
        P->ForceNetUpdate();
    }
    Snapshot();ForceNetUpdate();return true;
}
void ACityCar::Control(AFacilityController* C,float Gas,float Wheel,bool Brake){
    if(!HasAuthority()||!C||SeatIndex(C->PlayerState)!=0||!FMath::IsFinite(Gas)||!FMath::IsFinite(Wheel))return;
    if(Lifting()){GasIn=WheelIn=0;Stop=true;return;}
    GasIn=FMath::Clamp(Gas,-1.f,1.f);WheelIn=FMath::Clamp(Wheel,-1.f,1.f);Stop=Brake;LastInput=GetWorld()->GetTimeSeconds();
}
void ACityCar::Snapshot(){
    Motion.P=GetActorLocation();Motion.Angle=GetActorRotation().Yaw;
    Motion.BrakeLamp=Seats.IsValidIndex(0)&&Seats[0]>=0&&(Stop||Motion.CrewBrake||Motion.Speed*GasIn<-35.f);
}
void ACityCar::Advance(float Dt){
    if(Seats.Num()!=4||Seats[0]<0||GetWorld()->GetTimeSeconds()-LastInput>.4){Stop=true;WheelIn=GasIn=0;}
    Motion.CrewBrake=false;
    if(Motion.Speed==0&&FMath::Abs(Motion.Steer)<.01&&GasIn==0&&WheelIn==0){
        Motion.BrakeLamp=Stop&&Seats.IsValidIndex(0)&&Seats[0]>=0;return;
    }
    float DriverMax=1550;
    float Aim=Stop?0.f:GasIn*(GasIn>0?DriverMax:570.f);
    float Accel=Stop?1780.f:GasIn*Motion.Speed<0?1200.f:FMath::Abs(GasIn)<.01?530.f:630.f;
    // Predict the braking distance from the back face of the chassis. Only people on foot trigger the stop.
    if((Aim<0.f||Motion.Speed<0.f)&&Aim<=0.f){
        const V Forward=GetActorForwardVector();
        const V Start=GetActorLocation()-173.*Forward-V(0.,0.,25.);
        FCollisionQueryParams Query(SCENE_QUERY_STAT(CityCrewStop),false,this);
        FHitResult Crew;
        if(GetWorld()->SweepSingleByObjectType(Crew,Start,Start-Forward*252.,GetActorQuat(),
           FCollisionObjectQueryParams(ECC_Pawn),FCollisionShape::MakeBox(V(4.,103.,65.)),Query)
           &&Cast<ACoopCharacter>(Crew.GetActor())){
            const float Limit=FMath::Sqrt(2.f*1320.f*FMath::Max(0.f,Crew.Distance-86.f));
            Motion.CrewBrake=(Aim<-Limit||Motion.Speed<-Limit);
            if(Motion.CrewBrake){
                Aim=FMath::Max(Aim,-Limit);
                Accel=1870.f;
            }
        }
    }
    Motion.Speed=FMath::FInterpConstantTo(Motion.Speed,Aim,Dt,Accel);
    Motion.Steer=FMath::FInterpConstantTo(Motion.Steer,WheelIn,Dt,4.6f);
    const float SteeringAngle=AxleDegrees();
    double Radians=Motion.Speed*Dt*FMath::Tan(FMath::DegreesToRadians(SteeringAngle))/232.2;
    FRotator Desired(0,Motion.Angle+FMath::RadiansToDegrees(Radians),0);
    V Step=FRotator(0,Motion.Angle+FMath::RadiansToDegrees(Radians)*.5,0).Vector()*Motion.Speed*Dt;
    FHitResult Impact;
    auto Pos=GetActorLocation();
    FCollisionQueryParams Q(SCENE_QUERY_STAT(DriveRoad),false,this);
    FHitResult Floor;
    if(!GetWorld()->LineTraceSingleByChannel(Floor,Pos+Step+V(0,0,15),Pos+Step-V(0,0,177),ECC_WorldStatic,Q)
        ||Floor.ImpactNormal.Z<.74||Floor.Location.Z<Pos.Z-135){
        Motion.Speed=0;Snapshot();return;
    }
    Step.Z=FMath::Clamp(Floor.Location.Z+105-Pos.Z,-9.,9.);
    if(GetWorld()->OverlapBlockingTestByChannel(Pos,Desired.Quaternion(),ECC_WorldDynamic,FCollisionShape::MakeBox(V(176,95,84)),Q))Desired=GetActorRotation();
    Hull->MoveComponent(Step,Desired,true,&Impact);
    if(Impact.bBlockingHit){
        V Slide=V::VectorPlaneProject(Step*(1-Impact.Time),Impact.Normal);Slide.Z=0;
        if(Slide.SizeSquared2D()>.25)Hull->MoveComponent(Slide,GetActorRotation(),true);
        Motion.Speed*=FMath::Clamp(float(1.0-FMath::Abs(Step.GetSafeNormal()|Impact.Normal)*1.4),0.f,.88f);
    }
    Snapshot();
}
void ACityCar::ReceiveDrive(){
    RepTime=GetWorld()->GetTimeSeconds();
    LastP=GetActorLocation();
    if(KnownGeneration!=Motion.Generation||V::DistSquared(LastP,Motion.P)>FMath::Square(600.)){
        SetActorLocationAndRotation(Motion.P,FRotator(0,Motion.Angle,0),false,nullptr,ETeleportType::TeleportPhysics);
        KnownGeneration=Motion.Generation;
    }
}
float ACityCar::SurveyWheels(){
    // Sample each tread independently. Keep the collision envelope upright for the authoritative sweep.
    const FTransform Chassis=GetActorTransform();
    double H[4]={0.,0.,0.,0.};
    double Lift[4]={0.,0.,0.,0.};
    bool Meets[4]={false,false,false,false};
    FCollisionQueryParams Rays(SCENE_QUERY_STAT(CitySuspension),false,this);
    GroundedTires=0;TireGap=0;
    constexpr double Radius=35.8426058412*1.134;
    for(int I=0;I<4;I++){
        const V Probe=Chassis.TransformPosition({I<2?116.1:-116.1,I%2?81.5:-81.5,-105.});
        FHitResult Ground;
        if(GetWorld()->LineTraceSingleByObjectType(Ground,Probe+V(0.,0.,46.),Probe-V(0.,0.,43.),
            FCollisionObjectQueryParams(ECC_WorldStatic),Rays)&&Ground.ImpactNormal.Z>.895){
            H[I]=Ground.ImpactPoint.Z-Probe.Z;
            Lift[I]=Radius/Ground.ImpactNormal.Z;
            ++GroundedTires;Meets[I]=true;
        }else Lift[I]=Radius;
        const double LocalZ=-105.+H[I]+Lift[I];
        Wheels[I]->SetRelativeLocation(V(I<2?116.1:-116.1,I%2?81.5:-81.5,LocalZ));
        if(Meets[I]){
            const double D=FVector::DotProduct(Wheels[I]->GetComponentLocation()-Ground.ImpactPoint,Ground.ImpactNormal);
            TireGap=FMath::Max(TireGap,(float)FMath::Abs(D-Radius));
        }
    }
    const double Z=(H[0]+H[1]+H[2]+H[3])*.25;
    RoadPitch=FMath::Clamp(float(FMath::RadiansToDegrees(FMath::Atan2((H[0]+H[1]-H[2]-H[3])*.5,232.2))),-10.f,10.f);
    RoadRoll=FMath::Clamp(float(FMath::RadiansToDegrees(FMath::Atan2((H[0]+H[2]-H[1]-H[3])*.5,163.))),-10.f,10.f);
    return float(Z);
}
void ACityCar::UpdateLights(bool Braking,bool Backing,float Wheel,double ServerTime){
    const bool Blink=FMath::Abs(Wheel)>.462f&&FMath::Fmod(ServerTime,.786)<.419;
    if(Braking!=StopLights->IsVisible())StopLights->SetVisibility(Braking);
    if(Backing!=ReverseLights->IsVisible())ReverseLights->SetVisibility(Backing);
    if(Blink)Indicator->SetRelativeScale3D({1.,Wheel<0?-1.:1.,1.});
    if(Blink!=Indicator->IsVisible())Indicator->SetVisibility(Blink);
}
void ACityCar::SyncModel(float Dt){
    RollAngle=FMath::Fmod(RollAngle-FMath::RadiansToDegrees(Motion.Speed*Dt/40.7f),360.f);
    float Lean=Motion.Steer*FMath::Clamp(Motion.Speed/700.f,-1.f,1.f);
    const float Accel=FMath::Clamp((Motion.Speed-PreviousSpeed)/FMath::Max(Dt,.004f),-2000.f,2000.f);
    PreviousSpeed=Motion.Speed;
    FilteredAccel=FMath::Lerp(FilteredAccel,Accel,1.f-FMath::Exp(-12.f*Dt));
    BodyPitch=FMath::Lerp(BodyPitch,FMath::Clamp(FilteredAccel*.00108f,-1.28f,.96f),1.f-FMath::Exp(-9.f*Dt));
    BodyRoll=FMath::Lerp(BodyRoll,-Lean*2.15f,1.f-FMath::Exp(-10.f*Dt));
    const float GroundZ=SurveyWheels();
    const FRotator Ground(RoadPitch,0,RoadRoll);
    const FRotator Tilt(BodyPitch+RoadPitch,0,BodyRoll+RoadRoll);
    const V Hinge(0,0,80);
    Carriage->SetRelativeLocationAndRotation(V(0,0,-105+GroundZ)+Ground.RotateVector(Hinge)-Tilt.RotateVector(Hinge),Tilt);
    Helm->SetRelativeRotation(FRotator(-26,0,Motion.Steer*36.));
    auto* S=GetWorld()->GetGameState<AFacilityState>();
    for(int i=0;i<4;i++){
        Wheels[i]->SetRelativeRotation(FRotator(RollAngle,i<2?AxleDegrees():0.,0));
        const bool Occupied=Seats.IsValidIndex(i)&&Seats[i]>=0;
        int Model=INDEX_NONE;bool Helmet=true;
        if(Occupied&&S){
            for(auto& Player:S->PlayerArray)if(Player&&Player->GetPlayerId()==Seats[i]){
                if(auto* PS=Cast<ACoopPlayerState>(Player)){Model=PS->Preset;Helmet=PS->CityHelmet;}
                break;
            }
        }
        Dress(i,Model,Helmet);
        Riders[i]->SetVisibility(Occupied&&!Uniforms[i]);
    }
}
void ACityCar::Tick(float Dt){
    Super::Tick(Dt);
    if(auto* City=GetWorld()->GetGameState<AFacilityState>();City&&LastShow!=City->Showcase&&FinishMID){
        const FLinearColor Coats[]={FLinearColor(0,0,0),FLinearColor(.011f,.572f,.531f),
            FLinearColor(.918f,.081f,.042f),FLinearColor(.947f,.875f,.718f)};
        LastShow=FMath::Clamp(City->Showcase,0,3);
        FinishMID->SetVectorParameterValue(TEXT("FleetColor"),Coats[LastShow]);
    }
    if(HasAuthority()){
        float Remain=FMath::Min(Dt,.15f);while(Remain>.0001f){float H=FMath::Min(.018f,Remain);Advance(H);Remain-=H;}
    }else if(KnownGeneration>=0){
        double Ahead=FMath::Clamp(GetWorld()->GetTimeSeconds()-RepTime,0.,.08);
        FRotator Target(0,Motion.Angle,0);
        V End=Motion.P+Target.Vector()*Motion.Speed*Ahead;
        SetActorLocationAndRotation(FMath::VInterpTo(GetActorLocation(),End,Dt,21.f),FMath::RInterpTo(GetActorRotation(),Target,Dt,18.f));
    }
#if WITH_EDITOR && !UE_BUILD_SHIPPING
    if(ShowingCrew){UpdateCanopy();return;}
#endif
    if(Count()||FMath::Abs(BodyRoll)+FMath::Abs(BodyPitch)>.002f||Uniforms[0]||Uniforms[1]||Uniforms[2]||Uniforms[3]||FMath::Abs(Motion.Speed)>.01||Riders.ContainsByPredicate([](const auto& P){return P&&P->IsVisible();}))SyncModel(Dt);
    UpdateCanopy();
    const bool Active=Seats.IsValidIndex(0)&&Seats[0]>=0;
    auto* Time=GetWorld()->GetGameState();
    UpdateLights(Active&&Motion.BrakeLamp,Active&&Motion.Speed<-5.f,Active?Motion.Steer:0.f,Time?Time->GetServerWorldTimeSeconds():0.);
    if(!Count())HasCamera=false;
    if(Active||ParkingActive)UpdateParkingView();
}
void ACityCar::CalcCamera(float Dt,FMinimalViewInfo& Out){
    const V P=GetActorLocation()+V(0,0,74);
    const float Yaw=GetActorRotation().Yaw;
    auto* C=GetWorld()->GetFirstPlayerController();
    const int Seat=C?SeatIndex(C->PlayerState):0;
    const bool Guest=Seat>0;
    auto* PC=Cast<AFacilityController>(C);
    const int View=PC?PC->DriverCamera:0;
    if(Seat>=0&&Seat<4&&View==1){
        // Rear passengers lean into the gap between the front headrests.
        const bool Rear=Seat>=2;
        const double Inward=Rear?34.01:1.54;
        const FVector Eye=RiderPoint(Seat)+FVector(Rear?55.38:25.,Seat%2?-Inward:Inward,Rear?86.4:80.7);
        const double Offset=C&&C->IsInputKeyDown(EKeys::RightMouseButton)?FMath::Clamp(FRotator::NormalizeAxis(C->GetControlRotation().Yaw-Yaw),-68.,68.):0.;
        Out.Location=Carriage->GetComponentTransform().TransformPosition(Eye);
        Out.Rotation=FRotator((Rear?-5.7:-6.5)+RoadPitch*.92,Yaw+Offset+(Rear?(Seat==2?3.5:-3.5):0.),RoadRoll*.61);Out.FOV=Rear?94.f:96.f;
        HasCamera=false;return;
    }
    if(Seat>=0&&View==2){
        const FRotator Cam(-7.8,Yaw+162.,0);
        const V Origin=GetActorLocation()+V(0,0,20);
        V End=Origin-Cam.Vector()*485.;
        FHitResult Hit;FCollisionQueryParams Check(SCENE_QUERY_STAT(CarFrontCamera),false,this);
        if(GetWorld()->SweepSingleByChannel(Hit,Origin,End,FQuat::Identity,ECC_Camera,FCollisionShape::MakeSphere(16),Check))End=Hit.Location;
        Out.Location=End;Out.Rotation=Cam;Out.FOV=59;
        HasCamera=false;return;
    }
    const float Side=Guest?(Seat==2?1.f:-1.f):0;
    float Want=Yaw+Side*(Seat==1?12.f:18.f);
    if(C&&C->IsInputKeyDown(EKeys::RightMouseButton))Want=C->GetControlRotation().Yaw;
    if(!HasCamera){HasCamera=true;LookYaw=Want;}
    LookYaw=FMath::FixedTurn(LookYaw,Want,Dt*(FMath::Abs(FRotator::NormalizeAxis(Want-LookYaw))*9.f+15.f));
    FRotator R((Guest?-10.5:-14.)+RoadPitch*.68,LookYaw,0);
    V Goal=P-R.Vector()*((Guest?587:660)+FMath::Abs(Motion.Speed)*.064);
    FHitResult Hit;FCollisionQueryParams Q(SCENE_QUERY_STAT(CarCamera),false,this);
    if(GetWorld()->SweepSingleByChannel(Hit,P,Goal,FQuat::Identity,ECC_Camera,FCollisionShape::MakeSphere(17),Q))Goal=Hit.Location;
    Out.Location=Goal;Out.Rotation=R;Out.FOV=82+FMath::Abs(Motion.Speed)*.0042;
}

void ACityCar::Dress(int32 Index,int32 Model,bool Helmet){
    if(GetNetMode()==NM_DedicatedServer)return;
    if(Model!=LastPalette[Index]){
        Harness[Index]->SetVisibility(false);
        if(Uniforms[Index]){Uniforms[Index]->DestroyComponent();Uniforms[Index]=nullptr;}
        if(Drivers[Index]){Drivers[Index]->DestroyComponent();Drivers[Index]=nullptr;}
        LastPalette[Index]=INDEX_NONE;
        if(Model==INDEX_NONE){
            auto* Folded=CarPart(Index%2?"ParkHarnessR":"ParkHarnessL");
            Harness[Index]->SetStaticMesh(Folded);Harness[Index]->SetVisibility(Folded!=nullptr);return;
        }
        auto* GI=GetGameInstance<UCoopGameInstance>();
        if(!GI||!GI->Appearances.IsValidIndex(Model))return;
        const auto& Def=GI->Appearances[Model];
        if(!Def.Mesh||!Def.Idle)return;
        auto* Body=NewObject<USkeletalMeshComponent>(this);
        Drivers[Index]=Body;
        Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Body->SetGenerateOverlapEvents(false);Body->SetCanEverAffectNavigation(false);
        Body->SetupAttachment(Carriage);
        Body->SetSkeletalMeshAsset(Def.Mesh);
        Body->SetRelativeLocationAndRotation(RiderPoint(Index)-V(0,0,82),FRotator(0,-90,0));
        double Size=Model==3?.906:Model==7?.924:.974;
        Body->SetRelativeScale3D(V(Size));
        Body->RegisterComponent();Body->PlayAnimation(Def.Idle,true);
        if(auto* Kit=UCityRig::Fit(Body,Model)){
            Kit->Seat=Index;
            Kit->AddTickPrerequisiteActor(this);
            Uniforms[Index]=Kit;
            const FString Name=FString::Printf(TEXT("Harness%02d%s"),Model+1,Index%2?TEXT("R"):TEXT("L"));
            auto* Mesh=CarPart(Name);
            Harness[Index]->SetStaticMesh(Mesh);Harness[Index]->SetVisibility(Mesh!=nullptr);
        }
        LastPalette[Index]=Model;
    }
    if(Uniforms[Index])Uniforms[Index]->Helmet=Helmet;
}
#if WITH_EDITOR && !UE_BUILD_SHIPPING
void ACityCar::SeatPreview(int32 First,float Steering,bool Sunshine){
    ShowingCrew=First>=0||Sunshine;
    Berth.Raised=Sunshine;Berth.Switched=-100.;
    UpdateCanopy();
    UpdateLights(false,false,0.f,0.);
    Helm->SetRelativeRotation(FRotator(-26,0,Steering*36.));
    for(int i=0;i<4;i++){
        Dress(i,First<0?INDEX_NONE:(First+i)%10,true);
        Riders[i]->SetVisibility(false);
        Wheels[i]->SetRelativeRotation(FRotator(0,i<2?Steering*28.:0.,0));
    }
}
#endif
