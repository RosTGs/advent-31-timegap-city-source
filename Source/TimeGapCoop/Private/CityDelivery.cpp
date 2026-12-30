#include "Facility.h"
#include "CityCar.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/PlayerState.h"

using V=FVector;
int32 AFacilityState::CounterNear(V P,float Radius)const{
    int32 Out=INDEX_NONE;
    if(Library)for(int k=0;k<Library->Counters.Num();++k){
        const auto& Address=Library->Counters[k];
        const double D2=V::Dist(P,Address.Counter+V(0,0,108));
        if(D2<Radius){Radius=D2;Out=k;}
    }
    return Out;
}
bool AFacilityState::PostAction(AFacilityController* C,int Command){
    auto* PS=C?C->GetPlayerState<ACoopPlayerState>():nullptr;
    auto* R=C?Cast<ACoopCharacter>(C->GetPawn()):nullptr;
    if(!HasAuthority()||!InTown()||!PS||!R||!PS->Participates||InCar(PS)||!Library||Library->Counters.Num()<2)return false;
    const int Who=PS->GetPlayerId();
    const V Origin=R->GetActorLocation();
    const auto& Locations=Library->Counters;
    if(Command==4){
        if(Mail.Goal()<0){
            Mail.Collect=CounterNear(Origin,5.e6f);
            D.Notice=TEXT("Посылка у стойки   •   Заберите через E");
        }else if(Mail.Keeper==Who||C->IsLocalController()||Mail.Keeper<0){
            Mail.Clear();D.Notice=TEXT("Доставка возвращена на склад");
        }
        ForceNetUpdate();return true;
    }
    FCollisionQueryParams Sight(SCENE_QUERY_STAT(Courier),false,R);
    if(Command==5){
        if(Mail.Keeper!=Who)return false;
        ACoopPlayerState* Other=nullptr;double Best=265.;
        for(APlayerState* A:PlayerArray)if(auto* Mate=Cast<ACoopPlayerState>(A)){
            if(Mate==PS||!Mate->Participates||InCar(Mate)||!Mate->GetPawn())continue;
            const auto* Possible=Cast<ACoopCharacter>(Mate->GetPawn());
            if(!Possible||Possible->AtBench()||PortRole(Mate->GetPlayerId())>=0)continue;
            V TargetP=Possible->GetActorLocation();
            double Length=V::Dist(Origin,TargetP);
            if(Length>=Best)continue;
            FCollisionQueryParams Q=Sight;Q.AddIgnoredActor(Mate->GetPawn());
            if(!GetWorld()->LineTraceTestByChannel(Origin,TargetP,ECC_Visibility,Q)){Other=Mate;Best=Length;}
        }
        if(!Other)return false;
        Mail.Keeper=Other->GetPlayerId();++Mail.Passed;
        R->ShowInteraction(ECoopMotion::Deposit,GetServerWorldTimeSeconds()+.43);
        if(auto* Next=Cast<ACoopCharacter>(Other->GetPawn()))Next->ShowInteraction(ECoopMotion::Pickup,GetServerWorldTimeSeconds()+.46);
        UE_LOG(LogTemp,Display,TEXT("CITY_HANDOFF from=%d to=%d dist=%.1f"),Who,Mail.Keeper,Best);
        ForceNetUpdate();return true;
    }
    const int K=CounterNear(Origin,249.f);
    if(K<0)return false;
    const auto& Place=Locations[K];
    V ToTray=Place.Counter-Origin;
    // Cast to the outside of the tray, ahead of the solid back plate.
    const V Front=Origin+ToTray.GetSafeNormal2D()*(FMath::Max(0.,ToTray.Size2D()-120.));
    if(GetWorld()->LineTraceTestByChannel(Origin,Front,ECC_Visibility,Sight))return false;
    if(Mail.Keeper<0){
        if(Mail.Collect>=0&&Mail.Collect!=K){
            D.Notice=FString::Printf(TEXT("Заберите заказ у стойки P%03d"),Mail.Collect+1);
            ForceNetUpdate();return true;
        }
        const bool Reserved=Locations.IsValidIndex(Mail.Deliver)&&K==Mail.Collect&&Mail.Deliver!=K;
        int Next=Reserved?Mail.Deliver:INDEX_NONE;double Best=1.e12;
        V Forward=Library->Bays.IsValidIndex(Target-1)?Library->Bays[Target-1].Parking:Origin;
        for(int n=0;!Reserved&&n<Locations.Num();++n)if(n!=K){
            const double Dist=V::Dist2D(Place.Counter,Locations[n].Counter);
            const double Score=V::Dist2D(Forward,Locations[n].Stand)+FMath::Max(0.,15200.-Dist)*3.+FMath::Abs(Dist-27300)*.15;
            if(Score<Best){Next=n;Best=Score;}
        }
        if(Next<0)return false;
        Mail.Collect=K;Mail.Deliver=Next;Mail.Keeper=Who;Mail.Passed=0;
        R->ShowInteraction(ECoopMotion::Pickup,GetServerWorldTimeSeconds()+.52);
        D.Notice=FString::Printf(TEXT("Доставьте посылку   P%03d"),Next+1);
        UE_LOG(LogTemp,Display,TEXT("CITY_POST collected=%d user=%d dest=%d"),K+1,Who,Next+1);
    }else if(Mail.Keeper==Who&&K==Mail.Deliver){
        R->ShowInteraction(ECoopMotion::Deposit,GetServerWorldTimeSeconds()+.49);
        ++Mail.Count;
        Mail.LastOffice=K;Mail.LastReward=Mail.Passed?60:35;
        Mail.ReceiptEnd=GetServerWorldTimeSeconds()+4.0;
        Earnings+=Mail.LastReward;StoreCrew();
        D.Notice=FString::Printf(TEXT("Посылка принята   •   +%d жет."),Mail.LastReward);
        UE_LOG(LogTemp,Display,TEXT("CITY_POST delivered=%d user=%d hops=%d count=%d"),K+1,Who,Mail.Passed,Mail.Count);
        Mail.Clear();
    }else return false;
    ForceNetUpdate();return true;
}
void AFacilityState::PostalView(){
    auto Link=[&](TObjectPtr<UStaticMeshComponent>& Handle,const TCHAR* Model){
        if(Handle)return;
        auto* Obj=NewObject<UStaticMeshComponent>(this);Handle=Obj;
        Obj->SetMobility(EComponentMobility::Movable);
        Obj->SetCanEverAffectNavigation(false);
        Obj->SetGenerateOverlapEvents(false);
        Obj->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        FString Path=FString::Printf(TEXT("/Game/TimeGap/City/Models/SM_%s.SM_%s"),Model,Model);
        Obj->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,*Path));
        Obj->RegisterComponent();
    };
    const bool Active=InTown()&&Library&&Library->Counters.IsValidIndex(Mail.Goal());
    if(!Active){
        if(PostBox&&PostBox->IsVisible()){
            PostBox->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
            PostBox->SetVisibility(false);
        }
        if(PostMark&&PostMark->IsVisible())PostMark->SetVisibility(false);
        return;
    }
    Link(PostBox,TEXT("Parcel"));Link(PostMark,TEXT("MarkerLive"));
    const auto& Site=Library->Counters[Mail.Goal()];
    const auto Face=FRotator(0,Site.Heading,0);
    PostMark->SetVisibility(true);
    PostMark->SetWorldTransform(FTransform(Face,Site.Stand+V(0,0,13),V(1.33,1.33,1.)));
    PostBox->SetVisibility(true);
    if(Mail.Keeper<0){
        if(PostBox->GetAttachParent())PostBox->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
        PostBox->SetWorldTransform(FTransform(Face,Site.Counter+Face.RotateVector(V(-28,0,152)),V(.80)));
        return;
    }
    for(APlayerState* A:PlayerArray)if(A&&A->GetPlayerId()==Mail.Keeper&&A->GetPawn()){
        auto* Rover=InCar(A);
        auto* Parent=Rover?static_cast<USceneComponent*>(Rover->Carriage.Get()):A->GetPawn()->GetRootComponent();
        if(PostBox->GetAttachParent()!=Parent)PostBox->AttachToComponent(Parent,FAttachmentTransformRules::SnapToTargetNotIncludingScale);
        PostBox->SetRelativeTransform(FTransform(FQuat::Identity,Rover?V(-126,0,124):V(51,0,17),V(Rover?.89:.744)));
        return;
    }
    PostBox->SetVisibility(false);
}
