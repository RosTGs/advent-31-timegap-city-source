#include "RoomView.h"
#include "ToolGeometry.h"
#include "GameFramework/PlayerState.h"

namespace Dome
{
using V=FVector;
V Basket(int J){return {2176.,(J%2?470.:-470.)+94.*(J/2-1),108.};}
V Section(int J){return {2591.,0.,98.+81.*FMath::Min(4,J)+93.*(J==5)};}
inline FName Part(const TCHAR* Base,int Id){return FName(Base,Id+1);}
}

void FRoomView::Botanic(){
    const auto& M=D.Marks;
    auto Keep=[&](FName Key,UStaticMeshComponent* C){if(C)S.Fixtures.Add(Key,C);return C;};
    using Dome::Part;
    switch(D.Id){
    case 32:{
        Equip("MoonBroom",{103,26,-79},0,1.14,true);
        for(int j=0;j<16;j++){
            V Q(990.+830*(j/4),543.*(j%4-1.5),6.3);
            if(!M[j])At("DustPatch",Q,j*127.,V(1.18));
            else At("Transit",Q+V(0,0,1.3),0,V(1.341,1.341,.18));
        }
        if(D.Tool)for(auto& PS:S.PlayerArray){
            const auto* Participant=Cast<ACoopPlayerState>(PS.Get());
            if(!Participant||!Participant->Participates||!Participant->GetPawn())continue;
            if(auto* C=Hand(PS->GetPlayerId(),"MoonBroom",{103,-8,-79},0,1.14))S.Implements.Add(C,C->GetRelativeTransform());
        }
        for(auto& Pair:S.Implements){
            if(auto* Parent=Pair.Key->GetAttachParent())if(auto* Worker=Cast<ACharacter>(Parent->GetOwner())){
                FVector Origin=Pair.Value.GetLocation();
                FRotator Angle=Pair.Value.Rotator();
                CityTool::Swing(Pair.Key,Worker,Pair.Value,0.,0.,Origin,Angle,D.Tool!=0);
                Pair.Key->SetRelativeLocationAndRotation(Origin,Angle);
            }
            if(auto* Mouth=At("MoonHalo",V::ZeroVector)){
                Mouth->AttachToComponent(Pair.Key,FAttachmentTransformRules::SnapToTargetIncludingScale);
                Mouth->SetRelativeLocation({0,0,3.1});
                Spin(Mouth,FRotator(0,D.Tool?246.:126.,0));
            }
        }
        // A shared bag has one visible gauge on each backpack and a second one on the station.
        for(auto& PS:S.PlayerArray)if(PS&&PS->GetPawn()){
            auto* Person=Cast<ACoopPlayerState>(PS.Get());
            if(!Person||!Person->Participates)continue;
            for(int j=0;j<D.Stock;j++)if(auto* Meter=At("Dose",V::ZeroVector,0,V(.393,1.517,.174))){
                Meter->AttachToComponent(PS->GetPawn()->GetRootComponent(),FAttachmentTransformRules::KeepWorldTransform);
                Meter->SetRelativeLocationAndRotation({-63.54,0.,4.45+j*5.002},FRotator::ZeroRotator);
            }
        }
        for(int i=0;i<D.Score;i++)At("Dose",{839.,1079.+i*11.6,217.1},0,V(1.,.842,1.26));
        for(int i=0;i<(D.Score+3)/4;i++)At("DustLiner",{832.,1099.+i*45.,153.},27.*i,V(.866));
        if(D.DoorTime>0)Keep("Pouch",At("DustLiner",D.Rig,0,V(.766)));
        Mark({682,1166,9},D.Stock>0,D.Won,1.47f);
        Mark({1215,1270,9},D.Score>=4,D.Tool>0);
        break;
    }
    case 33:{
        if(!D.Tool)Equip("Parer",{37,23,23},-21,.834);
        for(int j=0;j<24;j++){
            V Q(865.+311*(j/4),310.*(j%4-1.5),6.3);
            At(M[j]==1?"Tray1":"Tray0",Q,47.*j);
            if(M[j])Mark(Q+V(0,0,2.8),M[j]==2,M[j]==1,1.491f);
        }
        for(const auto& Hit:D.Pickups){
            if(!Hit.AtSlot(24))continue;
            Keep(Part(TEXT("Skin"),Hit.Key),Hand(Hit.User,"RawSpud",{37.,-13.,29.}));
            Keep(Part(TEXT("Yam"),Hit.Key),Hand(Hit.User,"SpudFlesh",{37.,-13.,29.}));
            Keep(Part(TEXT("Peel"),Hit.Key),Hand(Hit.User,"Curl",{38.,-8.,31.}));
        }
        for(int j=0;j<FMath::Min(5,D.Score/3+!!D.Score);j++)At("RibbonPeel",{1271.,-789.,96.+6*j},j*137.);
        Keep("Drum",At("Tumble",{2081,-789,239}));
        if(D.Tool)for(int j=0;j<13;++j)Keep(Part(TEXT("Line"),j),At("Peeled",{2226.,-789.,129.4},0,V(1.321)));
        Mark({1099,-789,9},D.Stock>0,D.Won,1.03f);Mark({1877,-789,9},D.Score>=6&&!D.Stock&&!D.Pickups.Num(),D.Tool>0);
        break;
    }
    case 34:{
        const V Centre(1450,0,451);
        if(!D.Won)Equip("Pry",{37,22,28},13,.91);
        for(int i=0;i<6;i++){
            At(FString::Printf(TEXT("Pearl%d"),i),Centre);
            if(i<D.Stage)At("ShellBits",V(1130.-57*FMath::Cos(i*2.),(i-2.5)*123,46),i*113.,V(1.03));
        }
        if(D.Stage<6){
            At(FString::Printf(TEXT("Fossil%d"),D.Stage),Centre);
            double Size=530-63*D.Stage;
            Box(Centre,{Size,Size,Size},0,true);
        }else{
            auto* Orb=Keep("Heart",At("Nucleus",Centre));
            Spin(Orb,FRotator(19,23,17));
            Lamp({1320,0,425},FColor(255,151,88),357,723);
        }
        if(D.Stage>0){
            Keep("Crack",At("FossilPulse",Centre));
            for(int j=0;j<12;++j)Keep(Part(TEXT("Flake"),j),At("Fleck",Centre));
            Keep("WandLight",At("Cable",Centre));
        }
        Lamp({1190,0,359},FColor(247,172,89),71,607);
        Mark({1010.+32*D.Stage,0,45},true,D.Won,1.26f);
        break;
    }
    case 35:{
        for(int j=0;j<6;j++){
            V P(815.+490*(j/2),j%2?500:-500,39);
            auto Name=FString::Printf(TEXT("Mini%d"),j);
            int U=D.Holders.IsValidIndex(j)?D.Holders[j]:-1;
            if(j<D.Stage)Keep(Part(TEXT("Stack"),j),At(Name,Dome::Section(j)));
            else if(U>=0)Hand(U,Name,{42.,0.,9.},0,.341);
            else if(M[j])At(Name,Dome::Basket(j),0,V(.491));
            else At(Name,P,0,V(.783));
            Mark(P+V(0,0,1),U<0,M[j]!=0,1.32f);
        }
        for(int j:{-1,1})Mark({2001,470.*j,8},true,D.Score==6,1.27f);
        Mark({2293,0,9},D.Score==6,D.Won,1.42f);
        if(D.Won){
            Lamp({2591,0,476},FColor(255,176,85),217,736);
            Spin(At("Beacon",{2591,0,476}),FRotator(0,83.,0));
        }else if(D.Score==6){
            Spin(At("Locator",Dome::Section(D.Stage)+V(0,0,10.),0,V(1.21-.067*D.Stage)),FRotator(0,-43.,0));
        }
        break;
    }
    }
}

void AFacilityState::AnimateDome(float Delta){
    using V=FVector;
    using Dome::Part;
    const auto& Site=Bay();
    const double Now=GetServerWorldTimeSeconds();
    auto Ease=[](double t){t=FMath::Clamp(t,0.,1.);return t*t*(3.-2.*t);};
    if(D.Id==32){
        if(auto* Bag=Fixtures.FindRef("Pouch")){
            const double t=FMath::Clamp((Now-D.DoorTime)/.77,0.,1.);
            const V Q=FMath::Lerp(D.Rig+V(-5.,-31.,25.),V(832.,1162.,149.),Ease(t))+V(0,0,109.*4.*t*(1.-t));
            Bag->SetVisibility(t<1.);
            const double size=.809*(1.-.998*Ease((t-.82)/.18));
            Bag->SetWorldTransform(FTransform(FRotator(-18.*FMath::Sin(t*UE_PI),Site.Heading+74.*t,0.),Site.World(Q),V(size)));
        }
    }
    if(D.Id==33){
        for(const auto& Hit:D.Pickups){
            if(!Hit.AtSlot(24))continue;
            auto* Pawn=FRoomView(*this).Player(Hit.User);
            if(!Pawn)continue;
            const double T=FMath::Clamp(1.-(Hit.End-Now)/.852,0.,1.);
            const double Twist=T*137.;
            const double Stroke=FMath::Sin(T*13.18);
            const double Pulse=FMath::Sin(UE_PI*T);
            const V Centre(35.+Stroke*1.3,-11.-1.2*Stroke,29.+3.4*Pulse);
            const FRotator GripAngle(4.*Stroke,3.,Twist);
            auto* Raw=Fixtures.FindRef(Part(TEXT("Skin"),Hit.Key));
            auto* Yam=Fixtures.FindRef(Part(TEXT("Yam"),Hit.Key));
            auto* Peel=Fixtures.FindRef(Part(TEXT("Peel"),Hit.Key));
            if(Raw){
                Raw->SetRelativeLocationAndRotation(Centre,GripAngle);
                Raw->SetVisibility(T<.66);
            }
            if(Yam){
                Yam->SetRelativeLocationAndRotation(Centre,GripAngle);
                Yam->SetVisibility(T>=.66);
            }
            // The cutter edge follows the local tangent of the rotating tuber during the two strokes.
            const V Cut=Centre+V(8.1*Stroke,6.5,7.8-1.7*Stroke*Stroke);
            const V Direction=Cut-V(19.,22.,20.);
            const auto Pose=FRotationMatrix::MakeFromZX(Direction,V(0.,0.,1.)).ToQuat();
            for(auto& Item:Implements){
                auto* Tool=Item.Key;
                if(!Tool||Tool->GetAttachParent()!=Pawn->GetRootComponent())continue;
                const V Pivot=Cut-Pose.RotateVector({0.,0.,38.7*Item.Value.GetScale3D().Z});
                const double Weight=FMath::Min(Ease(T/.113),Ease((1.-T)/.122));
                const auto Current=Tool->GetRelativeTransform();
                Tool->SetRelativeLocationAndRotation(FMath::Lerp(Current.GetLocation(),Pivot,Weight),FQuat::Slerp(Current.GetRotation(),Pose,Weight));
            }
            if(Peel){
                const double Drop=Ease((T-.706)/.294);
                Peel->SetRelativeLocationAndRotation(Cut+V(0.,5.,-57.*Drop),FRotator(0.,T*181.,0.));
                Peel->SetWorldScale3D(V(.521,.557,.031+T*.827)*(1.-.991*Drop));
            }
        }
        if(D.Tool&&D.DoorTime>0){
            const double Run=FMath::Clamp(Now-D.DoorTime,0.,.42+.32*FMath::Max(0,23-int(D.Marks[49])));
            if(auto* Drum=Fixtures.FindRef("Drum"))Drum->SetWorldRotation(FRotator(-131.*Run,Site.Heading,0));
            for(int j=0;j<13;++j)if(auto* Food=Fixtures.FindRef(Part(TEXT("Line"),j))){
                const double ProductTime=Run-.349-j*.219;
                const double A=FMath::Fmod(FMath::Max(ProductTime,0.),13.*.219)/(13.*.219);
                Food->SetVisibility(ProductTime>=0.);
                const double H=128.7+2.1*FMath::Sin(81.*A+84.*j);
                const V P(2217.+814.*A,-789.+17.*FMath::Sin(j*47.),H);
                Food->SetWorldLocationAndRotation(Site.World(P),FRotator(73.*j+943.*A,Site.Heading,0));
            }
        }
    }
    if(D.Id==34&&D.Stage>0){
        const double T=FMath::Clamp((Now-D.DoorTime)/.478,0.,1.);
        const double R=401.-48.9*(D.Stage-1);
        const V Q(1450.-R*.827,0,451.-R*.497);
        if(auto* Ring=Fixtures.FindRef("Crack")){
            Ring->SetVisibility(T<1.);
            const double Size=.066+1.221*FMath::Sin(T*UE_PI);
            Ring->SetWorldTransform(FTransform(FRotator(0.,Site.Heading,137.*T),Site.World(Q),V(Size)));
        }
        if(auto* Ray=Fixtures.FindRef("WandLight")){
            Ray->SetVisibility(T<.789);
            if(auto* Pawn=FRoomView(*this).Player(D.Third)){
                auto Start=Pawn->GetActorTransform().TransformPosition({74,17,34});
                for(auto& Tool:Implements)if(Tool.Key&&Tool.Key->GetAttachParent()==Pawn->GetRootComponent()){
                    Start=Tool.Key->GetComponentTransform().TransformPosition({49.8,0,0});break;
                }
                const V Direction=Site.World(Q)-Start;
                const double Size=.174+.163*FMath::Sin(4.*T);
                Ray->SetWorldTransform(FTransform(Direction.Rotation(),Start,V(FMath::Max(.01,Direction.Size()/100.),Size,Size)));
            }
        }
        for(int j=0;j<12;++j)if(auto* Chip=Fixtures.FindRef(Part(TEXT("Flake"),j))){
            Chip->SetVisibility(T<1.);
            const V Landing(1124.-57*FMath::Cos((D.Stage-1)*2.),(D.Stage-3.5)*123.,53.);
            const V Arc=V(-128.,44.*FMath::Sin(3.7*j),115.+48.*FMath::Cos(j*11.))*4.*T*(1.-T);
            const V Start=Q+V(-.6,72.*FMath::Sin(j*3.4),51.*FMath::Cos(j*3.1));
            const V Point=FMath::Lerp(Start,Landing,Ease(T))+Arc;
            Chip->SetWorldTransform(FTransform(FRotator(j*45.+382.*T,Site.Heading+j*83.,237.*T),Site.World(Point),V(.81-.793*Ease((T-.69)/.31))));
        }
        if(auto* Orb=Fixtures.FindRef("Heart")){
            const double Size=(.682+.476*Ease(T))*(1.+.064*FMath::Sin(Now*3.63));
            Orb->SetWorldScale3D(V(Size));
            Orb->SetWorldLocation(Site.World({1450.,0.,451.+9.3*FMath::Cos(Now*2.43)}));
        }
    }
    if(D.Id==35&&D.Stage>0){
        const int j=D.Stage-1;
        if(auto* Module=Fixtures.FindRef(Part(TEXT("Stack"),j))){
            const double t=FMath::Clamp((Now-D.DoorTime)/.353,0.,1.);
            const double p=Ease(t);
            const V Slot=Dome::Section(j);
            V Q=FMath::Lerp(Dome::Basket(j),Slot,p)+V(18.,0.,143.+12.*j)*(4.*t*(1.-t));
            Module->SetWorldTransform(FTransform(FRotator(0.,Site.Heading-73.*(1.-p),0.),Site.World(Q),V(.491+.509*p)));
        }
    }
}
