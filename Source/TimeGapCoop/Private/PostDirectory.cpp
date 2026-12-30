#include "Facility.h"
#include "CityCar.h"

void AFacilityController::TogglePostDirectory(){
    auto* City=GetWorld()->GetGameState<AFacilityState>();
    if(!MapOpen||!City||!City->InTown()||!City->Library||City->Library->Counters.IsEmpty()||!GetPawn())return;
    OrdersOpen=!OrdersOpen;PostEpoch=City->D.Epoch;PostSender=-1;PostDigits.Reset();RouteTarget=0;
    if(!OrdersOpen)return;
    const auto* Rover=City->InCar(PlayerState);
    const FVector Here=Rover?Rover->GetActorLocation():GetPawn()->GetActorLocation();
    PostSelect(City->Mail.Goal()>=0?City->Mail.Goal():City->CounterNear(Here,5.e6f));
}

void AFacilityController::PostSelect(int32 Index){
    const auto* City=GetWorld()->GetGameState<AFacilityState>();
    if(!OrdersOpen||!City||!City->Library||!City->Library->Counters.IsValidIndex(Index))return;
    PostCursor=Index;PostDigits.Reset();RouteTarget=0;
}
void AFacilityController::PostStep(int32 Amount){
    const auto* City=GetWorld()->GetGameState<AFacilityState>();
    if(!City||!City->Library||City->Library->Counters.IsEmpty()||City->Mail.Goal()>=0)return;
    const int32 Count=City->Library->Counters.Num();
    if(FMath::Abs(Amount)==PostPage){
        const int32 Pages=FMath::DivideAndRoundUp(Count,PostPage);
        const int32 Page=(PostCursor/PostPage+Pages+FMath::Sign(Amount))%Pages;
        PostSelect(FMath::Min(Page*PostPage+PostCursor%PostPage,Count-1));
    }else PostSelect((PostCursor+Count+Amount)%Count);
}
void AFacilityController::PostType(int32 Digit){
    const auto* City=GetWorld()->GetGameState<AFacilityState>();
    if(!City||!City->Library||City->Mail.Goal()>=0||Digit<0||Digit>9)return;
    const double Now=GetWorld()->GetTimeSeconds();
    if(PostDigits.Len()>=3||Now>PostTypedUntil)PostDigits.Reset();
    PostDigits.AppendInt(Digit);PostTypedUntil=Now+3.4;
    const int32 Index=FCString::Atoi(*PostDigits)-1;
    if(City->Library->Counters.IsValidIndex(Index)){PostCursor=Index;RouteTarget=0;}
}
void AFacilityController::PostBack(){
    if(!PostDigits.IsEmpty()&&GetWorld()->GetTimeSeconds()<=PostTypedUntil){PostDigits.Reset();return;}
    if(PostSender>=0){PostSelect(PostSender);PostSender=-1;return;}
    TogglePostDirectory();
}
void AFacilityController::PostAccept(){
    auto* City=GetWorld()->GetGameState<AFacilityState>();
    if(!MapOpen||!OrdersOpen||!City||!City->InTown()||!City->Library||City->D.Epoch!=PostEpoch)return;
    if(City->Mail.Goal()<0){
        const auto& List=City->Library->Counters;
        if(!PostDigits.IsEmpty()&&GetWorld()->GetTimeSeconds()<=PostTypedUntil&&FCString::Atoi(*PostDigits)!=PostCursor+1)return;
        if(!List.IsValidIndex(PostCursor))return;
        if(!List.IsValidIndex(PostSender)){
            PostSender=PostCursor;
            // Show a nearby route as the initial suggestion. The player may choose any other recipient.
            int32 Nearest=-1;double Best=1.e12;
            for(int32 N=0;N<List.Num();++N)if(N!=PostSender){
                double Score=FVector::Dist2D(List[PostSender].Stand,List[N].Stand);
                if(Score<Best){Best=Score;Nearest=N;}
            }
            PostSelect(Nearest);return;
        }
        if(PostSender==PostCursor)return;
        StreetAction(13,(PostSender+1)*1000+PostCursor+1);
    }
    PostDigits.Reset();OrdersOpen=MapOpen=false;RouteTarget=0;
}
