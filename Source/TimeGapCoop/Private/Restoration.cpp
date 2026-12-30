#include "RoomView.h"
#include "GameFramework/PlayerState.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace Quarters
{
using V=FVector;
inline FName Part(const TCHAR* Type,int J){return FName(Type,J+1);}
inline double Ease(double T){T=FMath::Clamp(T,0.,1.);return T*T*(3.-2.*T);}
inline V Home(int J){return V(1620.,J?486.:-486.,8.);}
inline V Carried(int I){return I==43?V(39.2,0.,24.):V(43.7,0.,20.);}
inline V Delivery(int J){return V(3611.,92.*(J-1),139.);}
inline V Surface(int J){
    const double Y=(J%4-1.5)*190.;
    return J<12?V(790.+J/4*185.,Y,11.8):V(1983.,Y,76.+(J-12)/4*113.);
}
inline V Belt(double Distance){
    return {740.+Distance,-823.+171.7*FMath::Sin(Distance*.00229),116.2};
}
}

void FRoomView::Restoration(){
    using Quarters::Part;
    const auto& M=D.Marks;
    const double Now=S.GetServerWorldTimeSeconds();
    auto Save=[&](FName Key,UStaticMeshComponent* C){if(C)S.Fixtures.Add(Key,C);return C;};
    switch(D.Id){
    case 41:{
        for(int j=0;j<4;j++)if(!M[j])At("Boots",{828.+371*(j/2),337.*(j%2-.5),17},-38.+66.*j);
        for(const auto& Hit:D.Streams)if(Hit.AtSlot(4)&&Hit.End>Now){
            for(int i=0;i<3;++i)Save(Part(TEXT("Dab"),3*Hit.User+i),At("WashWisp",Hit.Impact));
        }
        for(int j=0;j<2;j++){
            FString Name=j?"Lounge":"WritingDesk";
            const V Final=Quarters::Home(j);
            const bool Done=M[j+4]>0;
            const int U=D.Holders[j+4];
            if(!Done)At(j?"Trace1":"Trace0",Final+V(0,0,4.1));
            if(U>=0)Hand(U,Name,V(j?78.:70.,0.,-27.),0,.753);
            else{
                const V P=Done?Final:V(707,j?544:-544,8);
                auto* C=At(Name,P,Done?0.:j?29.:-24.);
                if(Done)Save(Part(TEXT("Landed"),j),C);
                auto* Base=Box(P+V(0,0,47),V(94,j?97:176,91),Done?0.:j?29.:-24.,true);
                if(Base){
                    Base->SetCollisionResponseToChannel(ECC_Pawn,ECR_Ignore);
                    Save(Part(TEXT("Clearance"),j),Base);
                }
            }
        }
        const bool Tidying=M[0]+M[1]+M[2]+M[3]<4;
        for(auto& PS:S.PlayerArray)if(auto* Member=Cast<ACoopPlayerState>(PS.Get());Member&&Member->Participates&&Member->GetPawn()){
            const int U=Member->GetPlayerId();
            if(Tidying&&!D.Holders.Contains(U))if(auto* Tool=Hand(U,"Mop",{109.,23.,-78.}))S.Implements.Add(Tool,Tool->GetRelativeTransform());
        }
        break;
    }
    case 42:{
        Equip("Hose",{34,23,21},-8,.752);
        const V Across=FRotator(0.,Heading,0.).RotateVector(V::RightVector);
        for(int i=0;i<24;++i){
            const bool Wall=i>=12;
            const V P=Quarters::Surface(i);
            auto* Hit=D.Pickups.FindByPredicate([i](const FMaterialPickup& E){return E.Key==i;});
            const bool Active=Hit&&Hit->End>Now;
            const V Extent(Wall?1.131:1.85,1.90,1.);
            auto Section=[&](bool Foam,bool Dynamic){
                V Q=P;
                if(Foam)Q+=Wall?V(-6.4,0,0):V(0,0,5.8);
                auto* Tile=At(Foam?"Soak1":"Soak0",Q,0,Extent,false,Wall?90:0);
                if(!Tile)return;
                Tile->SetCastShadow(false);
                if(Dynamic){
                    if(auto* Paint=Tile->CreateDynamicMaterialInstance(0)){
                        Paint->SetVectorParameterValue(TEXT("Across"),FLinearColor(Across.X,Across.Y,Hit->Point.X<0?-1.:1.,1.));
                        Paint->SetScalarParameterValue(TEXT("Reveal"),Foam&&M[i]==1?1.f:0.f);
                    }
                    Save(Part(Foam?TEXT("Foam"):TEXT("Grime"),i),Tile);
                }
            };
            if(!M[i])Section(false,false);
            if(M[i]==1&&Active)Section(false,true);
            if(M[i]==1||(M[i]==2&&Active))Section(true,Active);
        }
        break;
    }
    case 43:{
        Save("Streetcar",At(!D.Stage?"Tram0":D.Won?"Tram2":"Tram1",{1570,0,6}));
        if(!D.Stage)for(int j=0;j<3;++j){
            if(!M[8+j])At(FString::Printf(TEXT("Tarnish%d"),j),{1570,0,6});
            Mark({1195,(j-1)*216.,9},!M[8+j],M[8+j]!=0,1.02f);
        }
        if(D.Stage==3){
            Mark({1222,0,9},true,D.Won,1.42f);
            if(!D.Won&&D.Owner>=0)Save("Dispatch",Hand(D.Owner,"TramInsert",Quarters::Carried(43),0,.665));
        }
        if(!D.Stage||(D.Stage==1&&D.Next>Now))Equip("Hose",{34,23,21},-8,.752);
        else if(D.Stage==1)Equip("GrabCoil",{32,23,22},0,.94);
        for(int i=0;i<4;i++)if(!M[i]){
            V P(1819.+454*(i/2),1032.*(i%2-.5),8);
            At("Scrap",P,i*143.);Mark(P,D.Stage==1,false,1.28f);
        }
        if(D.Stage==2){
            Mark({2761,0,9},true,false,1.27f);
            Spin(At("TramInsert",{2854,0,179},0,V(.784)),FRotator(0,72,0));
        }
        if(D.Stage==3&&!D.Won)At("Approve",{1253,0,125},0,V(.52));
        for(int Side:{-1,1}){
            auto* Roll=At("Intake",{3011.,174.*Side,131.},90.);
            if(D.Stage==1||D.Stage==2)Spin(Roll,FRotator(0.,0.,Side*(D.Stage==2?148.:-39.)));
        }
        if(D.Won){
            Save("Plug",At("TramInsert",{1311.,0.,116.}));
            for(int Side:{-1,1}){
                Save(Part(TEXT("Hail"),int(Side>0)),At("SignalArc",{1302.,0.,418.}));
                Lamp({1261.,258.*Side,123.},FColor(87,237,211),29.,287.);
            }
            Lamp({1216,0,292},FColor(49,255,210),92,526);
        }
        break;
    }
    case 44:{
        Save("Scale",At("Needle",{1409.7,0,88.7},0,V(.611),false,0,-102.));
        for(int j=0;j<9;++j){
            const double A=FMath::DegreesToRadians(-99.+22.5*j);
            Print({1411.7,32.9*FMath::Sin(A),88.7+32.9*FMath::Cos(A)},FString::FromInt(j),11.47f,180,FColor(43,61,73));
        }
        if(!D.Stage)At("BrownBox",{758,0,143});
        if(D.Owner>=0){
            Save("Dispatch",Hand(D.Owner,D.Stage<4?"BrownBox":"Parcel",Quarters::Carried(44),0,.864));
            if(D.Stage==2||D.Stage==4)Save("PlatenBox",At("BrownBox",{758.,0.,143.}));
        }
        if(D.Stage>=2){
            Print({1414.,-93.,177.},FString::Printf(TEXT("%d KG"),D.Stock),26,180,FColor(255,236,162));
            for(int k=0;k<D.Stock;++k)Save(Part(TEXT("Weigh"),k),At("WeightDot",{1407.,-84.,28.+14.9*k},0,V(.512)));
        }
        if(M[27])for(int j=0;j<6;++j){
            At("WeightDot",{2142.,(M[27]==2?-436.:436.)+28.*(j-2.5),231.},0,V(.891));
        }
        Save("Stamp",At("PackingPress",{2917.,0.,237.}));
        for(int j=0;j<D.Score;j++)Save(Part(TEXT("Window"),j),At("Parcel",Quarters::Delivery(j)));
        for(auto& Pt:S.Points())if(Pt.Active&&Pt.Key<7)Mark(V(Pt.P.X-125,Pt.P.Y,9),true,false,1.39f);
        if(D.Stage==6&&!D.Won){
            S.DispatchBox=At("BrownBox",{740,-823,146});
            Save("Finished",At("Parcel",{740,-823,143}));
            for(int i=0;i<21;++i)Save(Part(TEXT("Seam"),i),At("ConveyorSeam",Quarters::Belt(184.*i)));
        }
        break;
    }
    }
    if(!S.Nozzles.IsEmpty()){
        int I=0;
        for(auto& Gear:S.Implements)if(S.Nozzles.Contains(Gear.Key)){
            for(int j=0;j<19;++j){
                auto* Line=Save(Part(TEXT("Supply"),19*I+j),At((I%2)?"GreenLine":"FeedLine",V::ZeroVector));
                if(Line)Line->SetCastShadow(false);
            }
            for(int j=0;j<3;++j){
                auto* Scatter=Save(Part(TEXT("Splash"),3*I+j),At("Mist",V::ZeroVector));
                if(Scatter){Scatter->SetVisibility(false);Scatter->SetCastShadow(false);}
            }
            ++I;
        }
    }
}

void FRoomView::RestoreStep(float Delta){
    using Quarters::Ease;
    using Quarters::Part;
    auto Get=[&](const TCHAR* Tag,int J){return S.Fixtures.FindRef(Part(Tag,J));};
    const double Now=S.GetServerWorldTimeSeconds();
    const auto& M=D.Marks;
    if(D.Id==41){
        for(int j=0;j<2;++j)if(auto* Base=Get(TEXT("Clearance"),j)){
            if(Base->GetCollisionResponseToChannel(ECC_Pawn)==ECR_Block)continue;
            bool Clear=true;
            for(const auto& PS:S.PlayerArray)if(PS&&PS->GetPawn()){
                const auto P=Base->GetComponentTransform().InverseTransformPositionNoScale(PS->GetPawn()->GetActorLocation());
                const V Dims=Base->GetComponentScale().GetAbs()*50.+V(44.,44.,96.);
                if(FMath::Abs(P.X)<Dims.X&&FMath::Abs(P.Y)<Dims.Y&&FMath::Abs(P.Z)<Dims.Z){Clear=false;break;}
            }
            if(Clear)Base->SetCollisionResponseToChannel(ECC_Pawn,ECR_Block);
        }
        for(const auto& Hit:D.Streams){
            if(!Hit.AtSlot(6))continue;
            if(Hit.User<4){
                const double T=FMath::Clamp(1.-(Hit.End-Now)/.57,0.,1.);
                for(int j=0;j<3;++j)if(auto* Bubbles=Get(TEXT("Dab"),3*Hit.User+j)){
                    Bubbles->SetVisibility(T<1.);
                    V P(Hit.Impact.X,Hit.Impact.Y,19.);
                    P+=FRotator(0.,-38.+66.*Hit.User,0.).RotateVector({59.*(j-1),13.*(j%2?1.:-1.),19.*T*(1.-T)});
                    Bubbles->SetWorldTransform(FTransform(FRotator(0.,Heading+79.*T,j*5.),B.World(P),V(.815-.811*Ease(T))));
                }
            }else if(auto* Furniture=Get(TEXT("Landed"),Hit.User-4)){
                const double T=FMath::Clamp(1.-(Hit.End-Now)/.481,0.,1.);
                const V P=FMath::Lerp(Hit.Impact,Quarters::Home(Hit.User-4),Ease(T))+V(0.,0.,36.*T*(1.-T));
                Furniture->SetWorldTransform(FTransform(FRotator(0.,Heading,0.),B.World(P),V(.753+.247*Ease(T))));
            }
        }
    }
    if(D.Id==42){
        for(const auto& Hit:D.Pickups){
            if(!Hit.AtSlot(24))continue;
            const double T=FMath::Clamp(1.-(Hit.End-Now)/.462,0.,1.);
            const double Side=Hit.Point.X;
            const float Progress=Ease(T*(Side==0.?1.21:1.27)-(Side==0.?0.:.26));
            for(const TCHAR* Layer:{TEXT("Foam"),TEXT("Grime")})if(auto* Tile=Get(Layer,Hit.Key)){
                if(!Tile->IsVisible())continue;
                if(auto* Paint=Cast<UMaterialInstanceDynamic>(Tile->GetMaterial(0)))Paint->SetScalarParameterValue(TEXT("Progress"),Progress);
                if(T>=1.&&(M[Hit.Key]==2||Layer[0]=='G'))Tile->SetVisibility(false);
            }
        }
    }
    if(!S.Nozzles.IsEmpty()){
        int I=-1;
        for(auto& Gear:S.Implements)if(S.Nozzles.Contains(Gear.Key)){
            ++I;
            auto* Tool=Gear.Key;
            if(!Tool||!Tool->GetAttachParent())continue;
            auto* Pawn=Cast<APawn>(Tool->GetAttachParent()->GetOwner());if(!Pawn)continue;
            const auto* PS=Pawn->GetPlayerState();
            const auto* Flow=PS?D.Streams.FindByPredicate([PS](const FWashStroke& Event){return Event.User==PS->GetPlayerId();}):nullptr;
            const bool Live=Flow&&Flow->End>Now;
            const double Side=I%2?1.:-1.;
            const auto From=D.Id==42?V(1731.,Side*560.+24.,14.):V(921.,535.,14.);
            const V End=B.Local(Tool->GetComponentTransform().TransformPosition({-42.9,-26.6,-76.9}));
            const V Rider=B.Local(Pawn->GetActorLocation());
            const V Hip=B.Local(Pawn->GetActorTransform().TransformPosition({-36.,52.,-72.}));
            const V Seat(Hip.X,Hip.Y,16.8);
            const double Turn=FMath::Clamp((From.X-Rider.X)*.161,-170.,131.);
            const V Away(From.X-(D.Id==42?219.:116.),From.Y-Side*84.,15.);
            const V Toward(Seat.X-Turn,Seat.Y+Side*97.,17.);
            V Last=From;
            // A floor run ending in a flexible service loop between the operator and the gun.
            for(int j=0;j<19;++j){
                V Next;
                if(j<14){
                    const double T=(j+1)/14.,W=1.-T;
                    Next=From*(W*W*W)+Away*(3.*T*W*W)+Toward*(3.*T*T*W)+Seat*(T*T*T);
                    Next.Y+=FMath::Sin(6.21*T)*FMath::Sin(UE_PI*T)*41.;
                    Next.Z+=FMath::Min(.93,FMath::Abs(Next.X-Rider.X)*.01);
                }else{
                    const double T=(j-13)/5.;
                    const V Curl=B.Local(Pawn->GetActorTransform().TransformPosition({-21.,51.,-89.}));
                    Next=FMath::Lerp(FMath::Lerp(Seat,Curl,T),FMath::Lerp(Curl,End,T),T);
                    Next.Z=FMath::Lerp(Seat.Z,End.Z,T*T);
                }
                if(auto* Tube=Get(TEXT("Supply"),I*19+j)){
                    const V Dir=B.World(Next)-B.World(Last);
                    Tube->SetWorldTransform(FTransform(Dir.Rotation(),B.World(Last),V(FMath::Max(Dir.Size(),1.)*.01,.83,.83)));
                }
                Last=Next;
            }
            for(int j=0;j<3;++j)if(auto* Cloud=Get(TEXT("Splash"),3*I+j)){
                Cloud->SetVisibility(Live);
                if(!Live)continue;
                const double Cycle=FMath::Clamp((Flow->End-Now)/.54,0.,1.);
                const double Sweep=FMath::Sin(Cycle*UE_PI*2.)*FMath::Sin(Cycle*UE_PI);
                const bool Wall=D.Id==43||Flow->Impact.X>1820.;
                const double Fraction=FMath::Fmod(Now*3.41+.333*j,1.);
                const V Aim=Flow->Impact+V(0.,Sweep*(Flow->Wide?80.:24.),0.);
                const V Spot=Aim+(Wall?V(-53.*Fraction,0.,3.-31.*Fraction*Fraction):V(0.,0.,7.+107.*Fraction*(1.-Fraction)));
                const double Scale=(Flow->Wide?2.97:.774)*(.544+Fraction);
                Cloud->SetWorldTransform(FTransform(FRotator(Wall?90.:0.,Heading+(Wall?0.:Now*217.),Wall?Now*183.:0.),B.World(Spot),V(Scale,Scale,.741)));
            }
        }
    }
    if(D.Id<43)return;
    const double Elapsed=FMath::Max(0.,Now-D.DoorTime);
    if(auto* Pack=S.Fixtures.FindRef("Dispatch")){
        if(M[25]&&Elapsed<.477&&Pack->GetAttachParent()){
            const double T=FMath::Clamp(Elapsed/.477,0.,1.);
            const auto End=Pack->GetAttachParent()->GetComponentTransform().TransformPosition(Quarters::Carried(D.Id));
            const V P=FMath::Lerp(B.World(D.Rig),End,M[25]==2?T:Ease(T))+V(0.,0.,(M[25]==2?108.:76.)*T*(1.-T));
            Pack->SetWorldLocation(P);
            if(T<.8)Pack->ComponentTags.Remove("CityProp");
        }else{
            Pack->SetRelativeLocation(Quarters::Carried(D.Id));
            if(Pack->ComponentTags.Num()==1)Pack->ComponentTags.Insert(FName("CityProp"),0);
        }
    }
    if(D.Id==43){
        if(auto* Plug=S.Fixtures.FindRef("Plug")){
            const double T=FMath::Clamp(Elapsed/.613,0.,1.);
            const V End(1314.,0.,119.);
            const V Q=FMath::Lerp(D.Rig,End,Ease(T))+V(0.,0.,58.*T*(1.-T));
            Plug->SetWorldTransform(FTransform(FRotator(0.,Heading,0.),B.World(Q),V(.665+.335*T)));
            Plug->SetVisibility(T<.993);
        }
        for(int j=0;j<2;++j)if(auto* Indicator=Get(TEXT("Hail"),j)){
            const double Pulse=FMath::Fmod(Elapsed,1.613)/1.613;
            Indicator->SetWorldTransform(FTransform(FRotator(0.,Heading,180.*j),B.World({1296.,0.,416.}),V(1.+Pulse*.66)));
            Indicator->SetVisibility(Elapsed>.61&&Pulse<.874);
        }
        return;
    }
    if(D.Id==44){
        const double ScaleTime=D.Stage==2&&!M[25]?Elapsed:3.;
        const double Needle=Ease((ScaleTime-.241)/.47);
        if(auto* Gauge=S.Fixtures.FindRef("Scale")){
            const double Wobble=ScaleTime<1.3?FMath::Sin(32.*ScaleTime)*Needle*16.*FMath::Exp(-FMath::Max(ScaleTime-.33,0.)*2.841):0.;
            Gauge->SetWorldRotation(FRotator(0.,Heading,-99.+D.Stock*22.5*Needle+Wobble));
        }
        for(int j=0;j<D.Stock;++j)if(auto* Dot=Get(TEXT("Weigh"),j))Dot->SetVisibility(j<Needle*D.Stock);
        const bool Packing=D.Stage==4&&!M[25];
        const double T=Packing?FMath::Clamp(Elapsed/1.227,0.,1.):ScaleTime<1.141?FMath::Clamp(ScaleTime/1.141,0.,1.):1.;
        const double Seat=FMath::Min(Ease(T/.33),Ease((1.-T)/.293));
        const double Press=Packing?FMath::Min(Ease((T-.21)/.241),Ease((.789-T)/.231)):0.;
        if(auto* Head=S.Fixtures.FindRef("Stamp"))Head->SetWorldLocation(B.World({2917.,0.,237.-38.9*Press}));
        auto* Pack=S.Fixtures.FindRef("Dispatch");
        if(auto* Tray=S.Fixtures.FindRef("PlatenBox");Tray&&Pack&&Pack->GetAttachParent()&&!M[25]){
            const V Rest=Packing?V(2917.,0.,160.):V(1533.,0.,192.);
            const V End=B.Local(Pack->GetAttachParent()->GetComponentTransform().TransformPosition(Quarters::Carried(44)));
            const bool Packed=Packing&&T>=.566;
            const V Point=FMath::Lerp(T<.5?D.Rig:End,Rest,Seat)+V(0.,0.,73.*Seat*(1.-Seat));
            Tray->SetWorldTransform(FTransform(FRotator(0.,Heading,0.),B.World(Point),V(.864+.136*Seat)));
            Tray->SetVisibility(!Packed&&T<1.);
            Pack->SetVisibility(Packed||T>=1.);
            if(T<1.){
                Pack->ComponentTags.Remove("CityProp");
                if(Packed)Pack->SetWorldLocation(B.World(Point));
            }
        }
        if(D.Stage==5)if(auto* Box0=Get(TEXT("Window"),0)){
            const double U=FMath::Clamp(Elapsed/.491,0.,1.);
            Box0->SetWorldLocation(B.World(FMath::Lerp(D.Rig,Quarters::Delivery(0),Ease(U))+V(0.,0.,91.*U*(1.-U))));
        }
        if(S.DispatchBox){
            const double X=3850.*(1.-FMath::Clamp((D.Next-Now)/4.24,0.,1.));
            const FRotator Angle(0.,Heading+FMath::RadiansToDegrees(FMath::Atan(.393*FMath::Cos(.00229*X))),0.);
            S.DispatchBox->SetVisibility(X<2176.);
            if(auto* Arrival=S.Fixtures.FindRef("Finished")){
                Arrival->SetVisibility(X>=2176.);
                Arrival->SetWorldLocationAndRotation(B.World(Quarters::Belt(X)+V(0.,0.,26.)),Angle);
            }
            for(int j=0;j<21;++j)if(auto* Seam=Get(TEXT("Seam"),j)){
                const double X0=FMath::Fmod(X+3850.*j/21.,3850.);
                const double Yaw=FMath::RadiansToDegrees(FMath::Atan(.393*FMath::Cos(.00229*X0)));
                Seam->SetWorldLocationAndRotation(B.World(Quarters::Belt(X0)),FRotator(0.,Heading+Yaw,0.));
            }
        }
    }
}
