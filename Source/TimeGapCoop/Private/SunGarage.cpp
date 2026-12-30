#include "CityCar.h"
#include "Facility.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/GameStateBase.h"
#include "Engine/World.h"

namespace SunGarage {
constexpr double CycleSeconds=2.84;
constexpr double StorageCm=151.;
constexpr double CapGripCm=215.;
constexpr double TrackCm=437.;
constexpr double RamCm=24.;
double Smooth(double T){
    const double A=FMath::Clamp(T,0.,1.);
    return A*A*(3.-2.*A);
}
}

double ACityCar::LiftClock()const {
    const auto* Clock=GetWorld()->GetGameState();
    return Clock?Clock->GetServerWorldTimeSeconds():GetWorld()->GetTimeSeconds();
}
bool ACityCar::Lifting()const{
    return LiftClock()-Berth.Switched<SunGarage::CycleSeconds;
}
bool ACityCar::AtLift()const{
    const FVector Offset=GetActorLocation()-Berth.Slot;
    return !Berth.Slot.IsNearlyZero()&&FMath::Abs(Offset.X)<86.&&FMath::Abs(Offset.Y)<157.&&
        FMath::Abs(Offset.Z)<15.&&FMath::Abs(GetActorForwardVector().Y)>.928;
}
void ACityCar::OperateLift(AFacilityController* C){
    if(!HasAuthority()||!C||!C->PlayerState)return;
    if(SeatIndex(C->PlayerState)!=0){C->Whisper(TEXT("Подъёмником управляет водитель"));return;}
    if(Lifting())return;
    if(!AtLift()){C->Whisper(TEXT("Верните ровер на своё место в гараже"));return;}
    if(FMath::Abs(Motion.Speed)>=1.f){C->Whisper(TEXT("Остановите ровер под захватом"));return;}
    GasIn=WheelIn=Motion.Speed=0;Stop=true;
    Berth.Switched=LiftClock();
    Berth.Raised=!Berth.Raised;
    Snapshot();ForceNetUpdate();
    UE_LOG(LogTemp,Display,TEXT("CITY_GARAGE_CAP car=%s driver=%d raised=%d slot_error=%.2f"),*GetName(),C->PlayerState->GetPlayerId(),Berth.Raised,FVector::Dist2D(GetActorLocation(),Berth.Slot));
}

void ACityCar::UpdateCanopy(){
    using namespace SunGarage;
    if(Berth.Slot.IsNearlyZero()){
        Spindle->SetVisibility(false,true);
        return;
    }
    if(!Spindle->IsVisible())Spindle->SetVisibility(true,true);
    const double Elapsed=FMath::Clamp((LiftClock()-Berth.Switched)/CycleSeconds,0.,1.);
    const double Phase=Berth.Raised?Elapsed:1.-Elapsed;
    // The head moves first. A short seating dwell precedes load transfer.
    const double Engage=Smooth(Phase/.405);
    const double Carry=Smooth((Phase-.506)/.494);
    const double Lower=Engage*(1.-Carry);
    const FVector Origin=Berth.Slot-FVector(0,0,105);
    const FQuat Rail=FRotator(0,90,0).Quaternion();
    const FVector Body=Carriage->GetComponentLocation();
    const FVector Cradle=Origin+FVector(0,0,StorageCm);
    const FVector Offset=(Body-Origin)*Lower;
    // A rover can enter nose first or back under its own carriage.
    const double Pivot=Smooth(Phase/.257)*(1.-Smooth((Phase-.681)/.319));
    const FQuat Axis=FQuat::Slerp(Rail,Carriage->GetComponentQuat(),Pivot);
    Spindle->SetWorldLocationAndRotation(Origin+FVector(Offset.X,Offset.Y,TrackCm),Axis);
    const double Grip=FMath::Lerp(StorageCm,Body.Z-Origin.Z,Lower)+CapGripCm;
    MagneticHead->SetRelativeLocation(FVector(0,0,Grip-TrackCm));
    Pistons->SetRelativeScale3D(FVector(1,1,FMath::Max(.01,(TrackCm-Grip-RamCm)/100.)));
    if(Carry>0.){
        if(!SunCap->IsUsingAbsoluteLocation())SunCap->SetAbsolute(true,true,false);
        SunCap->SetWorldLocationAndRotation(FMath::Lerp(Body,Cradle,Carry),Axis);
    }else if(SunCap->IsUsingAbsoluteLocation()){
        SunCap->SetAbsolute(false,false,false);
        SunCap->SetRelativeLocationAndRotation(FVector::ZeroVector,FRotator::ZeroRotator);
    }
}
