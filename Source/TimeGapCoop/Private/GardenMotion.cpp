#include "RoomView.h"
#include "ToolGeometry.h"
#include "GameFramework/PlayerState.h"

namespace GardenFX
{
using V=FVector;
inline FName Key(const TCHAR* Stem,int N){return FName(Stem,N+1);}
inline double Ease(double T){T=FMath::Clamp(T,0.,1.);return T*T*(3.-2.*T);}
inline V Plot(int J){return {945.+955.*(J/4),657.*(J%4-1.5),7.};}
}

void FRoomView::GardenSet(){
    using GardenFX::Key;
    const double Now=S.GetServerWorldTimeSeconds();
    auto Save=[&](FName K,UStaticMeshComponent* C){
        if(C){S.Fixtures.Add(K,C);C->SetCastShadow(false);}
        return C;
    };
    auto Join=[](UStaticMeshComponent* A,UStaticMeshComponent* P,V Q){
        if(!A||!P)return;
        A->AttachToComponent(P,FAttachmentTransformRules::SnapToTargetIncludingScale);
        A->SetRelativeLocation(Q);
    };
    switch(D.Id){
    case 36:
        for(auto& Tool:S.Implements)if(auto* Head=At("BrushRoll",V::ZeroVector)){
            Join(Head,Tool.Key,{0,0,6.5});
            Spin(Head,{0.,473.,0.});
        }
        if(!D.Stock)for(int j=0;j<5;++j)Save(Key(TEXT("Pollen"),j),At("Finder",GardenFX::Plot(D.Seed%24)));
        for(const auto& Patch:D.Streams)if(Patch.AtSlot(24)&&Patch.End>Now)for(int j=0;j<6;++j){
            Save(Key(TEXT("Straw"),6*Patch.User+j),At("Cuttings",Patch.Impact));
        }
        break;
    case 37:
        for(int i=0;i<2;++i)if(S.Mowers[i]){
            for(int j=0;j<5;++j){
                auto* Grass=Save(Key(TEXT("Swirl"),5*i+j),At("Cuttings",V::ZeroVector));
                Join(Grass,S.Mowers[i],{-118.,0.,15.});
            }
            for(int Side=0;Side<2;++Side){
                auto* Stop=Save(Key(TEXT("Tail"),2*i+Side),At("Dose",V::ZeroVector));
                Join(Stop,S.Mowers[i],{-109.,Side?54.:-54.,53.});
                if(Stop)Stop->SetRelativeScale3D({.72,.673,.34});
            }
        }
        break;
    case 38:{
        int I=0;
        for(auto& Entry:S.Implements){
            for(int j=0;j<7;++j){
                auto* Segment=Save(Key(TEXT("Bellows"),7*I+j),At("Suction",V::ZeroVector));
                if(Segment)Segment->SetLightingChannels(true,true,false);
            }
            auto* Cloud=Save(Key(TEXT("Draw"),I),At("JetDust",V::ZeroVector));
            Join(Cloud,Entry.Key,{0,0,6.4});++I;
        }
        break;
    }
    case 39:
        if(D.Stage==2&&D.Stock>=10){
            auto* Gem=At("Amethyst",{3359,0,147},0,V(.497));
            Spin(Gem,{0.,28.,0.});
            Lamp({3359,0,209},FColor(169,83,246),51,257);
        }
        break;
    case 40:
        for(const auto& Hit:D.Streams)if(Hit.AtSlot(12)&&Hit.End>Now)
            for(int j=0;j<4;++j)Save(Key(TEXT("Suds"),Hit.User*4+j),At("JetDust",Hit.Impact));
        break;
    }
}

void FRoomView::GardenStep(float Delta){
    using GardenFX::Key;
    using GardenFX::Ease;
    const double T=S.GetServerWorldTimeSeconds();
    const auto& M=D.Marks;
    auto Piece=[&](const TCHAR* Stem,int N){return S.Fixtures.FindRef(Key(Stem,N));};
    switch(D.Id){
    case 36:{
        const int Target=D.Seed%24;
        if(!D.Stock)for(int j=0;j<5;++j)if(auto* Star=Piece(TEXT("Pollen"),j)){
            const double Phase=T*1.27+j*2.*UE_PI/5.;
            const double Radius=M[Target]==2?52.:110.;
            const V P=GardenFX::Plot(Target)+V(Radius*FMath::Cos(Phase),Radius*FMath::Sin(Phase),(M[Target]==2?73.:162.)+24.*FMath::Sin(Phase*3.));
            Star->SetWorldTransform(FTransform(FRotator(Phase*42.,Heading+Phase*73.,0.),B.World(P),V(1.137+.559*FMath::Sin(T*4.45+j*1.51))));
        }
        for(const auto& Hit:D.Streams){
            if(!Hit.AtSlot(24))continue;
            const double A=FMath::Clamp(1.-(Hit.End-T)/.83,0.,1.);
            for(int j=0;j<6;++j)if(auto* Spray=Piece(TEXT("Straw"),Hit.User*6+j)){
                if(A>=1.){Spray->SetVisibility(false);continue;}
                const double Angle=j*2.4+A*2.83;
                const double R=171.-136.*A;
                const V Q=GardenFX::Plot(Hit.User)+V(1.41*R*FMath::Cos(Angle),R*FMath::Sin(Angle),18.+(73.+11.*j)*4.*A*(1.-A));
                Spray->SetWorldTransform(FTransform(FRotator(171.*A,Heading+Angle*54.,43.*j),B.World(Q),V(1.241-.894*Ease(A))));
            }
        }
        break;
    }
    case 37:
        for(int i=0;i<2;++i){
            bool Running=D.Partner>=0&&D.Owner>=0&&M[86+i]<21&&!M[90+i]&&!M[92+i]&&M[94+i]!=2;
            for(int j=0;j<5;++j)if(auto* Grass=Piece(TEXT("Swirl"),5*i+j)){
                Grass->SetVisibility(Running);
                if(Running){
                    const double H=FMath::Fmod(T*2.47+j*.2,1.);
                    Grass->SetRelativeLocationAndRotation({-94.-H*212.,(18.+j*21.)*(j%2?1.:-1.),16.+(122.+j*24.)*H*(1.-H)},FRotator(372.*H,87.*j,21.*j));
                    Grass->SetRelativeScale3D(V(.832-.821*Ease((H-.55)/.45)));
                }
            }
            for(int j=0;j<2;++j)if(auto* Tail=Piece(TEXT("Tail"),i*2+j))Tail->SetVisibility(!Running);
        }
        break;
    case 38:{
        for(const auto& Hit:D.Streams){
            if(!Hit.AtSlot(10))continue;
            const double A=FMath::Clamp(1.-(Hit.End-T)/2.44,0.,1.);
            const double Branch=Ease(A/.83)+.072*FMath::Sin(A*UE_PI*3.)*FMath::Sin(A*UE_PI);
            const double Leaf=Ease((A-.15)/.85);
            if(auto* Tree=Piece(TEXT("Growth"),Hit.User))Tree->SetWorldScale3D(V(.212+.788*Leaf,.212+.788*Leaf,.31+.69*Branch));
            if(auto* Flowers=Piece(TEXT("Roses"),Hit.User))Flowers->SetWorldScale3D(V(.013+.987*Leaf));
        }
        int I=-1;
        for(auto& Entry:S.Implements){
            ++I;
            auto* Tool=Entry.Key;
            if(!IsValid(Tool)||!Tool->GetAttachParent())continue;
            auto* Parent=Tool->GetAttachParent();
            const V A(-31.4,17.,20.);
            const V C(-42.,62.,12.);
            const V F(13.,83.,-62.+3.*FMath::Sin(T*3.+I));
            const V End=Tool->GetRelativeTransform().TransformPosition({-38.2,-5.6,55.2});
            const auto Pose=Parent->GetComponentTransform();
            V Last=Pose.TransformPosition(A);
            for(int j=0;j<7;++j){
                const double t=(j+1)/7.,s=1.-t;
                const V Next=Pose.TransformPosition(A*(s*s*s)+C*(3.*s*s*t)+F*(3.*s*t*t)+End*(t*t*t));
                const V Axis=Next-Last;
                if(auto* Segment=Piece(TEXT("Bellows"),I*7+j)){
                    Segment->SetWorldTransform(FTransform(Axis.Rotation(),Last-Axis.GetSafeNormal()*.96,V((Axis.Size()+1.9)/100.,.727,.727)));
                }
                Last=Next;
            }
            if(auto* Draw=Piece(TEXT("Draw"),I)){
                auto* Pawn=Cast<APawn>(Parent->GetOwner());
                auto* PS=Pawn?Pawn->GetPlayerState():nullptr;
                const bool Live=PS&&D.Pickups.ContainsByPredicate([PS,T](const FMaterialPickup& P){return P.User==PS->GetPlayerId()&&P.End>T;});
                Draw->SetRelativeRotation(FRotator(0.,T*(Live?466.:144.),0.));
                Draw->SetRelativeScale3D(V(Live?1.344:.66));
            }
        }
        break;
    }
    case 39:{
        const double HeightOfPaving=B.World(V::ZeroVector).Z+4.63;
        auto Bed=[&](V XY,const AActor* Actor){
            XY.Z=HeightOfPaving;
            FHitResult Hit;
            if(S.GetWorld()->LineTraceSingleByChannel(Hit,XY+V(0,0,126),XY-V(0,0,12),ECC_WorldStatic,
                   FCollisionQueryParams(SCENE_QUERY_STAT(CityQuarryTool),false,Actor))&&Hit.GetComponent()&&Hit.GetComponent()->ComponentHasTag("DigSurface"))
                return Hit.ImpactPoint.Z+1.6;
            return HeightOfPaving;
        };
        for(const auto& Item:S.Implements){
            auto* Tool=Item.Key;
            if(!Tool||!Tool->ComponentHasTag("Spade")||!Tool->GetAttachParent())continue;
            const auto* Actor=Cast<ACharacter>(Tool->GetAttachParent()->GetOwner());
            if(!Actor||!Actor->GetCharacterMovement()->IsMovingOnGround())continue;
            auto Rot=Tool->GetRelativeRotation();
            const V Scale=Tool->GetRelativeScale3D();
            const V Grip=CityTool::Grip("Spade",Actor)*Scale;
            const V Reach=V(8.7,0.,2.6)*Scale-Grip;
            const auto Root=Actor->GetActorTransform();
            const V Centre=Tool->GetRelativeLocation()+Rot.RotateVector(Grip);
            const double High=Root.TransformPosition(Centre).Z;
            const double Radius=FMath::Max(9.,Reach.Size());
            const double Base=FMath::Atan2(Reach.Z,Reach.X);
            const double Rest=CityTool::FloorZ(Actor)+Actor->GetActorLocation().Z;
            const double Limit=FMath::Clamp(High+Rot.RotateVector(Reach).Z-Rest,-8.,10.);
            for(int n=0;n<3;n++){
                const double Level=Bed(Root.TransformPosition(Centre+Rot.RotateVector(Reach)),Actor);
                const double Aim=FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp((Level+Limit-High)/Radius,-.999,.999))-Base);
                Rot.Pitch=FMath::Clamp(FMath::Lerp(Rot.Pitch,Aim,.82),-22.,49.);
            }
            Tool->SetRelativeLocationAndRotation(Centre-Rot.RotateVector(Grip),Rot);
        }
        for(int j=0;j<6;++j)if(auto* Cart=Piece(TEXT("Cart"),j)){
            auto* Pawn=Cast<ACharacter>(Player(D.Holders[j]));
            if(!Pawn)continue;
            const double Scale=Cart->GetRelativeScale3D().Z;
            const V Grip=V(-136.,0.,100.2)*Scale;
            const V Reach=V(62.6,0.,23.9)*Scale-Grip;
            const double Radius=Reach.Size();
            const double Base=FMath::Atan2(Reach.Z,Reach.X);
            const double Wheel=24.86*Scale;
            const auto Root=Pawn->GetActorTransform();
            const auto Carry=CityTool::BodyFrame(Pawn);
            const V Pivot=Carry.TransformPosition({21.,0.,18.7});
            const double High=Root.TransformPosition(Pivot).Z;
            FRotator Rot=Cart->GetRelativeRotation();
            Rot.Yaw=Carry.Rotator().Yaw;
            for(int n=0;n<4;n++){
                const auto Hub=Root.TransformPosition(Pivot+Rot.RotateVector(Reach));
                const double Level=Bed(Hub,Pawn);
                const double Angle=FMath::Asin(FMath::Clamp((Level+Wheel-High)/Radius,-.978,.978));
                Rot.Pitch=FMath::Clamp(FMath::Lerp(Rot.Pitch,FMath::RadiansToDegrees(Angle-Base),.818),-37.,34.);
            }
            Cart->SetRelativeLocationAndRotation(Pivot-Rot.RotateVector(Grip),Rot);
            if(auto* Rim=Piece(TEXT("Drumwheel"),j)){
                const double Speed=V::DotProduct(Pawn->GetVelocity(),Pawn->GetActorForwardVector());
                Rim->AddLocalRotation(FRotator(-FMath::RadiansToDegrees(Speed*Delta/(24.86*.987)),0.,0.));
            }
        }
        if(!D.Stock)break;
        const double A=D.Stage==1?FMath::Clamp((T-D.DoorTime)/1.159,0.,1.):1.;
        const double Shake=FMath::Sin(T*52.)*FMath::Sin(A*UE_PI);
        const V Centre(3359.,5.1*Shake,144.+2.15*Shake);
        if(auto* Grid=S.Fixtures.FindRef("Screen"))Grid->SetWorldLocation(B.World(Centre));
        if(auto* Soil=S.Fixtures.FindRef("Sorting")){
            const double U=FMath::Clamp(A/.41,0.,1.);
            const V Start=D.Rig+(V(3359.,0.,0.)-D.Rig).GetSafeNormal2D()*139.;
            const V Q=FMath::Lerp(Start,Centre+V(0,0,2.),Ease(U))+V(0,0,84.*4.*U*(1.-U));
            const double Size=(.22+.217*Ease(U))*(1.-.997*Ease((A-.364)/.6));
            Soil->SetWorldTransform(FTransform(FRotator(0.,Heading+163.*U,18.*Shake),B.World(Q),V(Size)));
            Soil->SetVisibility(A<.952);
        }
        for(int j=0;j<13;++j)if(auto* Rock=Piece(TEXT("Stonefall"),j)){
            const double U=FMath::Clamp((A-.346-.029*j)/.291,0.,1.);
            Rock->SetVisibility(U>0.&&U<1.);
            if(U<=0.||U>=1.)continue;
            const V Q=Centre+V(63.*FMath::Cos(j*2.43),63.*FMath::Sin(j*3.17),17.+44.*U-114.*U*U);
            Rock->SetWorldTransform(FTransform(FRotator(312.*U,Heading+117.*j,97.*U),B.World(Q),V(.651-.619*Ease(U))));
        }
        break;
    }
    case 40:
        for(const auto& Hit:D.Streams){
            if(!Hit.AtSlot(12))continue;
            const double A=FMath::Clamp(1.-(Hit.End-T)/.566,0.,1.);
            for(int j=0;j<4;++j)if(auto* Drop=Piece(TEXT("Suds"),Hit.User*4+j)){
                Drop->SetVisibility(A<1.&&M[Hit.User]!=0);
                if(A>=1.)continue;
                const V Origin(Hit.Impact.X,Hit.Impact.Y,10.);
                const V P=Origin+FRotator(0.,Hit.User*47.-14.,0.).RotateVector({48.*(j-1.5),18.*(j%2?1.:-1.),8.+25.*A*(1.-A)});
                Drop->SetWorldTransform(FTransform(FRotator(0.,Heading+180.*A,j*16.),B.World(P),V(1.11-1.083*Ease(A))));
            }
        }
        break;
    }
}
