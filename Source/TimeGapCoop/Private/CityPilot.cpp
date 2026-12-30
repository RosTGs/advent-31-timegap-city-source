#include "CityPilot.h"
#if WITH_EDITOR && !UE_BUILD_SHIPPING
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/World.h"

using V=FVector;
void FCityPilot::Sprint(bool On){
    if(On==Sprinting)return;
    C->DriveKey("LeftShift",On);
    Sprinting=On;
}
void FCityPilot::Halt(int32 Code){
    State=Code;Sprint(false);Plan.Reset();
    if(Code<0)UE_LOG(LogTemp,Display,TEXT("CITY_PILOT_HALT bay=%d station=%d state=%d here=%s goal=%s near=%d"),
        S->D.Id,Station,Code,*P.ToCompactString(),*Goal.ToCompactString(),S->Nearest(R));
}
bool FCityPilot::Pass(V A,V B)const{
    const auto& F=S->Bay();auto* W=S->GetWorld();
    FCollisionQueryParams Query(SCENE_QUERY_STAT(CityPilot),false,R);
    // Let CharacterMovement follow the bed rather than treating it as a vertical obstruction in the flat planner.
    if(S->D.Id==39)for(const auto* Part:S->GetComponentsByTag(UPrimitiveComponent::StaticClass(),TEXT("DigSurface"))){
        Query.AddIgnoredComponent(CastChecked<UPrimitiveComponent>(Part));
    }
    double Half=R->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    double Size=R->GetCapsuleComponent()->GetScaledCapsuleRadius();
    // Remove the lower portion swept by CharacterMovement's step-up, while retaining overhead clearance.
    const double Lift=FMath::Min(double(R->GetCharacterMovement()->MaxStepHeight),Half-Size-3.)*.458;
    V Up(0,0,Lift);
    A.Z=B.Z=Centre;
    if(S->InTown()){
        for(double t:{.5,1.}){
            V Point=F.World(FMath::Lerp(A,B,t));
            FHitResult Surface;
            if(!W->LineTraceSingleByChannel(Surface,Point,Point-V(0,0,158),ECC_WorldStatic,Query)||Surface.ImpactNormal.Z<.76)return false;
        }
    }
    return !W->SweepTestByChannel(F.World(A)+Up,F.World(B)+Up,FQuat::Identity,ECC_Pawn,
        FCollisionShape::MakeCapsule(Size+.51,Half-Lift-1.3),Query);
}
bool FCityPilot::Calculate(){
    Plan.Reset();Centre=P.Z;Origin=P;
    const auto& B=S->Bay();
    if(Station>=0){
        FixedTarget=S->Station(Station);
        if(FixedTarget.X<-200)return false;
        Goal=FixedTarget+Offset;
    }
    Goal.Z=Centre;
    const auto Items=S->Points();
    const bool InCity=S->InTown()&&Station<0;
    auto Inside=[&](V Q){
        if(InCity)return FMath::Abs(Q.X-P.X)<13400.&&FMath::Abs(Q.Y-P.Y)<13400.;
        return Q.X>=41&&Q.X<=B.Size.X*100-41&&FMath::Abs(Q.Y)<=B.Size.Y*50-41;
    };
    auto Accept=[&](V Q){
        if(!Inside(Q))return false;
        if(S->D.Id==45&&S->D.Stage>0&&Centre>245.&&(Q.X<1195||Q.X>1572||FMath::Abs(Q.Y)>351))return false;
        if(Station<0)return true;
        double Best=1e5;int Nearest=-1;
        for(auto& Point:Items){
            if(!Point.Active)continue;
            if(S->D.Id==19&&(Point.Key<3||Point.Key==5)&&S->D.Holders.Contains(C->PlayerState->GetPlayerId()))continue;
            if(!S->D.WorkerTarget(Point.Key,C->PlayerState->GetPlayerId()))continue;
            if(S->D.Id==39&&Point.Key<6&&S->D.Holders.Contains(C->PlayerState->GetPlayerId()))continue;
            if(S->D.Id==27&&Point.Key<3&&((Point.Key==2)!=S->D.Holders.Contains(C->PlayerState->GetPlayerId())))continue;
            if(((S->D.Id==28&&Point.Key<3)||(S->D.Id==29&&Point.Key<2))&&S->D.Holders.Contains(C->PlayerState->GetPlayerId()))continue;
            if(S->D.Id==22&&Point.Key!=20&&((Point.Key==3)!=S->D.Holders.Contains(C->PlayerState->GetPlayerId())))continue;
            if((S->D.Id==35||S->D.Id==38)&&Point.Key<14&&((Point.Key>=12)!=S->D.Holders.Contains(C->PlayerState->GetPlayerId())))continue;
            const double Range=V::Dist(Q,Point.P);
            if(Range<Point.Range-13&&Range<Best){Best=Range;Nearest=Point.Key;}
        }
        if(Nearest!=Station)return false;
        FCollisionQueryParams Query(SCENE_QUERY_STAT(CityFocus),false,R);
        Query.AddIgnoredActor(S);
        for(auto& Body:S->Bodies)if(Body)Query.AddIgnoredActor(Body);
        for(APlayerState* PS:S->PlayerArray)if(PS&&PS->GetPawn())Query.AddIgnoredActor(PS->GetPawn());
        return !S->GetWorld()->LineTraceTestByChannel(B.World(Q+V(0,0,38)),B.World(FixedTarget),ECC_Visibility,Query);
    };
    auto Free=[&](V X){return Pass(X,X+V(.07,0,0));};
    auto Valid=[&](V A){return Accept(A)&&Free(A);};
    bool Found=Valid(Goal);
    if(!Found&&Station>=0){
        const V Along=Offset.GetSafeNormal2D();
        for(double Length:{Offset.Size2D(),135.,172.,95.,218.,268.,356.,435.,502.}){
            if(Found)break;
            for(int J=0;J<25;J++){
                V Candidate=FixedTarget+FRotator(0,(J%2?1.:-1.)*((J+1)/2)*15,0).RotateVector(Along)*Length;
                Candidate.Z=Centre;
                if(Valid(Candidate)){Goal=Candidate;Found=true;break;}
            }
        }
    }
    if(!Found&&Station<0){
        const V Base=Goal;
        for(double Shift:{24.,46.,75.,102.,143.}){
            if(Found||Shift>DesiredRange+75.)break;
            for(int j=0;j<16;j++){
                V Candidate=Base+FRotator(0,22.5*j,0).Vector()*Shift;
                if(Valid(Candidate)){Goal=Candidate;Found=true;break;}
            }
        }
    }
    if(!Found)return false;
    if(Pass(P,Goal)){Plan.Add(Goal);return true;}
    // A* with string-pulling against the actual collision scene.
    struct Node {int32 Key;double Score;};
    auto Less=[](const Node& A,const Node& F){return A.Score<F.Score;};
    constexpr double Pitch=48.;
    const int32 W=InCity?565:FMath::CeilToInt(B.Size.X*100/Pitch)+2,H=InCity?565:FMath::CeilToInt(B.Size.Y*100/Pitch)+2;
    const int StartX=InCity?W/2:FMath::RoundToInt(P.X/Pitch),StartY=InCity?H/2:FMath::RoundToInt((P.Y+B.Size.Y*50)/Pitch),Start=StartX+StartY*W;
    auto Point=[&](int N){return P+V((N%W-StartX)*Pitch,(N/W-StartY)*Pitch,0);};
    auto Cost=[&](int N){return V::Dist2D(Point(N),Goal);};
    TArray<Node> Q;TArray<double> G;TArray<int> Parent;TBitArray<> Used(false,W*H);
    G.Init(1.e16,W*H);Parent.Init(-1,W*H);
    if(!G.IsValidIndex(Start))return false;
    Q.HeapPush(Node{Start,Cost(Start)},Less);G[Start]=0;
    int Reached=-1,Tries=0;
    while(Q.Num()&&Tries++<44000){
        Node U;Q.HeapPop(U,Less,EAllowShrinking::No);
        int N=U.Key;
        if(Used[N])continue;
        V Here=Point(N);Used[N]=true;
        if(Cost(N)<1025&&Pass(Here,Goal)){Reached=N;break;}
        for(int Y=-1;Y<=1;++Y)for(int X=-1;X<=1;++X){
            if(X==0&&Y==0)continue;
            int32 Next=N+Y*W+X;
            if(!G.IsValidIndex(Next)||Used[Next])continue;
            V A=Point(Next);
            if(!Inside(A))continue;
            if(S->D.Id==45&&S->D.Stage>0&&Centre>245.&&(A.X<1183||A.X>1576||FMath::Abs(A.Y)>353))continue;
            double D=G[N]+(X&&Y?Pitch*1.414214:Pitch);
            if(G[Next]<=D||!Pass(Here,A))continue;
            G[Next]=D;Parent[Next]=N;Q.HeapPush(Node{Next,D+Cost(Next)*1.05},Less);
        }
    }
    if(Reached<0)return false;
    TArray<V> Reverse;Reverse.Add(Goal);
    for(int j=Reached;j>=0&&j!=Start;j=Parent[j])Reverse.Add(Point(j));
    V From=P;
    while(Reverse.Num()){
        int i=0;
        while(i+1<Reverse.Num()&&!Pass(From,Reverse[i]))++i;
        From=Reverse[i];Plan.Add(From);Reverse.SetNum(i);
    }
    return Plan.Num()!=0;
}
void FCityPilot::Begin(int32 Key,V Aim,double Range,bool CanRun){
    Station=Key;Offset=Aim;Goal=Aim;DesiredRange=FMath::Clamp(Range,9.,198.);
    Fast=CanRun;State=1;Idle=0;ArriveAt=0;Restarts=0;++RouteCount;
    if(!Calculate())Halt(-1);
}
void FCityPilot::Update(AFacilityState* City,AFacilityController* Controller,ACoopCharacter* Robot,float Dt){
    S=City;C=Controller;R=Robot;P=S->Bay().Local(R->GetActorLocation());
    if(Epoch!=S->D.Epoch){
        Epoch=S->D.Epoch;Walked=PeakStep=0;RouteCount=0;Last=P;Halt(0);return;
    }
    const double Gap=V::Dist2D(P,Last);
    Last=P;Walked+=Gap;PeakStep=FMath::Max(PeakStep,Gap);
    if(State!=1||Plan.IsEmpty())return;
    auto Aim=[&](V Q){
        FRotator Rot=(S->Bay().World(Q)-R->GetActorLocation()).Rotation();
        Rot.Pitch=-15;
        C->SetControlRotation(FMath::RInterpTo(C->GetControlRotation(),Rot,Dt,6.f));
    };
    const double Range=V::Dist2D(P,Plan[0]);
    if(Plan.Num()>1&&Range<19.){Plan.RemoveAt(0);Idle=0;return;}
    if(Plan.Num()==1&&Range<DesiredRange){
        Sprint(false);
        if(Station>=0)Aim(FixedTarget);
        if(R->GetVelocity().Size2D()<12&&R->GetCharacterMovement()->IsMovingOnGround()){
            ArriveAt+=Dt;
            if(ArriveAt>.13){
                if(Station>=0&&S->Nearest(R)!=Station){
                    if(Restarts++<2&&Calculate()){ArriveAt=0;return;}
                    Halt(-4);
                }else Halt(2);
            }
        }
        return;
    }
    ArriveAt=0;
    if(Gap<.24)Idle+=Dt;else Idle=0;
    if(Idle>.655){
        if(Restarts++>2||!Calculate()){Halt(-3);return;}
        Idle=0;
    }
    Sprint(Fast&&Range>274.);
    Aim(Plan[0]);
    auto Direction=(S->Bay().World(Plan[0])-R->GetActorLocation()).GetSafeNormal2D();
    R->AddMovementInput(Direction,FMath::Clamp(float(Range/68.),.38f,1.f));
}
#endif
