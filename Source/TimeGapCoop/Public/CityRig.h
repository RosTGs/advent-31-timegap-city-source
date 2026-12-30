#pragma once
#include "CoreMinimal.h"
#include "Components/PoseableMeshComponent.h"
#include "CityRig.generated.h"

class AFacilityState;
class ACoopCharacter;

// The authored Animation Blueprint remains the single source of locomotion and actions.
// This final mesh follows it, then adapts contacts to the current prop and character.
UCLASS()
class TIMEGAPCOOP_API UCityRig : public UPoseableMeshComponent {
    GENERATED_BODY()
public:
    UCityRig();
    static UCityRig* Fit(USkeletalMeshComponent* Base,int32 Model);
    virtual void TickComponent(float DeltaTime, ELevelTick Type,FActorComponentTickFunction* Tick) override;
    virtual void OnComponentDestroyed(bool DestroyingHierarchy) override;
    UPROPERTY(BlueprintReadOnly) FVector LeftGoal=FVector::ZeroVector;
    UPROPERTY(BlueprintReadOnly) FVector RightGoal=FVector::ZeroVector;
    UPROPERTY(BlueprintReadOnly) float LeftMix=0;
    UPROPERTY(BlueprintReadOnly) float RightMix=0;
    UPROPERTY(BlueprintReadOnly) float HandError=0;
    UPROPERTY(BlueprintReadOnly) FString PropName;
    UFUNCTION(BlueprintCallable,Category="City|Check") FString AnimationTrace()const;
    UFUNCTION(BlueprintPure,Category="City|Check") float HelmetHeight()const;
    bool WearingWorkshopShell() const;
#if WITH_EDITOR
    FVector ShellCeiling()const;
#endif
    void BlendNextClip();
    UFUNCTION(BlueprintPure,Category="City|Check") FVector SoleReport(bool Right)const;
    UFUNCTION(BlueprintPure,Category="City|Check") FVector SoleSource(bool Right)const;
    int32 Seat=INDEX_NONE;
    bool Helmet=true;
    double WaveBackUntil=-100.;
    float PedalError=0;
    float RoofMargin=0;
private:
    UPROPERTY() TObjectPtr<USkeletalMeshComponent> Source;
    UPROPERTY(Transient) TObjectPtr<class UMaterialInterface> Enamel;
    UPROPERTY(Transient) TObjectPtr<class UCityFinish> Suit;
    UPROPERTY(Transient) TObjectPtr<UStaticMesh> StreetShell;
    UPROPERTY(Transient) TObjectPtr<UStaticMesh> WorkshopShell;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Mask;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Eyes;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> LeftBand;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> RightBand;
    UPROPERTY() TArray<TObjectPtr<UStaticMesh>> Glyphs;
    int32 Preset=-1, CurrentEye=-1;
    struct FFooting {
        FVector LastBall=FVector::ZeroVector,Plant=FVector::ZeroVector,Offset=FVector::ZeroVector;
        double LastHeight=0,Clearance=0,Reference=0;
        bool Known=false,Fixed=false;
    };
    FFooting Support[2];
    void Stand(ACoopCharacter*,AFacilityState*,float);
    double Heel(int Side,const FTransform& Ankle,const FTransform& Toe)const;
    void Wardrobe(int32 Model);
    UStaticMeshComponent* Piece(USceneComponent* Anchor);
    void Solve(FVector Goal,float Alpha,bool Right);
    float DuckWeight=0;
    float RescueMix=0;
    int32 RescuePose=0;
    int32 GraspEpoch=INDEX_NONE;
    void Assist(ACoopCharacter* R,int32 Pose,double Now,float Dt);
    TArray<FTransform> LowPose,LastClip;
    float FadeSeconds=0;
    void Sit(class ACityCar* Car,double Now);
    void Duck(ACoopCharacter* R,int Head,double Scale,const FQuat& Neutral);
    void Grips(ACoopCharacter* R,AFacilityState* S,double Now,float DeltaTime);
};
