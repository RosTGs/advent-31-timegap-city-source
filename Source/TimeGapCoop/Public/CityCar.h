#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CityCar.generated.h"

class ACoopCharacter;
class AFacilityController;
class UBoxComponent;
class UStaticMeshComponent;
USTRUCT()
struct FArcDriveFrame {
    GENERATED_BODY()
    UPROPERTY() FVector_NetQuantize10 P;
    UPROPERTY() float Angle=0;
    UPROPERTY() float Speed=0;
    UPROPERTY() float Steer=0;
    UPROPERTY() bool BrakeLamp=false;
    UPROPERTY() bool CrewBrake=false;
    UPROPERTY() int32 Generation=0;
};
USTRUCT()
struct FCanopyBerth {
    GENERATED_BODY()
    UPROPERTY() FVector_NetQuantize10 Slot=FVector::ZeroVector;
    UPROPERTY() double Switched=-100.;
    UPROPERTY() bool Raised=false;
};
UCLASS()
class TIMEGAPCOOP_API ACityCar : public AActor {
    GENERATED_BODY()
public:
    ACityCar();
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out)const override;
    virtual void BeginPlay()override;
    virtual void Tick(float Dt)override;
    virtual void CalcCamera(float Dt,FMinimalViewInfo& Out)override;
    UPROPERTY(BlueprintReadOnly,Replicated) TArray<int32> Seats;
    UPROPERTY(ReplicatedUsing=ReceiveDrive) FArcDriveFrame Motion;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UBoxComponent> Hull;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Carriage;
    UPROPERTY(Replicated) FCanopyBerth Berth;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> SunCap;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> MagneticHead;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Spindle;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Pistons;
    FVector HomeBay()const{return FVector(Berth.Slot)-FVector(0,0,105);}
    bool AtLift()const;
    bool Lifting()const;
    void OperateLift(AFacilityController* C);
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Wheels;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Riders;
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Harness;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Helm;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> StopLights;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> ReverseLights;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Indicator;
    void UpdateLights(bool Braking,bool Backing,float Wheel,double ServerTime);
    UPROPERTY(Transient) TObjectPtr<class USkeletalMeshComponent> Drivers[4];
    UPROPERTY(Transient) TObjectPtr<class UCityRig> Uniforms[4];
#if WITH_EDITOR && !UE_BUILD_SHIPPING
    bool ShowingCrew=false;
    void SeatPreview(int32 First,float Steering,bool Sunshine=false);
#endif
    UFUNCTION() void ReceiveDrive();
    UFUNCTION(BlueprintPure) float RoadSpeed()const{return Motion.Speed;}
    UFUNCTION(BlueprintPure) int32 SeatIndex(const APlayerState* Passenger)const;
    bool Board(AFacilityController* C);
    bool ExitSeat(AFacilityController* C,bool Forced=false);
    void Control(AFacilityController* C,float Gas,float Wheel,bool Brake);
    void Dock(FVector P,float Yaw);
    int Count()const;
    FVector RiderPoint(int Index)const;
    float RoadPitch=0.f,RoadRoll=0.f,TireGap=-1.f;
    int32 GroundedTires=0;
    int32 LastShow=-1;
    UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> FinishMID;
    float SurveyWheels();
    // Backing aid is local to the seated driver. The server owns motion and collisions.
    UPROPERTY(Transient) TObjectPtr<class UTextureRenderTarget2D> ParkingView;
    bool ParkingActive=false;
    int32 ParkingFrames=0;
    float RearGapCm=600.f;
    FVector2D ParkingGuide(const double RunCm,const double SideCm)const;
    float AxleDegrees()const;
    FVector SpawnPoint=FVector::ZeroVector;
    float SpawnAngle=0;
private:
    int32 LastPalette[4]={-1,-1,-1,-1};
    void Dress(int32 Seat,int32 Model,bool Helmet);
    void Advance(float Dt);
    void SyncModel(float Dt);
    void UpdateParkingView();
    void UpdateCanopy();
    double LiftClock()const;
    UPROPERTY(Transient) TObjectPtr<class USceneCaptureComponent2D> TailCamera;
    double ShowParkingUntil=-100.,LastCaptureAt=-100.;
    double ParkingCurvature=0.;
    void Snapshot();
    FVector LastP=FVector::ZeroVector;
    double LastInput=-20,RepTime=0;
    float GasIn=0,WheelIn=0,RollAngle=0,LookYaw=0;
    float BodyRoll=0,BodyPitch=0,PreviousSpeed=0,FilteredAccel=0;
    int32 KnownGeneration=-1;
    bool Stop=true,HasCamera=false;
};
