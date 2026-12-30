#include "Facility.h"
#include "CityRig.h"
#include "StreetGrade.h"
#include "Animation/AnimationAsset.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Camera/PlayerCameraManager.h"
#include "Misc/App.h"
#include "CityCar.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace {
struct FStreetSample {
    double Along=0.,Facing=0.,Speed=0.;
    bool Moving=false;
};
FStreetSample WalkAt(int N,const FVector& A,const FVector& B,double Time){
    const double Speed=124.+N%41;
    const double Hold=2.1+(N%9)*.32;
    const double Length=FVector::Dist2D(A,B);
    const double Sweep=FMath::Max(1.,Length/Speed);
    const double Period=Sweep+Hold;
    const double T=FMath::Fmod(FMath::Max(0.,Time+N*1.371),2*Period);
    const bool Forward=T<Period;
    const double Local=Forward?T:T-Period;
    const double Fraction=FMath::Clamp(Local/Sweep,0.,1.);
    const double Turn=FMath::SmoothStep(Period-1.12,Period-.08,Local);
    return {Length*(Forward?Fraction:1.-Fraction),(B-A).Rotation().Yaw-90.+(Forward?0.:180.)+Turn*180.,Speed,Local<Sweep};
}
}
void AFacilityState::Greet(ACoopCharacter* Robot){
    if(!HasAuthority()||!InTown()||!Library||!Robot||!Robot->GetPlayerState()||
       (!Robot->AtBench()&&!Robot->GetCharacterMovement()->IsMovingOnGround())||Robot->GetVelocity().Size2D()>75.)return;
    const int32 User=Robot->GetPlayerState()->GetPlayerId();
    const double Now=GetServerWorldTimeSeconds();
    Greetings.RemoveAll([this,Now](const FStreetHello& X){return X.Epoch!=D.Epoch||Now-X.Start>7.4;});
    for(auto& G:Greetings)if(G.Player==User&&Now-G.Start<1.83)return;
    const auto Origin=Robot->GetActorLocation();
    const auto& Walk=Library->Promenades;
    double Best=FMath::Square(864.);
    int32 Chosen=INDEX_NONE;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(StreetHello),false,Robot);
    Query.AddIgnoredActor(this);
    for(int N=0;N+1<Walk.Num();N+=2){
        if(FMath::PointDistToSegmentSquared(Origin,Walk[N],Walk[N+1])>Best)continue;
        if(Greetings.ContainsByPredicate([N](const FStreetHello& X){return X.Walk==N;}))continue;
        const auto Way=WalkAt(N,Walk[N],Walk[N+1],Now);
        const FVector Centre=Walk[N]+(Walk[N+1]-Walk[N]).GetSafeNormal2D()*Way.Along+FVector(0,0,125);
        const double Dist=FVector::DistSquared(Centre,Origin);
        if(Dist>=Best||FMath::Abs(Centre.Z-Origin.Z)>163.)continue;
        if(GetWorld()->LineTraceTestByChannel(Origin+FVector(0,0,44),Centre,ECC_Visibility,Query))continue;
        Chosen=N;Best=Dist;
    }
    auto& G=Greetings.AddDefaulted_GetRef();G.Origin=Origin;G.Start=Now;G.Epoch=D.Epoch;G.Walk=Chosen;G.Player=User;
    UE_LOG(LogTemp,Display,TEXT("CITY_HELLO player=%d epoch=%d walk=%d"),User,D.Epoch,Chosen);
    ForceNetUpdate();
}

void AFacilityState::PopulateWalks(){
    using V=FVector;
    if(!Library)return;
    const auto& Foot=Library->Promenades;
    const double Now=GetServerWorldTimeSeconds();
    if(InTown())for(auto& Hello:Greetings){
        const int N=Hello.Walk;
        if(Hello.Epoch!=D.Epoch||Now-Hello.Start>1.58||N<0||!Foot.IsValidIndex(N+1))continue;
        for(APlayerState* Member:PlayerArray){
            if(!Member||Member->GetPlayerId()!=Hello.Player||InCar(Member))continue;
            auto* Robot=Cast<ACoopCharacter>(Member->GetPawn());
            if(!Robot||Robot->AtBench()||(!HasAuthority()&&!Robot->IsLocallyControlled())||Robot->GetVelocity().Size2D()>23.)continue;
            const auto Here=Robot->GetActorLocation();
            if(V::DistSquared2D(Here,Hello.Origin)>FMath::Square(17.))continue;
            const auto Plan=WalkAt(N,Foot[N],Foot[N+1],Hello.Start);
            const V WalkerLocation=Foot[N]+(Foot[N+1]-Foot[N]).GetSafeNormal2D()*Plan.Along;
            const auto Heading=(WalkerLocation-Here).Rotation().Yaw;
            const auto Facing=Robot->GetActorRotation().Yaw;
            if(FMath::Abs(FRotator::NormalizeAxis(Heading-Facing))>.3)
                Robot->SetActorRotation(FRotator(0,FMath::FixedTurn(Facing,Heading,GetWorld()->GetDeltaSeconds()*527.),0));
        }
    }
    if(GetNetMode()==NM_DedicatedServer||FApp::CanEverRender()==false)return;
    auto* G=GetGameInstance<UCoopGameInstance>();
    if(Foot.Num()<2||!G||G->Appearances.Num()<10)return;
    auto* C=GetWorld()->GetFirstPlayerController();
    if(!C||!C->PlayerCameraManager)return;
    const V Eye=C->PlayerCameraManager->GetCameraLocation();
    if(Now>=CrowdPoll){
        CrowdPoll=Now+.34;
        struct FResult{int Key;double Dist2;};
        TArray<FResult> Active;
        for(int N=0;N+1<Foot.Num();N+=2){
            const double D2=FMath::PointDistToSegmentSquared(Eye,Foot[N],Foot[N+1]);
            const double Limit=Strollers.Contains(N)?15400.:13300.;
            if(D2<Limit*Limit)Active.Add({N,D2});
        }
        Active.Sort([](const auto& A,const auto& B){return A.Dist2<B.Dist2;});
        if(Active.Num()>18)Active.SetNum(18);
        for(auto It=Strollers.CreateIterator();It;++It){
            if(Active.ContainsByPredicate([&](const auto& Entry){return Entry.Key==It.Key();}))continue;
            if(It.Value().Suit.IsValid())It.Value().Suit->DestroyComponent();
            if(It.Value().Body.IsValid())It.Value().Body->DestroyComponent();
            It.RemoveCurrent();
        }
        for(const auto& Spot:Active){
            const int N=Spot.Key;
            if(Strollers.Contains(N))continue;
            int K=(N/2*17+3)%10;
            const auto& Def=G->Appearances[K];
            if(!Def.Mesh||!Def.Walk||!Def.Idle)continue;
            FCitizen Walker;Walker.Type=K;
            USkeletalMeshComponent* Mesh=NewObject<USkeletalMeshComponent>(this);
            Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Mesh->SetGenerateOverlapEvents(false);
            Mesh->SetCanEverAffectNavigation(false);
            Mesh->SetSkeletalMeshAsset(Def.Mesh);
            Mesh->SetWorldLocation(Foot[N]);
            Mesh->SetWorldScale3D(V(.88+.014*(N%7)));
            Mesh->RegisterComponent();
            Walker.Body=Mesh;
            Walker.Suit=UCityRig::Fit(Mesh,K);
            Strollers.Add(N,Walker);
        }
    }
    for(auto& Pair:Strollers){
        int N=Pair.Key;
        auto& W=Pair.Value;
        auto* Mesh=W.Body.Get();
        if(!Mesh||!W.Suit.IsValid())continue;
        const auto& Def=G->Appearances[W.Type];
        const V A=Foot[N],B=Foot[N+1];
        const auto Axis=(B-A).GetSafeNormal2D();
        const double Length=V::Dist2D(A,B);
        const auto* Reply=Greetings.FindByPredicate([N,this,Now](const FStreetHello& X){
            return X.Walk==N&&X.Epoch==D.Epoch&&Now-X.Start>=0.&&Now-X.Start<7.4;
        });
        const double Age=Reply?Now-Reply->Start:100.;
        // Both views pause at the same phase on the same path, then smoothly rejoin the timetable.
        const double Hold=Reply?FMath::Min(Age,2.03)*(1.-FMath::SmoothStep(2.03,7.4,Age)):0.;
        const auto Plan=WalkAt(N,A,B,Now-Hold);
        const bool Starting=W.FirstFrame||Now-W.Stamp>.44||W.Stamp>Now;
        const double Dt=Starting?0.:FMath::Clamp(Now-W.Stamp,.0001,.1);
        W.Stamp=Now;
        if(Starting){W.Progress=Plan.Along;W.Face=Plan.Facing;W.YieldUntil=-100.;}
        // Moving traffic has priority over a scenic walk. Stay on the verified pavement and step away
        // before the rover reaches the crossing. The visible walker is cosmetic and never blocks a player.
        double Desired=Plan.Along;
        bool Waiting=false;
        if(W.YieldUntil<Now)W.YieldSide=0;
        for(const auto& Vehicle:Fleet){
            auto* Car=Vehicle.Get();
            if(!IsValid(Car))continue;
            V Point=Car->GetActorLocation();Point.Z=A.Z;
            const double Speed=Car->RoadSpeed();
            if(V::DistSquared2D(Point,A+Axis*W.Progress)>FMath::Square(1560.))continue;
            const V F=Car->GetActorForwardVector();
            const double Horizon=FMath::Min(.91,1185./FMath::Max(1.,FMath::Abs(Speed)));
            // Project the swept corridor onto the walk for each look-ahead sample.
            const double Range=FMath::Max(224.,146.+FMath::Abs(Axis|F)*103.);
            const double SideRadius=FMath::Max(169.,246.-FMath::Abs(Axis|F)*87.);
            for(const double Factor:{0.,.24,.51,.77,1.}){
                const V Delta=Point+F*(Speed*Horizon*Factor)-A;
                const double Centre=Delta|Axis;
                const double Side=(Delta-Axis*Centre).Size2D();
                if(Side>SideRadius+49.||Centre<-Range||Centre>Length+Range)continue;
                const double Low=Centre-Range,High=Centre+Range;
                const double Later=FMath::Lerp(W.Progress,Desired,.77);
                if((W.Progress<Low-83&&Later<Low-43)||(W.Progress>High+83&&Later>High+43))continue;
                int Away=W.YieldSide?W.YieldSide:(W.Progress<Centre?-1:1);
                if(Low<11.)Away=1;
                if(High>Length-11.)Away=-1;
                W.YieldSide=Away;W.YieldUntil=Now+.48;
                Desired=Away>0?FMath::Max(Desired,High+48.):FMath::Min(Desired,Low-48.);
                Waiting=true;
            }
        }
        Desired=FMath::Clamp(Desired,0.,Length);
        const double PreviousProgress=W.Progress;
        const double SpeedLimit=Waiting?383.:(Reply&&Age>2.03)||FMath::Abs(W.Progress-Desired)>35.?248.:Plan.Speed*1.18;
        W.Progress=Starting?Desired:FMath::FInterpConstantTo(PreviousProgress,Desired,Dt,SpeedLimit);
        const double SignedSpeed=Starting?0.:(W.Progress-PreviousProgress)/Dt;
        const bool Answer=Reply&&Age<2.03&&!Waiting;
        const bool Standard=FMath::Abs(W.Progress-Plan.Along)<1.5&&!Waiting&&!Answer;
        const bool Walking=(Starting?Plan.Moving:FMath::Abs(SignedSpeed)>(W.InMotion?6.:19.))&&!Answer;
        const bool Run=Walking&&FMath::Abs(SignedSpeed)>287.;
        V Position=A+Axis*W.Progress,Ground;
        if(StreetGrade::Ground(GetWorld(),Position,Ground))
            W.Ground=Starting?Ground.Z:FMath::FInterpConstantTo(double(W.Ground),Ground.Z,Dt,155.);
        Position.Z=W.Ground;
        double Yaw=Plan.Facing;
        if(!Standard&&Walking)Yaw=Axis.Rotation().Yaw+(SignedSpeed<0.?90.:-90.);
        if(Answer)Yaw=(V(Reply->Origin)-Position).Rotation().Yaw-90.;
        W.Face=Starting?Yaw:FMath::FixedTurn(W.Face,Yaw,Dt*(Answer?481.:612.));
        if(Walking!=W.InMotion||Run!=W.Running||W.FirstFrame){
            if(!W.FirstFrame)W.Suit->BlendNextClip();
            auto* Clip=Run&&Def.Run?Def.Run.Get():Walking?Def.Walk.Get():Def.Idle.Get();
            Mesh->PlayAnimation(Clip,true);
            W.FirstFrame=false;W.InMotion=Walking;W.Running=Run;
        }
        Mesh->SetPlayRate(1.f); // Use native clip speed.
        W.Suit->WaveBackUntil=Answer&&Age>.329?Reply->Start+1.93:-100.;
        Mesh->SetWorldLocationAndRotation(Position,FRotator(0,W.Face,0));
    }
}
