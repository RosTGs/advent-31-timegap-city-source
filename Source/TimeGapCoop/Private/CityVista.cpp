#include "CityVista.h"
#include "Facility.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Net/UnrealNetwork.h"

using V=FVector;
namespace {
UStaticMesh* GlassCar(const TCHAR* Name){
    return LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Game/TimeGap/City/Models/SM_%s.SM_%s"),Name,Name));
}
}
ACityVista::ACityVista(){
    bReplicates=true;bAlwaysRelevant=true;
    SetReplicateMovement(false);SetNetUpdateFrequency(10.f);
    PrimaryActorTick.bCanEverTick=true;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("TowerOrigin")));
    RootComponent->SetMobility(EComponentMobility::Movable);
    auto Block=[&](FName Key,V Extent){
        auto* Comp=CreateDefaultSubobject<UBoxComponent>(Key);
        Comp->SetupAttachment(RootComponent);
        Comp->InitBoxExtent(Extent);Comp->SetMobility(EComponentMobility::Movable);
        Comp->SetCollisionProfileName("BlockAllDynamic");Comp->SetGenerateOverlapEvents(false);
        Comp->SetCanEverAffectNavigation(false);
        return Comp;
    };
    auto Mesh=[&](FName Key,USceneComponent* Parent){
        auto* Comp=CreateDefaultSubobject<UStaticMeshComponent>(Key);
        Comp->SetupAttachment(Parent);
        Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Comp->SetCanEverAffectNavigation(false);Comp->SetGenerateOverlapEvents(false);
        Comp->SetMobility(EComponentMobility::Movable);
        return Comp;
    };
    Floor=Block("Carrier",V(224,254,18));
    Cabin=Mesh("Pod",Floor);Cabin->SetRelativeLocation(V(0,0,18));
    for(int i=0;i<4;i++){
        auto* Gate=Block(*FString::Printf(TEXT("Interlock%d"),i),V(9,223,146));
        Gate->SetCollisionResponseToChannel(ECC_Camera,ECR_Ignore);
        Gate->CanCharacterStepUpOn=ECB_No;
        auto* Art=Mesh(*FString::Printf(TEXT("Glass%d"),i),Gate);
        Art->SetRelativeLocation({0,0,-146});
        Barriers.Add(Gate);Panels.Add(Art);
    }
}
void ACityVista::BeginPlay(){
    Super::BeginPlay();
    Cabin->SetStaticMesh(GlassCar(TEXT("VistaCar")));
    auto* Pane=GlassCar(TEXT("VistaGate"));
    for(auto& Glass:Panels)Glass->SetStaticMesh(Pane);
    Refresh(Trip.Upper?Rise:0.);
}
void ACityVista::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Props)const{
    Super::GetLifetimeReplicatedProps(Props);
    TArray<FLifetimeProperty>& OutLifetimeProps=Props;
    DOREPLIFETIME(ACityVista,Trip);
}
FCityAddress ACityVista::Address(){
    FCityAddress D;
    D.Label=TEXT("Обзорная башня");D.Number=RouteID;
    D.Stop=275;D.Other=276;D.Road=Park();D.Heading=Azimuth;
    D.Counter=D.Stand=Origin();
    D.Trail.Add(Origin()+FRotator(0,Azimuth,0).Vector()*440.);
    D.Trail.Add(Origin());
    return D;
}
double ACityVista::CabinZ()const{return Floor->GetComponentLocation().Z+18.;}
double ACityVista::Travel(double Now)const{
    if(!Trip.Moving)return Trip.Upper?Rise:0.;
    double T=FMath::Clamp((Now-Trip.Leave)/FMath::Max(.1,Trip.Arrive-Trip.Leave),0.,1.);
    const double Edge=.16,Gain=1./(1.-Edge);
    if(T<Edge)T=T*T*Gain/(2.*Edge);
    else if(T>1.-Edge)T=1.-(1.-T)*(1.-T)*Gain/(2.*Edge);
    else T=Gain*(T-.5*Edge);
    return Rise*(Trip.Upper?T:1.-T);
}
void ACityVista::Refresh(double Z){
    Floor->SetRelativeLocation({0.,0.,Z-18.},false,nullptr,ETeleportType::TeleportPhysics);
    for(int i=0;i<4;i++){
        const bool Top=(i&1)!=0,Static=i>=2;
        bool Closed=Trip.Moving||Top!=Trip.Upper;
        const double H=Static?(Top?Rise:0.):Z;
        if(Static&&FMath::Abs(H-Z)<140.)Closed=false;
        auto* Gate=Barriers[i].Get();
        const double X=(Top?-1.:1.)*(Static?238.:211.);
        Gate->SetRelativeLocation(V(X,0,H+146.),false,nullptr,ETeleportType::TeleportPhysics);
        const auto Mode=Closed?ECollisionEnabled::QueryAndPhysics:ECollisionEnabled::NoCollision;
        if(Gate->GetCollisionEnabled()!=Mode)Gate->SetCollisionEnabled(Mode);
        Panels[i]->SetHiddenInGame(!Closed);
    }
}
bool ACityVista::OnDeck(V L)const{
    return FMath::Abs(L.X)<184.&&FMath::Abs(L.Y)<207.&&FMath::Abs(L.Z-92.-(Trip.Upper?Rise:0.))<35.;
}
int ACityVista::CallFrom(V L)const{
    if(L.X>=204.&&L.X<561.&&FMath::Abs(L.Y)<246.&&FMath::Abs(L.Z-92.)<84.)return 0;
    if(L.X<=-204.&&L.X>-606.&&FMath::Abs(L.Y)<244.&&FMath::Abs(L.Z-Rise-92.)<84.)return 1;
    return INDEX_NONE;
}
int32 ACityVista::Viewpoint(V Point){
    const V Offset=Point-Centre();
    if(FMath::Abs(Offset.Z-92.)>82.)return INDEX_NONE;
    for(int j=0;j<4;j++){
        const V Device=FRotator(0,180+j*90,0).Vector()*2001.;
        if(V::Dist2D(Device,Offset)<222.)return j;
    }
    return INDEX_NONE;
}
V ACityVista::Focus(int32 J){
    const V Dest[4]={V(-28295.,-21860.,5430.),V(38000.,-34100.,1190.),V(72900.,-10000.,530.),V(45660.,28000.,1430.)};
    return Dest[FMath::Clamp(J,0,3)];
}
FString ACityVista::Caption(int32 J){
    const TCHAR* Labels[4]={TEXT("Арки академии"),TEXT("Северный пролив"),TEXT("Восточный мыс"),TEXT("Бухта призм")};
    return Labels[FMath::Clamp(J,0,3)];
}
FString ACityVista::Guide(V P)const{
    const V L=GetActorTransform().InverseTransformPosition(P);
    const int View=Viewpoint(P);
    if(View>=0)return TEXT("E   Бинокль     •     ")+Caption(View);
    if(Trip.Moving&&FMath::Abs(L.Z+Origin().Z-CabinZ()-92.)<135&&FMath::Abs(L.X)<228&&FMath::Abs(L.Y)<239)
        return FString::Printf(TEXT("Обзорная башня     •     %.1f м     •     %s"),CabinZ()*.01,Trip.Upper?TEXT("Подъём"):TEXT("Спуск"));
    if(!Trip.Moving&&OnDeck(L))return Trip.Upper?TEXT("E   Спуститься к машине    •    Все в кабине поедут вместе"):TEXT("E   Подъём на 105 м    •    Все в кабине поедут вместе");
    const int Side=CallFrom(L);
    if(Side>=0){
        if(Trip.Moving)return TEXT("Кабина в пути    •    Дождитесь остановки");
        if(Side!=int(Trip.Upper))return TEXT("E   Вызвать кабину на этот этаж");
        return TEXT("Зайдите в кабину    •    E   Начать поездку");
    }
    if(FMath::Abs(P.Z-10630.)<163.&&V::Dist2D(P,Centre())<2460.)return TEXT("Круговая галерея    •    Подойдите к биноклю на перилах");
    return {};
}

bool ACityVista::Operate(AFacilityController* C){
    auto* City=GetWorld()->GetGameState<AFacilityState>();
    if(!HasAuthority()||!City||!City->InTown()||!C||!C->GetPawn()||!C->PlayerState||City->InCar(C->PlayerState))return false;
    const auto Pose=GetActorTransform();
    const V Here=Pose.InverseTransformPosition(C->GetPawn()->GetActorLocation());
    const int Side=CallFrom(Here);
    if(Trip.Moving)return FMath::Abs(Here.X)<320&&FMath::Abs(Here.Y)<280;
    const bool Calling=Side>=0&&Side!=int(Trip.Upper);
    if(!OnDeck(Here)&&!Calling)return false;
    FVistaTrip Next;
    for(auto& P:City->PlayerArray){
        auto* PS=Cast<ACoopPlayerState>(P);
        if(!PS||!PS->Participates||!P->GetPawn()||City->InCar(P))continue;
        V Q=Pose.InverseTransformPosition(P->GetPawn()->GetActorLocation());
        if(FMath::Abs(Q.Y)>253||FMath::Abs(Q.X)>282)continue;
        if(OnDeck(Q)){
            Q.Z=92.;
            Next.Crew.Add(P->GetPlayerId());Next.Slots.Add(FVector_NetQuantize10(Q));
        }else if(FMath::Abs(Q.Z-92.-(Trip.Upper?Rise:0.))<266.){
            City->D.Notice=TEXT("Освободите порог или зайдите в центр кабины");return true;
        }
    }
    if(!Calling&&Next.Crew.IsEmpty())return false;
    const double T=City->GetServerWorldTimeSeconds();
    Next.Epoch=City->D.Epoch;Next.Generation=Trip.Generation+1;
    Next.Moving=true;Next.Upper=!Trip.Upper;
    Next.Leave=T+.64;Next.Arrive=Next.Leave+11.42;
    Trip=MoveTemp(Next);
    City->D.Notice=Calling?TEXT("Кабина вызвана"):Trip.Upper?TEXT("К смотровой площадке"):TEXT("К воротам сада");
    Place(City,Travel(T),false);
    ForceNetUpdate();
    UE_LOG(LogTemp,Display,TEXT("CITY_VISTA depart=%d up=%d passengers=%d call=%d"),Trip.Generation,Trip.Upper,Trip.Crew.Num(),Calling);
    return true;
}
void ACityVista::Place(AFacilityState* City,double Height,bool Finish){
    const auto Pose=GetActorTransform();
    for(auto& P:City->PlayerArray)if(P){
        const int Index=Trip.Crew.IndexOfByKey(P->GetPlayerId());
        if(!Trip.Slots.IsValidIndex(Index))continue;
        auto* R=Cast<ACoopCharacter>(P->GetPawn());if(!R)continue;
        auto* Move=R->GetCharacterMovement();
        if(HasAuthority()||R->IsLocallyControlled()){
            if(Move->MovementMode!=MOVE_None&&!Finish){
                R->SetBase(static_cast<FMovementBaseInterfaceData*>(nullptr));
                Move->StopMovementImmediately();Move->DisableMovement();
            }
            if(!HasAuthority())Seated=R;
        }
        const auto Target=Pose.TransformPosition(V(Trip.Slots[Index])+V(0,0,Height));
        R->SetActorLocation(Target,false,nullptr,ETeleportType::TeleportPhysics);
        if(Finish&&(HasAuthority()||R->IsLocallyControlled())){
            Move->SetMovementMode(MOVE_Walking);R->ForceNetUpdate();
            if(!HasAuthority())Seated.Reset();
        }
    }
}
void ACityVista::ResetTrip(){
    if(!HasAuthority())return;
    const int Old=Trip.Generation;
    Trip=FVistaTrip();Trip.Generation=Old+1;
    Refresh(0.);ForceNetUpdate();
}
void ACityVista::Tick(float Dt){
    Super::Tick(Dt);
    auto* City=GetWorld()->GetGameState<AFacilityState>();
    if(!City)return;
    bool Changed=LastSeen!=Trip.Generation;
    if(Changed||Trip.Moving||Seated.IsValid()){
        const double Now=City->GetServerWorldTimeSeconds();
        const double Z=Travel(Now);
        Refresh(Z);LastSeen=Trip.Generation;
        bool Live=City->InTown()&&Trip.Epoch==City->D.Epoch;
        if(Live&&Trip.Moving){
            const bool Arrived=HasAuthority()&&Now>=Trip.Arrive;
            Place(City,Z,Arrived);
            if(Arrived){
                Trip.Moving=false;
                UE_LOG(LogTemp,Display,TEXT("CITY_VISTA arrival=%d upper=%d crew=%d deck=%.2f"),Trip.Generation,Trip.Upper,Trip.Crew.Num(),CabinZ());
                Trip.Crew.Reset();Trip.Slots.Reset();
                ++Trip.Generation;Refresh(Z);ForceNetUpdate();
            }
        }else if(Seated.IsValid()){
            if(Live){
                V P=Seated->GetActorLocation();P.Z=CabinZ()+92.;
                Seated->SetActorLocation(P,false,nullptr,ETeleportType::TeleportPhysics);
            }
            if(Seated->GetCharacterMovement()->MovementMode==MOVE_None&&City->InTown())Seated->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
            Seated.Reset();
        }
    }
}
