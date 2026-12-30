#include "Chartroom.h"
#include "TimeGallery.h"
#include "RoomView.h"

void FRoomView::IndexTable(){
    if(!S.Library)return;
    const V CaseBase(-615.,945.,0.);
    if(auto* Lanterns=At("NestLamps",B.Local(CaseBase),-B.Heading)){
        S.Fixtures.Add("NestLamps",Lanterns);
        for(int j=-1;j<=1;++j){
            const V Point=CaseBase+V(253.9*j,144.3,j?166.8:128.6);
            auto* Glow=Lamp(B.Local(Point),FColor(255,205,124),32.f,147.f);
            Glow->AttachToComponent(Lanterns,FAttachmentTransformRules::KeepWorldTransform);
        }
    }
    if(auto* Award=At("HarbourCup",B.Local(CaseBase),-B.Heading)){
        S.Fixtures.Add("HarbourCup",Award);
    }
    for(const auto& Hall:S.Library->Bays){
        const int32 N=Hall.Number;
        const V Case=B.Local(TimeGallery::Case(N));
        if(auto* Mark=At("DioramaMark",Case,TimeGallery::Heading(N)+180.-B.Heading)){
            Mark->SetCastShadow(false);S.Fixtures.Add(FName("Badge",N),Mark);
        }
        if(auto* Tag=At("TeamPin",B.Local(Chartroom::Mark(Hall.Entry)))){
            Tag->SetCastShadow(false);
            S.Fixtures.Add(FName("ProgressPin",Hall.Number),Tag);
        }
    }
    if(auto* Spot=At("DioramaSpot",B.Local(TimeGallery::Case(1)),TimeGallery::Heading(1)+180.-B.Heading)){
        Spot->SetCastShadow(false);S.Fixtures.Add("HallSpot",Spot);
    }
    if(auto* Next=At("NextPin",B.Local(Chartroom::Mark(S.Library->Bays[0].Entry)),0,V(1.37,1.37,1.57))){
        Next->SetCastShadow(false);S.Fixtures.Add("DestinationPin",Next);
    }
    for(int j=0;j<10;j++){
        const V Front{537.+(j%5)*171.,j<5?-383.:383.,249.};
        for(int k=0;k<3;k++){
            auto* Badge=At(k==2?"TagReady":k==1?"TagWait":"TagIdle",Front,j<5?-90.:90.);
            if(!Badge)continue;
            Badge->SetVisibility(false);Badge->SetCastShadow(false);
            S.Fixtures.Add(FName("BoothStatus",j*3+k+1),Badge);
        }
        Print(Front+V(0.,j<5?2.:-2.,39.),FString::Printf(TEXT("%02d"),j+1),24.,j<5?90.:-90.,FColor(21,40,56));
    }
    for(int i=0;i<4;i++){
        V P=B.Local(B.Spawn(i));P.Z=12.4;
        for(int k=0;k<2;k++){
            if(auto* Lit=At(k?"ArcReady":"ArcWait",P,90.)){
                Lit->SetVisibility(false);Lit->SetCastShadow(false);
                S.Fixtures.Add(FName("PadStatus",2*i+k+1),Lit);
            }
        }
    }
    UpdateTable();
}
void FRoomView::UpdateTable(){
    if(!S.Library||S.Library->Bays.Num()!=46)return;
    const auto* PC=Cast<AFacilityController>(S.GetWorld()->GetFirstPlayerController());
    const double Now=S.GetServerWorldTimeSeconds();
    int32 Pointer=FMath::Clamp(PC&&PC->MapOpen?PC->Cursor:S.Target,1,46);
    if(auto* Aim=S.Fixtures.FindRef("DestinationPin")){
        V Address=S.Library->Bays[Pointer-1].Entry;
        V P=Chartroom::Mark(Address);
        Aim->SetWorldLocation(P+V(0.,0.,6.75+.79*FMath::Sin(Now*3.9)));
    }
    int32 Status[10]={};
    TArray<ACoopPlayerState*,TInlineAllocator<8>> Members;
    for(const auto& Member:S.PlayerArray)if(auto* PS=Cast<ACoopPlayerState>(Member.Get())){
        if(PS->Preset>=0&&PS->Preset<10)Status[PS->Preset]=FMath::Max(Status[PS->Preset],PS->Ready?2:1);
        Members.Add(PS);
    }
    Members.Sort([](const ACoopPlayerState& A,const ACoopPlayerState& C){return A.GetPlayerId()<C.GetPlayerId();});
    auto Show=[&](FName Key,bool Enabled){
        if(auto* Item=S.Fixtures.FindRef(Key);Item&&Item->IsVisible()!=Enabled)Item->SetVisibility(Enabled,true);
    };
    Show("NestLamps",(S.Improvements&2)!=0);
    constexpr uint64 FullCity=(uint64(1)<<46)-1;
    Show("HarbourCup",(uint64(S.Completed)&FullCity)==FullCity);
    for(int j=1;j<=46;j++){
        const bool Won=bool(S.Completed&(uint64(1)<<(j-1)));
        Show(FName("ProgressPin",j),Won);Show(FName("Badge",j),Won);
    }
    if(auto* Spot=S.Fixtures.FindRef("HallSpot")){
        int32 N=PC&&PC->GetPawn()?TimeGallery::Sample(PC->GetPawn()->GetActorLocation()):INDEX_NONE;
        if(N<1)N=Pointer;
        V Destination=TimeGallery::Case(N);
        if(!Spot->GetComponentLocation().Equals(Destination,.01))Spot->SetWorldLocationAndRotation(Destination,FRotator(0.,TimeGallery::Heading(N)+180.,0.));
    }
    for(int j=0;j<10;j++)for(int k=0;k<3;k++)Show(FName("BoothStatus",j*3+k+1),Status[j]==k);
    for(int j=0;j<4;j++)for(int k=0;k<2;k++)Show(FName("PadStatus",j*2+k+1),!S.Phase&&Members.IsValidIndex(j)&&Members[j]->Ready==bool(k));
}
