#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CityVista.generated.h"

class AFacilityController;
class AFacilityState;
class UBoxComponent;
class UStaticMeshComponent;
struct FCityAddress;

USTRUCT()
struct FVistaTrip {
    GENERATED_BODY()
    UPROPERTY() bool Upper=false;
    UPROPERTY() bool Moving=false;
    UPROPERTY() double Leave=0.;
    UPROPERTY() double Arrive=0.;
    UPROPERTY() int32 Generation=0;
    UPROPERTY() int32 Epoch=0;
    UPROPERTY() TArray<int32> Crew;
    UPROPERTY() TArray<FVector_NetQuantize10> Slots;
};

UCLASS()
class TIMEGAPCOOP_API ACityVista : public AActor {
    GENERATED_BODY()
public:
    ACityVista();
    virtual void BeginPlay()override;
    virtual void Tick(float Dt)override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Props)const override;
    static FCityAddress Address();
    static FVector Origin(){return FVector(54619.1261,-15398.3318,17.8);}
    static FVector Park(){return FVector(54962.4653,-13354.0951,0.);}
    static FVector Centre(){return FVector(55688.7277,-17497.5432,10538.1);}
    constexpr static double Rise=10520.3;
    constexpr static float Azimuth=117.f;
    constexpr static int RouteID=47;
    UPROPERTY(Replicated) FVistaTrip Trip;
    bool Operate(AFacilityController* Controller);
    void ResetTrip();
    FString Guide(FVector Point)const;
    double Travel(double Now)const;
    double CabinZ()const;
    static int32 Viewpoint(FVector Point);
    static FVector Focus(int32 Index);
    static FString Caption(int32 Index);
private:
    UPROPERTY() TObjectPtr<UBoxComponent> Floor;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Cabin;
    UPROPERTY() TArray<TObjectPtr<UBoxComponent>> Barriers;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Panels;
    TWeakObjectPtr<class ACoopCharacter> Seated;
    int32 LastSeen=-1;
    void Refresh(double Z);
    bool OnDeck(FVector Local)const;
    int CallFrom(FVector Local)const;
    void Place(AFacilityState* City,double Height,bool Finish);
};
