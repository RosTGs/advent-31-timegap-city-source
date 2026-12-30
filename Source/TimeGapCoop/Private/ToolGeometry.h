#pragma once
#include "CoreMinimal.h"
#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Character.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"

// Points are measured in mesh centimetres. Each grip moves with the tool through its whole stroke.
// Long-handled tools turn about the hand. The head of a brush stays tangent to the paving.
namespace CityTool
{
// Position of the displayed body relative to its collision capsule. Follow the visual
// network correction on all three axes. Floor tools keep their base on the surface.
inline FTransform BodyFrame(const ACharacter* Worker)
{
    const auto* Body=Worker?Worker->GetMesh():nullptr;
    if(!Body||Worker->IsLocallyControlled())return FTransform::Identity;
    FVector Shift=Body->GetRelativeLocation()-Worker->GetBaseTranslationOffset();
    Shift.Z=FMath::Clamp(Shift.Z,-33.,33.);
    const auto Extra=Body->GetRelativeRotation().Quaternion()*Worker->GetBaseRotationOffset().Inverse();
    return FTransform(FRotator(0.,Extra.Rotator().Yaw,0.),Shift.GetClampedToMaxSize(64.));
}
inline FVector PhaseGrip(){return {50.7,0.,45.2};}
inline FVector PulseOrigin(){return {32.,18.,29.};}
inline bool FloorTool(const FName Key)
{
    return Key=="MoonBroom"||Key=="Trimmer"||Key=="Mop"||Key=="Spade"||Key=="Vacuum";
}
inline FVector Grip(const FName Key, const ACharacter* Actor)
{
    const double Drop=FMath::Clamp((88.-Actor->GetCapsuleComponent()->GetScaledCapsuleHalfHeight())/34.,0.,1.);
    if(Key=="Mop")return {-68.+16.*Drop,-6.+1.5*Drop,133.-26.*Drop};
    if(Key=="Spade")return {-74.9+18.*Drop,0.,129.-31.*Drop};
    if(Key=="Vacuum")return {-54.+3.*Drop,-11.,84.-4.*Drop};
    if(Key=="Pry")return {-9.,0.,0.};
    if(Key=="Parer")return {0.,0.,-1.};
    if(Key=="GrabCoil")return {-4.7,0.,-6.};
    if(Key=="Hose")return {-9.,0.,-8.};
    if(Key=="Roller")return {-1.,0.,-23.};
    return {-64.+3.*Drop,-13.4,82.3-3.*Drop};
}
inline double FloorZ(const ACharacter* Actor)
{
    const auto& Base=Actor->GetCharacterMovement()->CurrentFloor;
    return Base.IsWalkableFloor()?Base.HitResult.ImpactPoint.Z-Actor->GetActorLocation().Z:
        -Actor->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()-2.;
}
inline void Swing(UStaticMeshComponent* Mesh, ACharacter* Actor,const FTransform& Rest,double Stroke,double Sweep,FVector& Location,FRotator& Pose,bool DualBrush=false)
{
    if(!Mesh->ComponentTags.IsValidIndex(1))return;
    const FName Key=Mesh->ComponentTags[1];
    const FVector Lever=Grip(Key,Actor)*Rest.GetScale3D();
    const double Hand=Rest.GetTranslation().Y<0?-1.:1.;
    const bool Long=FloorTool(Key);
    const double X=Key=="MoonBroom"?16.:Key=="Mop"?29.:Long?20.:28.;
    const FVector Palm(X+2.7*Stroke,Hand*(22.+3.2*Sweep),Key=="Roller"?24.+11.*Stroke:23.+3.2*Stroke);
    if(Long){
        const bool Blade=Key=="Spade";
        Pose=FRotator(Blade?4.5*Stroke:0.,Hand*((Hand<0?-11.:1.)+14.5*Sweep),0.);
        if(DualBrush&&Key=="MoonBroom"){
            // Each handle is an original right-handed mould. Solve its own swivel from
            // grip to spindle. Both spinning heads translate together in the stroke.
            // The bristles and illuminated halo fit inside a 41.6 cm circle at scale 1.
            const double Lateral=Hand*51.+14.*Sweep-Palm.Y;
            const double Radius=FMath::Max(Lever.Size2D(),1.);
            const double Heading=FMath::Asin(FMath::Clamp(Lateral/Radius,-1.,1.));
            Pose.Yaw=FMath::RadiansToDegrees(Heading-FMath::Atan2(-Lever.Y,-Lever.X));
        }
        Location=Palm-Pose.RotateVector(Lever);
        const double Bottom=Mesh->GetStaticMesh()->GetBoundingBox().Min.Z*Rest.GetScale3D().Z;
        const double Height=Key=="Vacuum"?4.:Key=="Trimmer"?1.7:Blade?6.-10.4*Stroke:.52;
        Location.Z=FloorZ(Actor)-Bottom+Height;
    }else{
        if(Key=="Pry")Pose=FRotator(16.+23.*Stroke,-11.+16.*Sweep,7.*Stroke);
        if(Key=="Parer")Pose=FRotator(-21.-32.*Stroke,29.*Sweep,16.*Sweep);
        if(Key=="Roller")Pose=FRotator(-8.+16.*Stroke,17.*Sweep,0.);
        if(Key=="GrabCoil")Pose=FRotator(-17.*Stroke,16.*Sweep,0.);
        Location=Palm-Pose.RotateVector(Lever);
    }
    auto Offset=BodyFrame(Actor);
    if(Long){auto Slide=Offset.GetTranslation();Slide.Z=0.;Offset.SetTranslation(Slide);}
    Location=Offset.TransformPosition(Location);
    Pose.Yaw+=Offset.Rotator().Yaw;
}
}
