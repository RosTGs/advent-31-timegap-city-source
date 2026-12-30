#include "Pier.h"
#include "ToolGeometry.h"
#include "RoomView.h"
#include "Components/StaticMeshComponent.h"

void AFacilityState::UpdateTide()
{
    using V=FVector;
    const double Now=GetServerWorldTimeSeconds();
    const FFacilityBay& Quay=Bay();
    const bool Hauling=Tide::Scooping(D,Now);
    const double T=Hauling?FMath::Clamp(1.-(D.Next-Now)/Tide::Haul,0.,1.):0.;
    const double CastAlpha=D.Owner>=0?FMath::SmoothStep(D.Next,D.DoorTime,Now):1.;
    const double Pulse=FMath::Sin(3.21*Now);
    const double Dip=FMath::Sin(FMath::Min(T/.49,1.)*UE_PI);
    auto& Kit=TideDisplay;
    // The same server time drives the rod, the other player's basket and the trailing line.
    auto Hold=[&Quay](UStaticMeshComponent* Mesh,FVector At,FVector Handle,const FRotator& Rotation){
        auto* Mount=Mesh->GetAttachParent();
        if(!Mount)return;
        if(auto* Operator=Cast<APawn>(Mount->GetOwner());Operator&&Operator->GetVelocity().Size2D()<6.){
            Operator->SetActorRotation(FRotator(0,Quay.Heading,0));
        }
        const auto* Worker=Cast<ACharacter>(Mount->GetOwner());
        const auto Carry=CityTool::BodyFrame(Worker);
        // During withdrawal the line still trails the prism while the tool turns with its owner's wrists.
        const FQuat Facing=Carry.GetRotation()*Rotation.Quaternion();
        const double Step=Worker?FMath::SmoothStep(12.,225.,Worker->GetVelocity().Size2D()):0.;
        const FVector LocalPalm=Carry.TransformPosition(At-FVector(3.1*Step,1.9*Step,0.));
        const FVector Offset=LocalPalm-Facing.RotateVector(Handle*Mesh->GetRelativeScale3D());
        Mesh->SetRelativeLocationAndRotation(Offset,Facing);
    };
    V Rim=Quay.World({1248,27,94});
    if(IsValid(Kit.Net)){
        const double Pitch=Hauling?(-13.+26.*FMath::SmoothStep(.08,.49,T)-21.*FMath::SmoothStep(.54,1.,T)):
            4.-13.*CastAlpha+1.04*Pulse;
        const double Yaw=Hauling?-7.-24.*FMath::SmoothStep(.29,.84,T):-7.;
        const double Weight=Tide::Load(D,Now);
        Hold(Kit.Net,{24.1+1.2*Dip,6.1,14.2-15.9*Weight-1.6*Dip},Tide::Control(false,true),FRotator(Pitch,Yaw,0));
        Rim=Kit.Net->GetComponentTransform().TransformPosition({148.1,0.,8.6});
    }
    if(!IsValid(Kit.Prism))return;
    V Goal;
    if(Hauling){
        // A loaded prism follows the net ring before travelling to the creel. Return excess mass to the water.
        const bool Keep=D.Tool==1;
        const double U=FMath::SmoothStep(.38,1.,T);
        const V Raised=Rim+V(0.,0.,FMath::Lerp(42.,-8.,FMath::SmoothStep(0.,.27,T)));
        const V End=Keep?Quay.World(Tide::Basket(D.Score-1)):Quay.World({1554.,79.,-44.});
        Goal=FMath::Lerp(Raised,End,U)+V(0.,0.,(Keep?187.:49.)*4.*U*(1.-U));
        Kit.Prism->SetRelativeScale3D(V(Keep?.74:.74*(1.-U)));
    }else{
        const V Far=Quay.World({1810.,-116.,37.+7.*Pulse});
        const V Near=Rim+V(0.,0.,39.+6.*Pulse);
        Goal=FMath::Lerp(Far,Near,CastAlpha)+V(0.,0.,FMath::Sin(CastAlpha*UE_PI)*83.);
    }
    Kit.Prism->SetWorldLocation(Goal);
    if(!IsValid(Kit.Rod))return;
    FRotator Tilt(18.-25.*FMath::Sin(CastAlpha*UE_PI)+2.*Pulse,5.+17.*CastAlpha,0.);
    Hold(Kit.Rod,{19.8-.8*CastAlpha,4.1,24.8+3.2*CastAlpha+1.6*Pulse},Tide::Control(true,true),Tilt);
    const V Tip=Kit.Rod->GetComponentTransform().TransformPosition({305.,0.,101.8});
    V A=Tip;
    const int Segments=UE_ARRAY_COUNT(Kit.Line);
    for(int i=0;i<Segments;++i){
        const double U=double(i+1)/Segments;
        const double Sag=(18.+(1.-CastAlpha)*48.)*4.*U*(1.-U);
        const V B=FMath::Lerp(Tip,Goal,U)-V(0.,0.,Sag);
        if(auto* Line=Kit.Line[i]){
            const V Diff=B-A;
            Line->SetWorldTransform(FTransform(Diff.Rotation(),A,V(Diff.Length()*.01,1.12,1.12)));
        }
        A=B;
    }
}
