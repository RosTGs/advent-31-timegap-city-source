#include "Facility.h"
#include "Meridian.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"

namespace
{
bool PrepareSignal(AFacilityState* Owner,TObjectPtr<UInstancedStaticMeshComponent>& Row,const TCHAR* Group,const TCHAR* Style)
{
    if(!Row){
        const FString MeshId=FString::Printf(TEXT("SM_%s%s"),Group,Style);
        const FString Path=FString::Printf(TEXT("/Game/TimeGap/City/Models/%s.%s"),*MeshId,*MeshId);
        auto* Mesh=LoadObject<UStaticMesh>(nullptr,*Path);
        if(!ensureMsgf(Mesh,TEXT("City progress indicator %s"),*MeshId))return false;
        Row=NewObject<UInstancedStaticMeshComponent>(Owner);
        Row->SetMobility(EComponentMobility::Movable);
        Row->SetCanEverAffectNavigation(false);
        Row->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Row->SetGenerateOverlapEvents(false);
        Row->SetCastShadow(false);
        Row->SetStaticMesh(Mesh);
        if(FCString::Strcmp(Group,TEXT("Meridian"))==0)Row->SetCullDistances(0,21850);
        Row->RegisterComponent();
    }
    Row->ClearInstances();
    return true;
}
}

// The entrance and the central dial share the replicated progress mask.
// Local rebuilds cover new arrivals, a change of route and saved campaigns.
void AFacilityState::UpdateWaySigns(){
    if(!Library||Library->Bays.Num()!=46||GetNetMode()==NM_DedicatedServer)return;
    const int32 Goal=TownTarget();
    if(RoadMarks[2]&&MeridianMarks[2]&&MarkedGoal==Goal&&MarkedRooms==Completed)return;
    static const TCHAR* Styles[]={TEXT("Open"),TEXT("Target"),TEXT("Success")};
    for(int i=0;i<3;i++){
        if(!PrepareSignal(this,RoadMarks[i],TEXT("Seaglass"),Styles[i]))return;
        if(!PrepareSignal(this,MeridianMarks[i],TEXT("Meridian"),Styles[i]))return;
    }
    TArray<FTransform> Rows[3],Dials[3];
    for(const auto& B:Library->Bays){
        if(B.Number<1||B.Number>46)continue;
        const bool Done=(Completed&(uint64(1)<<(B.Number-1)))!=0;
        const int State=Done?2:(B.Number==Goal?1:0);
        Dials[State].Add(Meridian::Mount(B.Number));
        if(B.Number==1)continue;
        const double Seat=FMath::Min(435.,B.Size.Y*50.-216.);
        const auto Socket=B.World(FVector(-132.,Seat,232.2));
        Rows[State].Emplace(FRotator(0,B.Heading,0),Socket);
    }
    for(int i=0;i<3;i++){
        if(Rows[i].Num())RoadMarks[i]->AddInstances(Rows[i],false,true,false);
        if(Dials[i].Num())MeridianMarks[i]->AddInstances(Dials[i],false,true,false);
        StreetFlagTotals[i]=RoadMarks[i]->GetInstanceCount();
        MeridianTotals[i]=MeridianMarks[i]->GetInstanceCount();
    }
    MarkedRooms=Completed;
    MarkedGoal=Goal;
}
