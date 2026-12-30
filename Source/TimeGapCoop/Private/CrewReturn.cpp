#include "Facility.h"
#include "CityCar.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/CharacterMovementComponent.h"

// Each client moves its own overview camera. Roles and private panels stay with the operator.
void AFacilityController::WatchCrew(AFacilityState* S,float Dt){
    auto* Lens=Cast<ACameraActor>(GetViewTarget());
    if(!Lens||!S||!S->Library)return;
    TArray<ACoopPlayerState*,TInlineAllocator<4>> Crew;
    for(APlayerState* User:S->PlayerArray){
        auto* Member=Cast<ACoopPlayerState>(User);
        if(Member&&Member->Participates&&Member->GetPawn())Crew.Add(Member);
    }
    if(Crew.IsEmpty()){
        Following=SeenRobot=INDEX_NONE;
        Lens->SetActorLocationAndRotation(S->Bay().World({70,-320,540}),FRotator(-22,S->Bay().Heading+16,0));
        return;
    }
    // The player list and its pawn channels can arrive in separate replication frames.
    if(Following==INDEX_NONE&&(S->ParticipantCount<1||Crew.Num()<S->ParticipantCount))return;
    Crew.Sort([](const ACoopPlayerState& A,const ACoopPlayerState& B){return A.GetPlayerId()<B.GetPlayerId();});
    int Index=Crew.IndexOfByPredicate([this](const ACoopPlayerState* P){return P->GetPlayerId()==Following;});
    if(Index==INDEX_NONE)Index=0;
    else if(FocusNext)Index=(Index+1)%Crew.Num();
    auto* Selected=Crew[Index];
    auto* Body=Selected->GetPawn();
    auto* Vehicle=S->InCar(Selected);
    const bool Snap=FocusNext||Following!=Selected->GetPlayerId()||FocusEpoch!=S->D.Epoch||FollowCar.Get()!=Vehicle;
    FocusEpoch=S->D.Epoch;
    FocusNext=false;
    Following=Selected->GetPlayerId();
    SeenRobot=Selected->Preset+1;
    FollowCar=Vehicle;
    const bool Low=Cast<ACharacter>(Body)&&CastChecked<ACharacter>(Body)->bIsCrouched;
    FVector Focus=Vehicle?Vehicle->GetActorLocation()+FVector(0,0,45):Body->GetActorLocation()+FVector(0,0,Low?24:38);
    if(Snap){
        const double Yaw=Vehicle?Vehicle->GetActorRotation().Yaw+(Vehicle->SeatIndex(Selected)%2?19.:-19.):Body->GetActorRotation().Yaw-18.;
        SetControlRotation(FRotator(Vehicle?-17.:-14.,Yaw,0));
    }
    FRotator Aim=GetControlRotation().GetNormalized();
    Aim.Pitch=FMath::Clamp(Aim.Pitch,-58.,Low?2.:12.);
    Aim.Roll=0.;
    if(Vehicle&&!Snap){
        const double Yaw=Vehicle->GetActorRotation().Yaw+(Vehicle->SeatIndex(Selected)%2?19.:-19.);
        Aim.Yaw=FMath::FInterpTo(Aim.Yaw,Aim.Yaw+FMath::FindDeltaAngleDegrees(Aim.Yaw,Yaw),Dt,2.7);
    }
    SetControlRotation(Aim);
    const double Range=Vehicle?890.:Low?286.:386.;
    FVector Target=Focus-Aim.Vector()*Range;
    FCollisionQueryParams Filter(SCENE_QUERY_STAT(CityObserver),false,Body);
    Filter.AddIgnoredActor(this);
    Filter.AddIgnoredActor(S);
    if(Vehicle)Filter.AddIgnoredActor(Vehicle);
    for(auto* Member:Crew)Filter.AddIgnoredActor(Member->GetPawn());
    FHitResult Impact;
    if(GetWorld()->SweepSingleByChannel(Impact,Focus,Target,FQuat::Identity,ECC_Visibility,FCollisionShape::MakeSphere(12.),Filter)){
        Target=Impact.Location+Aim.Vector()*3.;
    }
    if(!Snap){
        FVector From=Lens->GetActorLocation();
        if(FVector::Dist(From,Target)<185.){
            auto Smoothed=FMath::VInterpTo(From,Target,Dt,16.f);
            if(!GetWorld()->LineTraceTestByChannel(Focus,Smoothed,ECC_Visibility,Filter))Target=Smoothed;
        }
    }
    Lens->GetCameraComponent()->SetFieldOfView(Vehicle?73.f:76.f);
    Lens->SetActorLocationAndRotation(Target,(Focus-Target).Rotation());
}

void AFacilityController::JoinAtGarage(AFacilityState* S){
    auto* PS=GetPlayerState<ACoopPlayerState>();
    auto* R=Cast<ACoopCharacter>(GetPawn());
    if(!HasAuthority()||!PS||PS->Participates||PS->Ready||!S||!S->InTown()||!R||!S->Library||S->Library->Bays.IsEmpty())return;
    const FVector Dock=S->Library->Bays[0].Parking;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(CityReentry),false,R);
    for(int Step=0;Step<16;Step++){
        const double Dx=Step%2==0?218.:-218.;
        const FVector Pad=Dock+FVector(Dx+((Step/2)%2?76.:-76.),-275.-(Step/4)*89.,0.);
        FHitResult Floor;
        if(!GetWorld()->LineTraceSingleByChannel(Floor,Pad+FVector(0,0,87),Pad-FVector(0,0,61),ECC_Visibility,Query))continue;
        if(Floor.ImpactNormal.Z<.91||FMath::Abs(Floor.ImpactPoint.Z-Dock.Z)>24.)continue;
        FVector Position=Floor.ImpactPoint+FVector(0,0,94.);
        bool Blocked=GetWorld()->OverlapBlockingTestByChannel(Position,FQuat::Identity,ECC_Pawn,FCollisionShape::MakeCapsule(37.,90.),Query);
        for(const auto& Other:S->PlayerArray){
            if(Other&&Other!=PS&&Other->GetPawn()&&FVector::Dist(Other->GetPawn()->GetActorLocation(),Position)<83.)Blocked=true;
        }
        if(Blocked)continue;
        R->SetActorLocationAndRotation(Position,FRotator(0.,90.,0.),false,nullptr,ETeleportType::TeleportPhysics);
        R->SetActorHiddenInGame(false);R->SetActorEnableCollision(true);
        R->GetCharacterMovement()->StopMovementImmediately();
        R->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
        PS->Participates=true;PS->Ready=true;
        PS->ForceNetUpdate();R->ForceNetUpdate();
        SetControlRotation(FRotator(-9.,90.,0.));ClientSetRotation(FRotator(-9.,90.,0.),true);
        UE_LOG(LogTemp,Display,TEXT("CITY_GARAGE_RETURN member=%d pad=%d"),PS->GetPlayerId(),Step);
        return;
    }
    ClientMessage(TEXT("У гаража занято   •   нажмите F ещё раз после освобождения места"));
}
