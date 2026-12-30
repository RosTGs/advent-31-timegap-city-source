#include "RoomView.h"
#include "ToolGeometry.h"
#include "CityRig.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "GameFramework/PlayerState.h"

namespace Wharf
{
using V=FVector;
V Hinge(int j){return V(821.+555.*j,230.*(j-1),24);}
V Arch(int j){
    const double Y=300.*(j-2);
    return V(1590.,Y,533.-.000859*Y*Y);
}
}

// All visuals sample the same server clock, including a mid-challenge join.
void FRoomView::Contracts(){
    const auto& M=D.Marks;
    const double Now=S.GetServerWorldTimeSeconds();
    auto Parent=[](USceneComponent* Part,USceneComponent* Root,V Pivot){
        if(!Part||!Root)return;
        Part->AttachToComponent(Root,FAttachmentTransformRules::KeepWorldTransform);
        Part->SetRelativeLocation(Pivot);
    };
    auto Piece=[&](FName Key,UStaticMeshComponent* Mesh){if(Mesh)S.Fixtures.Add(Key,Mesh);return Mesh;};
    // Soft reflected light on the ceramic shells follows the crew across the quay.
    if(D.Id>=22&&S.GetNetMode()!=NM_DedicatedServer)for(const auto& Person:S.PlayerArray){
        auto* PS=Cast<ACoopPlayerState>(Person.Get());
        if(!PS||!PS->Participates||!PS->GetPawn())continue;
        for(int j=0;j<2;++j){
            const bool Night=D.Id==24;
            auto* Glow=Lamp(V::ZeroVector,Night?(j?FColor(135,206,255):FColor(221,232,255)):(j?FColor(157,197,255):FColor(255,227,192)),
                Night?(j?28.f:37.f):(j?13.f:25.f),267);
            Glow->SetLightingChannels(false,true,false);
            Glow->AttachToComponent(PS->GetPawn()->GetRootComponent(),FAttachmentTransformRules::KeepWorldTransform);
            Glow->SetRelativeLocation(j?V(-78.,77.,96.):V(84.,-49.,112.));
        }
    }
    switch(D.Id){
    case 19:{
        const V Centre(1970,0,128);
        auto* Deck=Piece("Scale",At("Balance",Centre));
        Piece("Dial",At("Needle",{1695,0,124.6}));
        At(D.Stock+D.Score>12?"ScaleWarn":D.Stock==6&&D.Score==6?"ScaleOk":"ScaleClear",{1696,0,124.6});
        for(int j=0;j<2;++j)Piece(FName("Spring",j+1),At("ScaleStrut",{1970,j?253.:-253.,91}));
        for(int k=0;k<3;++k){
            const FString Name=FString::Printf(TEXT("Weight%d"),k);
            const V P(840,414.*(k-1),75);
            const int User=D.Holders.IsValidIndex(k)?D.Holders[k]:-1;
            Mark(P-V(0,0,32),User<0&&!M[k],M[k]!=0,1.04f);
            if(User>=0)Hand(User,Name,{69,0,12},0,.748);
            else{
                auto* BoxActor=At(Name,P);
                auto* Weight=Print(P+V(-49,0,4),k==2?TEXT("14"):TEXT("6"),24);
                Parent(Weight,BoxActor,{-49.,0.,4.});
                if(M[k])Parent(BoxActor,Deck,{0,M[k]==2?351.:-351.,81.5+71.*FMath::Max(0,int(M[4+k])-1)});
            }
        }
        for(int j=0;j<2;++j){
            Mark({1775,j?351.:-351.,7.7},true,(j?D.Stock:D.Score)==6,.948f);
            Print({1926,j?353.:-353.,422.},FString::Printf(TEXT("%d KG"),j?D.Stock:D.Score),61);
        }
        Mark({2540,0,8},D.Stock==6&&D.Score==6,D.Won,1.34f);
        break;
    }
    case 20:{
        V Prev=V::ZeroVector;
        for(int j=0;j<3;++j){
            const V P=Wharf::Hinge(j);
            const bool Active=j<D.Stage;
            At(Active?"CoilL1":"CoilL0",P);
            Mark(P+V(-211,0,-15),j==D.Stage,Active,1.03f);
            if(j<2){
                At(Active?"FlowActive":"FlowIdle",P);
                if(Active)for(int k=0;k<3;++k)Piece(FName("Pulse",j*3+k+1),At("PhaseBurst",P));
            }
            const V Hub=P+V(-169.,0,126.);
            auto* Wheel=Piece(FName("Grip",j+1),At(Active?"PhaseKnob":"SocketIdle",Hub));
            Parent(At("PhaseHandle",Hub),Wheel,V::ZeroVector);
            Piece(FName("Extension",j+1),At("PhaseStem",Hub));
            const V Top=P+V(0,0,425.);
            if(j){
                const V Span=Top-Prev;
                At(j<=D.Stage?"Cable":"CableIdle",Prev,Span.Rotation().Yaw,V(Span.Size()/100.,1,1),false,Span.Rotation().Pitch);
            }
            Lamp(P+V(-49,0,353),Active?FColor(83,217,243):FColor(254,111,54),47,337);
            if(Active)Lamp(P+V(-206.,0,171.),FColor(28,225,236),74,243);
            Prev=Top;
        }break;
    }
    case 21:{
        for(int j=0;j<5;++j){
            V P=Wharf::Arch(j);
            if(M[j])At("CrystalBed",{1590,P.Y,6.2},59.*j,V(1.13));
            else{
                auto* Gem=At(j?FString::Printf(TEXT("OreArch%d"),j):FString(TEXT("OreArch")),P,0,V(1.04,1.,j==2?.878:1.09));
                Piece(FName("Gem",j+1),Gem);
                At("Veil",{1566,P.Y,7.8},0,{1,1,(P.Z-51.)/100.});
                Box({1590.,P.Y,206.},{207,299,412},0,true);
                Lamp(P-V(129,0,88),FColor(179,61,239),112,311);
                for(int u=0;u<3;++u)Piece(FName("Ripple",j*3+u+1),At("Resonance",{1432,P.Y,67}));
            }
            Mark({1432,P.Y,10},!M[j],M[j]!=0,1.34f);
        }
        for(const auto& Item:D.Pickups)if(Item.AtSlot(5)&&Item.End>Now){
            for(int k=0;k<13;++k)Piece(FName("Chip",1+Item.Key*13+k),At("CrystalFlake",Item.Point));
            for(int k=0;k<4;++k)Piece(FName("Impact",1+Item.Key*4+k),At("Resonance",Item.Point));
            Piece(FName("Beam",1+Item.Key),At("RescueLink",Item.Point));
        }
        At("Aperture",{L-300,0,7});Mark({L-300,0,10},D.Score==5,D.Won);
        break;
    }
    case 22:case 23:{
        const bool Quota=D.Id==22, Open=!D.Expired&&D.Score>=(Quota?3:1);
        for(int j=0;j<3;++j){
            const V P(870.+(Quota?560:1280)*j,j%2?635:-635,72);
            const int User=D.Holders.IsValidIndex(j)?D.Holders[j]:-1;
            if(M[j]){
                if(Quota)At("QuotaCase",{2851,308.1*(j-1),88},0,V(1.14));
                else if(User>=0&&!D.Won){
                    int Extra=0;
                    for(int k=0;k<j;++k)if(D.Holders[k]==User)++Extra;
                    if(!Extra)Hand(User,"BonusCan",{34.,35.,-15.},-8.,.818,-6.);
                    else Hand(User,"BonusCan",{-33.,Extra==1?-19.:19.,20.},0,.689);
                }else At("BonusCan",D.Tool?V(1769.+89.*(j-1),-941,36):V(L-488.,124.*(j-1),36));
            }else if(User>=0)Hand(User,"QuotaCase",{67,0,12},0,.819);
            else At(Quota?"QuotaCase":"BonusCan",P);
            Mark(P-V(0,0,30),User<0&&!D.Expired,M[j]!=0,1.09f);
        }
        if(Quota){
            if(Open){
                Lamp({L-259.,0,258.},FColor(90,202,238),126,485);
                for(int i=0;i<3;++i)At("SyncTrace",{L-373.+i*49.,0,11.},0,V(.882,1.,1.));
            }
            Mark({2820,0,54},true,Open,1.54f);
            S.HandClock=At("QuotaHand",{L-340.7,0,929.1});
        }else{
            auto* Beacon=At("RiskSignal",{1593.,0.,392.});
            Spin(Beacon,FRotator(0,168,0));
            At(D.Won&&D.Tool?"Checkpoint2":Open?"Checkpoint1":"Checkpoint0",{1676,-872,6},-90,V(.658,.673,.711));
            if(!Open)Box({1676,-872,78},{454,22,117});
            Mark({1676,-796,9},Open,D.Won&&D.Tool);
            Lamp({1593.,0.,416.},FColor(255,107,24),135.f,390.f);
        }
        const V Entrance(L-395,0,6);
        At(D.Won&&!D.Tool?"Checkpoint2":Open?"Checkpoint1":"Checkpoint0",Entrance);
        if(!Open)Box(Entrance+V(0,0,106),{32,686,161});
        Mark({L-300,0,9},Open,D.Won);
        break;
    }
    case 24:{
        FLinearColor Passage(0,0,0,1);
        for(int j=0;j<3;++j)for(int k=0;k<2;++k){
            const bool Cleared=M[j]==k+1, Live=D.Stage==j&&D.Seed%2==k;
            const V P(1617.+2030*j,k?576:-576,7);
            if(Live||Cleared)Passage.Component(j)=(k?1.f:-1.f)*(Cleared?2.f:1.f);
            At(Cleared?"Checkpoint2":Live?"Checkpoint1":"Checkpoint0",P);
            if(!Live&&!Cleared)Box(P+V(0,0,111),{31,686,173});
            Mark(P-V(119,0,-3),Live,Cleared,1.41f);
            const auto Color=Live?FColor(48,222,242):Cleared?FColor(146,239,101):FColor(255,67,42);
            if(j<=D.Stage)Lamp(P+V(-37,0,322),Color,205,638);
        }
        const V Origin=B.World({0.,0.,6.56});
        auto* Water=At("Rainpool",{0,0,6.56});
        if(Water){
            Water->SetCastShadow(false);
            if(auto* Mat=Water->CreateDynamicMaterialInstance(0)){
                Mat->SetVectorParameterValue("Wharf",FLinearColor(Origin.X,Origin.Y,Origin.Z,1));
                Mat->SetScalarParameterValue("Bearing",FMath::DegreesToRadians(Heading));
                Mat->SetVectorParameterValue("Gates",Passage);
            }
        }
        break;
    }
    }
}

void AFacilityState::AnimateWharf(float Delta){
    using V=FVector;
    const double Time=GetServerWorldTimeSeconds();
    const auto& Site=Bay();
    const double Heading=Site.Heading;
    if(D.Id==19){
        const double x=FMath::Clamp(1.-(D.Next-Time)/.71,0.,1.);
        const double Wave=1.-FMath::Square(1.-x)*FMath::Cos(x*5.7);
        const double Spread=FMath::Lerp(D.Rig.Y-D.Rig.X,double(D.Stock-D.Score),Wave);
        const double Lift=D.Won?FMath::SmoothStep(.05,1.91,Time-D.DoorTime):0.;
        const double Roll=FMath::Clamp(.787*Spread,-7.13,7.13);
        const double Height=128.+118.*Lift;
        const FTransform Pivot(FRotator(0,Heading,Roll),Site.World({1970,0,Height}));
        if(auto* Deck=Fixtures.FindRef("Scale"))Deck->SetWorldTransform(Pivot);
        if(auto* Meter=Fixtures.FindRef("Dial"))Meter->SetWorldRotation(FRotator(0,Heading,FMath::Clamp(7.5*Spread,-107.,107.)));
        for(int j=0;j<2;++j)if(auto* Shaft=Fixtures.FindRef(FName("Spring",j+1))){
            const V Base=Site.World({1970.,j?253.:-253.,91.});
            const V End=Pivot.TransformPosition({0,j?253.:-253.,5.});
            const V Axis=End-Base;
            Shaft->SetWorldTransform(FTransform(FQuat::FindBetweenNormals(V::UpVector,Axis.GetSafeNormal()),Base,{1.,1.,FMath::Max(.01,Axis.Size()/100.)}));
        }
        return;
    }
    if(D.Id==20){
        const double x=FMath::Clamp(1.-(D.Next-Time)/.81,0.,1.);
        const double Grip=FMath::SmoothStep(0.,.214,x)*FMath::SmoothStep(0.,.173,1.-x);
        for(int j=0;j<3;++j){
            const V P=Wharf::Hinge(j);
            if(auto* Dial=Fixtures.FindRef(FName("Grip",j+1))){
                const V Fixed=Site.World(P+V(-153.,0.,126.));
                V Centre=Site.World(P+V(-169.,0.,126.));
                FRotator Orientation(0,Heading,j<D.Stage?53.:0.);
                if(D.Item==j&&Grip>.0){
                    if(auto* User=FRoomView(*this).Player(D.Owner)){
                        const auto Pose=CityTool::BodyFrame(Cast<ACharacter>(User))*User->GetActorTransform();
                        V Contact=Pose.TransformPosition(CityTool::PhaseGrip());
                        if(V::Distance(Centre,Contact)<187.){
                            Centre=FMath::Lerp(Centre,Contact,Grip);
                            Orientation.Yaw+=Grip*FRotator::NormalizeAxis(Pose.Rotator().Yaw-Heading);
                            Orientation.Roll-=D.Turn*53.*(1.-FMath::SmoothStep(.197,.803,x));
                        }
                    }
                }
                Dial->SetWorldLocationAndRotation(Centre,Orientation);
                if(auto* Stem=Fixtures.FindRef(FName("Extension",j+1))){
                    const V Axis=Centre-Fixed;
                    Stem->SetWorldTransform(FTransform(Axis.Rotation(),Fixed,{FMath::Max(.01,Axis.Size()/100.),1.,1.}));
                }
            }
            if(j<2&&j<D.Stage)for(int k=0;k<3;++k)if(auto* Light=Fixtures.FindRef(FName("Pulse",1+j*3+k))){
                const double f=FMath::Frac(Time*.612+k/3.+j*.233);
                const V U(555.*(3.*f*f-2.*f*f*f),180.5-131.*f+156.7*FMath::Sin(f*UE_TWO_PI),123.1-50.3*FMath::Pow(FMath::Abs(FMath::Sin(f*UE_PI)),1.52));
                const V Vel(3330.*f*(1.-f),-131.+156.7*UE_TWO_PI*FMath::Cos(f*UE_TWO_PI),0.);
                Light->SetWorldLocationAndRotation(Site.World(P+U),FRotator(0,Heading+Vel.Rotation().Yaw,0));
            }
        }
        return;
    }
    if(D.Id==21){
        for(int j=0;j<5;++j)if(auto* Gem=Fixtures.FindRef(FName("Gem",1+j))){
            const auto P=Wharf::Arch(j);
            Gem->SetWorldLocationAndRotation(Site.World(P+V(0,0,11.*FMath::Sin(j+Time*1.44))),FRotator(6.*FMath::Sin(j+Time*1.28),Heading+48.*j+Time*6.84,13.*(j-2)));
            for(int k=0;k<3;++k)if(auto* Halo=Fixtures.FindRef(FName("Ripple",j*3+k+1))){
                const double f=FMath::Frac(.69*Time+k/3.+.13*j);
                const V Here=FMath::Lerp(V(1432.,P.Y,66.),P,.204*f);
                const double Size=1.02-.809*f;
                Halo->SetWorldTransform(FTransform(FQuat::Identity,Site.World(Here),V(Size)));
            }
        }
        for(const auto& Hit:D.Pickups){
            if(!Hit.AtSlot(5))continue;
            const int j=Hit.Key;
            const auto P=Wharf::Arch(j);
            const double x=FMath::Clamp(1.-(Hit.End-Time)/1.155,0.,1.);
            for(int k=0;k<13;++k)if(auto* Mesh=Fixtures.FindRef(FName("Chip",1+j*13+k))){
                const double T=FMath::Clamp((x-.069)/.931,0.,1.);
                Mesh->SetVisibility(T>0&&T<1);
                if(T>0&&T<1){
                    const V Dir=FRotator(0,133.*k+29.*j,0).Vector();
                    const V Pos=FMath::Lerp(P,V(1590,P.Y,19.),T*T)+Dir*(.7+T)*37.+Dir*(64.+14.*(k%6))*FMath::Sin(T*UE_PI)+V(0.,0.,(22.+k*7.)*FMath::Sin(T*UE_PI));
                    Mesh->SetWorldTransform(FTransform(FRotator(41.*k+213*T,137.*k-55.*T,178.*T),Site.World(Pos),V((2.143+.361*(k%4))*(1.-.903*T))));
                }
            }
            for(int k=0;k<4;++k)if(auto* Echo=Fixtures.FindRef(FName("Impact",1+j*4+k))){
                const double a=FMath::Clamp((x-.061*k)*3.49,0.,1.);
                Echo->SetVisibility(a>0.&&a<1.);
                const V Q=FMath::Lerp(Hit.Point,P,a);
                Echo->SetWorldTransform(FTransform(FQuat::Identity,Site.World(Q),V(.814+1.361*a)));
            }
            if(auto* Link=Fixtures.FindRef(FName("Beam",1+j))){
                auto* Pawn=FRoomView(*this).Player(Hit.User);
                Link->SetVisibility(Pawn&&x<.38);
                if(Pawn&&x<.38){
                    V Start=Pawn->GetActorTransform().TransformPosition(CityTool::PulseOrigin());
                    if(const auto* Rig=Pawn->FindComponentByClass<UCityRig>();Rig&&Rig->PropName==TEXT("Pulse")){
                        Start=Rig->GetSocketLocation(TEXT("hand_r"))+Pawn->GetActorTransform().TransformVectorNoScale({6.,-2.,-2.});
                    }
                    const V Ray=Site.World(Hit.Point)-Start;
                    Link->SetWorldTransform(FTransform(Ray.Rotation(),Start,{FMath::Max(.01,Ray.Size()/100.),1.,1.}));
                }
            }
        }
        return;
    }
    if(D.Id==22&&HandClock){
        const double Left=D.Won?D.Rig.X:D.Until-Time;
        HandClock->SetWorldRotation(FRotator(0,Heading,360.*(1.-FMath::Clamp(Left/105.,0.,1.))));
    }
}
