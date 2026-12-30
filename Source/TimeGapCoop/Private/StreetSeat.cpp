#include "Facility.h"
#include "CitySection.h"
#include "Misc/FileHelper.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace {
using V=FVector;
constexpr double HipClearance=40.35;
constexpr double PlankTop=49.8;
bool StreetLanding(UWorld* World,const FStreetRest& Seat,const FCollisionQueryParams& Trace,V& Out){
    const FRotator Look(0.,Seat.Heading,0.);
    const V From=Seat.World;
    const double Deck=From.Z-HipClearance-Seat.Drop;
    const V Up(0,0,1);
    for(const V Step:{V(83.,0.,0.),V(109.,0.,0.),V(90.,84.,0.),V(90.,-84.,0.),V(149.,0.,0.),V(150.,80.,0.),V(150.,-80.,0.)}){
        const V Landing=From+Look.RotateVector(Step);
        FHitResult Floor;
        if(!World->LineTraceSingleByChannel(Floor,Landing+Up*22.,Landing-Up*156.,ECC_Visibility,Trace)
           ||Floor.ImpactNormal.Z<.72||FMath::Abs(Floor.ImpactPoint.Z-Deck)>33.)continue;
        Out=Floor.ImpactPoint+Up*93.;
        if(World->OverlapBlockingTestByChannel(Out,FQuat::Identity,ECC_Pawn,FCollisionShape::MakeCapsule(36,90),Trace)
           ||World->LineTraceTestByChannel(From+Up*39.,Out+Up*39.,ECC_Visibility,Trace))continue;
        return true;
    }
    return false;
}
void ScanBenches(UWorld* World,TArray<FTransform>& CityBenches){
    CityBenches.Reset();
    static const FName SeatName(TEXT("SM_PublicSeat"));
    for(TActorIterator<ACitySection> It(World);It;++It){
        if(!It->GetLevel()||!It->GetLevel()->bIsVisible)continue;
        TInlineComponentArray<UInstancedStaticMeshComponent*> Parts;
        It->GetComponents(Parts);
        for(const auto* Part:Parts){
            if(!Part->GetStaticMesh()||Part->GetStaticMesh()->GetFName()!=SeatName||!Part->IsRegistered())continue;
            for(int j=0;j<Part->GetInstanceCount();++j){
                FTransform Seat;
                if(Part->GetInstanceTransform(j,Seat,true))CityBenches.Add(Seat);
            }
        }
    }
}
FStreetRest LocalSlot(const FTransform& T,double Offset){
    FStreetRest Seat;
    Seat.World=T.TransformPosition(V(Offset,-6.6,PlankTop))+V(0.,0.,HipClearance);
    Seat.Heading=FRotator::NormalizeAxis(T.Rotator().Yaw-90.);
    Seat.Drop=PlankTop*T.GetScale3D().Z;
    return Seat;
}

}

bool AFacilityState::BenchNear(V P,FStreetRest& Result)const{
    if(!InTown())return false;
    const double Time=GetWorld()->GetTimeSeconds();
    if(Time>BenchScan+3.75){
        ScanBenches(GetWorld(),CityBenches);BenchScan=Time;
    }
    double ClosestSq=FMath::Square(149.);
    bool Found=false;
    for(const auto& T:CityBenches){
        if(V::DistSquared2D(P,T.GetLocation())>FMath::Square(215.))continue;
        const auto Local=T.InverseTransformPosition(P);
        if(Local.Y>-23.||Local.Z<48.||Local.Z>141.)continue;
        for(double Offset:{-43.,43.}){
            const auto Choice=LocalSlot(T,Offset);
            const V Slot=Choice.World;
            const double Distance=V::DistSquared(P,Slot);
            if(Distance>ClosestSq)continue;
            bool Taken=false;
            for(const APlayerState* Person:PlayerArray){
                const ACoopCharacter* Other=Person?Cast<ACoopCharacter>(Person->GetPawn()):nullptr;
                if(Other&&Other->Rest.Epoch==D.Epoch&&Other->AtBench()&&V::DistSquared(Other->Rest.World,Slot)<FMath::Square(64.)){Taken=true;break;}
            }
            if(Taken)continue;
            Found=true;ClosestSq=Distance;
            Result=Choice;Result.Epoch=D.Epoch;
        }
    }
    return Found;
}

void ACoopCharacter::ApplyRest(){
    if(!AtBench()&&!AppliedSeat)return;
    AppliedSeat=AtBench();
    auto* Move=GetCharacterMovement();
    if(AppliedSeat){
        StopJumping();
        UnCrouch();
        SetBase(static_cast<FMovementBaseInterfaceData*>(nullptr));
        Move->StopMovementImmediately();Move->DisableMovement();
        SetActorEnableCollision(false);
    }
    if(HasAuthority()||IsLocallyControlled()||AppliedSeat){
        SetActorLocationAndRotation(Rest.World,FRotator(0.,Rest.Heading,0.),false,nullptr,ETeleportType::TeleportPhysics);
    }
    if(!AppliedSeat){
        SetActorEnableCollision(true);
        Move->SetMovementMode(MOVE_Walking);
    }
}

void AFacilityState::StreetSeat(AFacilityController* C){
    if(!HasAuthority()||!InTown()||!C||!C->PlayerState||InCar(C->PlayerState))return;
    auto* R=Cast<ACoopCharacter>(C->GetPawn());
    if(!R)return;
    const int32 User=C->PlayerState->GetPlayerId();
    if(Mail.Keeper==User)return;
    FCollisionQueryParams Trace(SCENE_QUERY_STAT(SeatClearance),false,R);
    const V Up(0,0,1);
    if(R->AtBench()){
        const FRotator Look(0.,R->Rest.Heading,0.);
        V Out;
        if(StreetLanding(GetWorld(),R->Rest,Trace,Out)){
            R->Rest=FStreetRest{};R->Rest.World=Out;R->Rest.Heading=Look.Yaw;
            R->ApplyRest();C->ClientSetRotation(FRotator(-12.,Look.Yaw,0.),true);
            R->ForceNetUpdate();C->Whisper(FString());
            UE_LOG(LogTemp,Display,TEXT("CITY_BENCH stand=%d x=%.2f y=%.2f"),User,Out.X,Out.Y);
            return;
        }
        C->Whisper(TEXT("Освободите проход у скамьи"));return;
    }
    if(!R->GetCharacterMovement()->IsMovingOnGround()||R->bIsCrouched)return;
    FStreetRest Next;
    if(!BenchNear(R->GetActorLocation(),Next))return;
    if(GetWorld()->LineTraceTestByChannel(R->GetActorLocation()+Up*42.,Next.World+Up*42.,ECC_Visibility,Trace))return;
    V Standing;
    if(!StreetLanding(GetWorld(),Next,Trace,Standing)){C->Whisper(TEXT("Освободите место перед скамьёй"));return;}
    Next.Drop=Next.World.Z-HipClearance-(Standing.Z-93.);
    Next.Began=GetServerWorldTimeSeconds();
    R->Rest=Next;R->ApplyRest();
    C->ClientSetRotation(FRotator(-7.3,Next.Heading+164.,0.),true);
    C->Whisper(FString());R->ForceNetUpdate();
    UE_LOG(LogTemp,Display,TEXT("CITY_BENCH sit=%d x=%.2f y=%.2f z=%.2f places=%d"),User,Next.World.X,Next.World.Y,Next.World.Z,CityBenches.Num()*2);
}


#if !UE_BUILD_SHIPPING
int32 CitySeatSurvey(UWorld* World,const FString& Root){
    TArray<FTransform> Seats;
    ScanBenches(World,Seats);
    FCollisionQueryParams Trace(SCENE_QUERY_STAT(SeatSurvey),false);
    FString Body=TEXT("index\tposition\tx_cm\ty_cm\tyaw\tclear\tstand_x\tstand_y\tground_z\n");
    int32 Blocked=0;
    for(int j=0;j<Seats.Num();++j)for(double Offset:{-43.,43.}){
        const auto Slot=LocalSlot(Seats[j],Offset);
        V Out=V::ZeroVector;
        const bool Pass=StreetLanding(World,Slot,Trace,Out);
        if(!Pass)++Blocked;
        Body+=FString::Printf(TEXT("%d\t%d\t%.2f\t%.2f\t%.2f\t%d\t%.2f\t%.2f\t%.2f\n"),
            j+1,int(Offset>0)+1,Slot.World.X,Slot.World.Y,Slot.Heading,int(Pass),Out.X,Out.Y,Out.Z-93.);
    }
    UE_LOG(LogTemp,Display,TEXT("CITY_SEAT_SURVEY benches=%d places=%d blocked=%d"),Seats.Num(),Seats.Num()*2,Blocked);
    return int32(!FFileHelper::SaveStringToFile(Body,*(Root/TEXT("Benches.tsv")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))+
        int32(Seats.IsEmpty())+Blocked;
}
#endif
