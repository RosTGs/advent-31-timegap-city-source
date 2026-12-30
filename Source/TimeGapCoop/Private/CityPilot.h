#pragma once
#include "Facility.h"
#if WITH_EDITOR && !UE_BUILD_SHIPPING
// Only the deterministic local test runner uses this path planner. It supplies movement input to the local pawn.
struct FCityPilot {
    AFacilityState* S=nullptr;
    AFacilityController* C=nullptr;
    ACoopCharacter* R=nullptr;
    FVector P,Last,Goal,Offset,Origin,FixedTarget;
    TArray<FVector> Plan;
    int32 State=0,Epoch=-1,Station=-1,RouteCount=0,Restarts=0;
    double Walked=0,PeakStep=0,ArriveAt=0,Idle=0,DesiredRange=27,Centre=0;
    bool Fast=false,Sprinting=false;
    void Begin(int32 Key,FVector Aim,double Range,bool CanRun);
    void Update(AFacilityState* City,AFacilityController* Controller,ACoopCharacter* Robot,float Dt);
    void Halt(int32 Code);
    void Sprint(bool On);
    bool Calculate();
    bool Pass(FVector A,FVector B)const;
};
#endif
