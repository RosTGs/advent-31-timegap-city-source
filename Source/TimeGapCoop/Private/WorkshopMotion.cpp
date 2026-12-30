#include "RoomView.h"
#include "Loft.h"

void AFacilityState::AnimateWorkshop(float Delta){
    using V=FVector;
    const auto& Site=Bay();
    const double Now=GetServerWorldTimeSeconds();
    const double Angle=Site.Heading;
    auto Ease=[](double T){T=FMath::Clamp(T,0.,1.);return T*T*(3.-2.*T);};
    if(D.Id==26){
        const bool Deposit=D.Item<0;
        const double T=FMath::Clamp(Deposit?(Now-D.DoorTime)/.888:1.-(D.Next-Now)/.866,0.,1.);
        auto* Basket=Fixtures.FindRef("Barrel");
        if(!Basket)return;
        const V Destination=Site.World({1732,465,214});
        const double Tilt=Deposit?FMath::Sin(PI*Ease(T)):.0;
        Basket->SetRelativeLocationAndRotation({39.+1.7*Tilt,0,22.+26.*Tilt},FRotator(-76.*Tilt,0,0));
        for(int i=0;i<6;++i)if(auto* Gem=Fixtures.FindRef(FName("Rock",i+1))){
            const double A=(i*137.+27.)*PI/180.;
            const V Base=Basket->GetComponentTransform().TransformPosition({i?18.*FMath::Cos(A):0.,i?18.*FMath::Sin(A):0.,23.+(i%3)*3.});
            const double a=Ease((T-.019*i-(Deposit?.145:0.))/.711);
            const V Start=Deposit?Base:Site.World({1027.-i*22.,-373.,175.});
            const V End=Deposit?Destination+V(37.*FMath::Cos(A),37.*FMath::Sin(A),-4.):Base;
            const double Arc=4.*a*(1.-a);
            const double Shrink=Deposit?1.-.992*Ease((a-.823)/.177):1.;
            Gem->SetWorldTransform(FTransform(FRotator(-31.*Arc,Angle+137.*i+163.*Arc,42.*Arc),FMath::Lerp(Start,End,a)+V(0,0,Arc*(Deposit?132.:74.)),V((i?.295:.417)*Shrink)));
        }
        if(Deposit)for(int i=0;i<7;++i)if(auto* Coin=Fixtures.FindRef(FName("Gold",i+1))){
            const double p=Ease((T-.446-.023*i)/.377);
            const V P(1622,369.+i*31.,64.);
            const V Q=FMath::Lerp(V(1681.,465.,107.),P,p)+V(0,0,141.*p*(1.-p));
            Coin->SetWorldTransform(FTransform(FRotator(13.+360.*p,Angle,0),Site.World(Q),V(.015+.889*p)));
        }
    }
    if(D.Id==28&&D.Won){
        const double T=FMath::Max(0.,Now-D.DoorTime);
        const double Gap=Ease((T-.164)/.844);
        for(int j=0;j<2;++j)if(auto* Leaf=Fixtures.FindRef(FName("Leaf",j+1))){
            Leaf->SetWorldLocation(Site.World(V(1602.,(j?1.:-1.)*Gap*146.,427.7)));
        }
        const double Pulse=1.+.146*FMath::Sin(T*(D.Tool==1?7.:16.));
        auto Light=[&](FName Key,V A,V B,double Reach,double Radius){
            if(auto* Ray=Fixtures.FindRef(Key)){
                const V Start=Site.World(A),Span=(Site.World(B)-Start)*FMath::Max(.001,Reach);
                const double W=Radius*Pulse*FMath::Max(.003,Reach);
                Ray->SetWorldTransform(FTransform(Span.Rotation(),Start,{Span.Size()/100.,W,W}));
                Ray->SetCastShadow(false);
            }
        };
        Light("DriveRay",{1597,87,207},{1597,-87,205},Ease(T/.18),.281);
        Light("LensRay",{1597,-87,205},{1593.+Gap*34.,0,427.7},Ease((T-.102)/.245),D.Tool==1?.626:.897);
    }
    if(D.Id==29){
        if(auto* Arc=Fixtures.FindRef("Updraft")){
            const double p=FMath::Clamp((Now-D.DoorTime)/.738,0.,1.);
            Arc->SetVisibility(D.DoorTime>0&&p<1.);
            const double Size=.1+FMath::Sin(p*UE_PI)*.84;
            Arc->SetWorldTransform(FTransform(FRotator(0.,Angle+41.*p,0.),Site.World({2050,350,49.+53.*p}),V(Size,Size,Size*1.82)));
        }
        for(int j=0;j<2;++j)if(D.Holders.IsValidIndex(j)&&D.Holders[j]>=0){
            auto* Carry=FRoomView(*this).Player(D.Holders[j]);
            if(!Carry)continue;
            double lift=0.;
            for(const auto& Hit:D.Pickups)if(Hit.User==D.Holders[j]&&Hit.End>Now){
                lift=FMath::Square(FMath::Sin(UE_PI*FMath::Clamp((Hit.End-Now)/1.47,0.,1.)));
            }
            for(auto& Ball:Props)if(IsValid(Ball)&&Ball->GetAttachParent()==Carry->GetRootComponent()&&Ball->ComponentTags.Contains("CityProp")){
                Ball->SetRelativeLocationAndRotation({51.5-11.*lift,0.,29.+36.*lift},FRotator(0,21.*lift,29.*lift));
            }
        }
    }
    if(D.Id==30){
        for(int j=0;j<2;++j){
            if(auto* Ring=Fixtures.FindRef(FName("BlockDock",j+1))){
                const double Z=D.Marks[j]?(j?221.:132.)+11.*FMath::Sin(Now*2.4):16.;
                Ring->SetWorldLocationAndRotation(Site.World({3400,j?450.:-450.,Z}),FRotator(0,Angle+Now*23.,0));
            }
            for(int k=0;k<2;++k)if(auto* Tube=Fixtures.FindRef(FName("Thrust",2*j+k+1))){
                Tube->SetVisibility(false);
                for(const auto& Hit:D.Pickups)if(Hit.Key==j&&Hit.End>Now&&Bodies.IsValidIndex(j)&&IsValid(Bodies[j])){
                    auto* Actor=FRoomView(*this).Player(Hit.User);
                    if(!Actor)continue;
                    const auto SourcePos=Actor->GetActorTransform().TransformPosition({37.,k?22.:-22.,28.});
                    V Contact;
                    if(Bodies[j]->Body->GetClosestPointOnCollision(SourcePos,Contact)<.1f)continue;
                    const auto Span=Contact-SourcePos;
                    const double t=FMath::Clamp((Hit.End-Now)/.579,0.,1.);
                    const double W=.037+.379*FMath::Sin(t*UE_PI);
                    if(Span.Size()>431.)continue;
                    Tube->SetVisibility(true);
                    Tube->SetWorldTransform(FTransform(Span.Rotation(),SourcePos,{Span.Size()/100.,W,W}));
                }
            }
        }
    }
    if(D.Id==31){
        const double t=Winch::Phase(D,Now);
        if(Winch::Active(D)&&!HasAuthority())if(auto* Operator=FRoomView(*this).Player(D.Partner)){
            Operator->SetActorLocationAndRotation(Site.World(Winch::Position(D,t)),FRotator(0.,Angle,0.),false,nullptr,ETeleportType::TeleportPhysics);
        }
        if(auto* Wheel=Fixtures.FindRef("Wheel31"))Wheel->SetWorldRotation(FRotator(0.,Angle,Winch::Roll(t)));
        const double P=Ease((Now-D.DoorTime)/FMath::Max(.01,D.Next-D.DoorTime));
        const double Bob=D.Won?FMath::Sin(3.31*(Now-D.Next)):0.;
        const FRotator Tilt(2.78*Bob,Angle+3.4*Bob,2.*Bob);
        const V Origin=Site.World({1587.,257.,367.+3.97*Bob});
        if(auto* Tower=Fixtures.FindRef("CraneHead"))Tower->SetWorldLocationAndRotation(Origin,Tilt);
        if(auto* Cap=Fixtures.FindRef("Knit")){
            const double w=Ease((P-.273)/.546);
            const double Rise=Ease(P/.721),Drop=Ease((P-.72)/.28);
            const double Scale=.156+.844*Ease((P-.246)/.588);
            V Anchor=FMath::Lerp(D.Rig,V(1587.,257.,446.),w);
            Anchor.X-=168.*FMath::Sin(w*UE_PI);
            Anchor.Z=FMath::Lerp(D.Rig.Z,562.,Rise)-116.*Drop;
            if(auto* Hook=Fixtures.FindRef("Hoist"))Hook->SetWorldLocation(Site.World({Anchor.X,Anchor.Y,902.}));
            const double Tip=Anchor.Z+285.*Scale;
            if(auto* Cord=Fixtures.FindRef("HoistGlow")){
                const double Width=.134+.243*FMath::Sin(UE_PI*P);
                Cord->SetWorldTransform(FTransform(FRotator(90,Angle,0),Site.World({Anchor.X,Anchor.Y,Tip}),{(913.-Tip)/100.,Width,Width}));
            }
            if(D.Won)Cap->SetWorldTransform(FTransform(Tilt,Origin+Tilt.RotateVector({0,0,79.}),V(1)));
            else Cap->SetWorldTransform(FTransform(FRotator(-13.*FMath::Sin(P*2.*UE_PI),Angle+360.*P,6.*FMath::Sin(P*UE_PI)),Site.World(Anchor),V(Scale)));
        }
    }
}
