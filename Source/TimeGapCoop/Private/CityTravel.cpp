#include "Facility.h"
#include "Meridian.h"
#include "CityCar.h"
#include "CityVista.h"
#include "TimeGallery.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Camera/PlayerCameraManager.h"

using V=FVector;
TArray<V> UFacilityCatalog::Route(V Start,int32 Destination)const{
    TArray<V> Path;
    static const FCityAddress Tower=ACityVista::Address();
    static const FCityAddress Beacon=FHarbourWatch::Address();
    static const FCityAddress Gallery=TimeGallery::Address();
    static const FCityAddress Piers[]={FPortLift::Address(0),FPortLift::Address(1)};
    const FCityAddress* Address=(Destination==50||Destination==51)?&Piers[Destination-50]:Destination==TimeGallery::RouteID?&Gallery:Destination==48?&Beacon:Destination==ACityVista::RouteID?&Tower:Destination<0&&Counters.IsValidIndex(-1-Destination)?&Counters[-1-Destination]:nullptr;
    if(Bays.IsEmpty()||(!Address&&!Bays.IsValidIndex(Destination-1))||Streets.IsEmpty())return Path;
    const auto& Target=Bays[Address?0:Destination-1];
    const int N=Streets.Num();int Finish=Address?Address->Stop:Target.Stop;
    if(!Streets.IsValidIndex(Finish))return Path;
    TArray<double> Cost;TArray<int32> Prev;TBitArray<> Seen(false,N);
    Cost.Init(1e12,N);Prev.Init(-1,N);
    int First=0;double Best=1.e14;
    for(int j=0;j<N;++j){
        double Dist=V::DistSquared2D(Start,Streets[j]);
        if(Dist<Best){Best=Dist;First=j;}
    }
    Cost[First]=0;
    // Connect the car to the nearest road segment. Consider either end for the next turn.
    int Ea=-1,Eb=-1;bool Directed=false;
    V Closest=Streets[First];
    for(int i=0;i+1<Roads.Num();i+=2){
        int A=Roads[i],B=Roads[i+1];if(!Streets.IsValidIndex(A)||!Streets.IsValidIndex(B))continue;
        V On=FMath::ClosestPointOnSegment(Start,Streets[A],Streets[B]);
        double Ds=V::DistSquared2D(On,Start);
        if(Ds<Best){Best=Ds;Ea=A;Eb=B;Closest=On;Directed=OneWayIndex>=0&&i>=OneWayIndex*2;}
    }
    // At a known bay, leave by its surveyed driveway. A nearby junction can be closer as the crow flies.
    for(const auto& B:Bays)if(B.Number>1&&Streets.IsValidIndex(B.Stop)&&V::DistSquared2D(Start,B.Parking)<=FMath::Square(315.)){
        Cost[First]=1.e12;First=B.Stop;Cost[First]=0.;Ea=Eb=-1;break;
    }
    if(Ea>=0){
        Cost[First]=1.e12;if(!Directed)Cost[Ea]=V::Dist2D(Closest,Streets[Ea]);Cost[Eb]=V::Dist2D(Closest,Streets[Eb]);
    }
    for(int iter=0;iter<N;++iter){
        int U=-1;double Value=1.e12;
        for(int j=0;j<N;++j)if(!Seen[j]&&Cost[j]<Value){U=j;Value=Cost[j];}
        if(U<0||(!Address&&U==Finish))break;
        Seen[U]=true;
        for(int j=0;j+1<Roads.Num();j+=2){
            int W=Roads[j]==U?Roads[j+1]:(OneWayIndex<0||j<OneWayIndex*2)&&Roads[j+1]==U?Roads[j]:-1;
            if(!Streets.IsValidIndex(W)||Seen[W])continue;
            double NewCost=Value+V::Dist2D(Streets[U],Streets[W]);
            if(NewCost<Cost[W]){Cost[W]=NewCost;Prev[W]=U;}
        }
    }
    if(Address&&Streets.IsValidIndex(Address->Other)){
        int B=Address->Other;
        if(Cost[B]+V::Dist2D(Streets[B],Address->Road)<Cost[Finish]+V::Dist2D(Streets[Finish],Address->Road))Finish=B;
    }
    if(Cost[Finish]>=1.e12)return Path;
    for(int j=Finish;j>=0;j=Prev[j])Path.Insert(Streets[j],0);
    if(Ea>=0&&V::Dist2D(Start,Closest)>370.)Path.Insert(Closest,0);
    if(Address){
        const bool OnStreet=Ea>=0&&((Ea==Address->Stop&&Eb==Address->Other)||(Ea==Address->Other&&Eb==Address->Stop));
        if(OnStreet)Path.Reset();
        const double Dist=V::Dist2D(Start,Address->Road);
        int Step=0;
        if(Dist>735.)Path.Add(Address->Road);
        else Path.Reset();
        double BestLeg=570.;
        for(int n=0;n+1<Address->Trail.Num();++n){
            const double B=V::Dist2D(Start,FMath::ClosestPointOnSegment(Start,Address->Trail[n],Address->Trail[n+1]));
            if(B<BestLeg){BestLeg=B;Step=n+1;Path.Reset();}
        }
        for(int n=Step;n<Address->Trail.Num();++n){
            if(Path.IsEmpty()||!Path.Last().Equals(Address->Trail[n],.01))Path.Add(Address->Trail[n]);
        }
        return Path;
    }
    if(Path.IsEmpty()||!Path.Last().Equals(Target.Parking,.1))Path.Add(Target.Parking);
    if(V::Dist2D(Start,Target.Parking)<900)Path.Reset();
    Path.Add(Target.Entry);
    return Path;
}
ACityCar* AFacilityState::InCar(const APlayerState* PS)const{
    for(ACityCar* Car:Fleet)if(IsValid(Car)&&Car->SeatIndex(PS)>=0)return Car;
    return nullptr;
}
ACityCar* AFacilityState::Closest(APawn* Pawn,float Range)const{
    if(!Pawn)return nullptr;
    ACityCar* Best=nullptr;
    for(ACityCar* Car:Fleet)if(IsValid(Car)&&Car->Count()<4){
        double Distance=V::Dist(Pawn->GetActorLocation(),Car->GetActorLocation());
        if(Distance<Range){Best=Car;Range=Distance;}
    }
    return Best;
}
void AFacilityState::StationCars(){
    if(!Library||!HasAuthority())return;
    V Dock=Library->Bays[0].Parking+V(0,0,105);
    for(int j=0;j<4;j++){
        V P=Dock+V((1.5-j)*437.,0,0);
        if(Fleet.IsValidIndex(j)&&IsValid(Fleet[j]))Fleet[j]->Dock(P,90);
        else {
            FActorSpawnParameters Params;
            Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            if(auto* Car=GetWorld()->SpawnActor<ACityCar>(P,FRotator(0,90,0),Params))Fleet.Add(Car);
        }
    }
    UE_LOG(LogTemp,Display,TEXT("CITY_DEPOT count=%d origin=%s"),Fleet.Num(),*Dock.ToString());
}
void AFacilityState::StartCity(){
    if(!Library||!HasAuthority())return;
    int I=0;
    for(auto It=GetWorld()->GetPlayerControllerIterator();It;++It){
        auto* C=Cast<AFacilityController>(It->Get());if(!C||!C->GetPawn()||!C->GetPlayerState<ACoopPlayerState>()->Participates)continue;
        V Dock=Library->Bays[0].Parking+V(0,0,95);
        APawn* P=C->GetPawn();
        P->SetActorLocationAndRotation(Dock+V(218.+(I%2?1.:-1.)*(I<2?74.:174.),I<2?-272.:-228.,0),FRotator(0,90,0),false,nullptr,ETeleportType::TeleportPhysics);
        C->SetControlRotation(FRotator(-9,90,0));C->ClientSetRotation(FRotator(-9,90,0),true);
        P->ForceNetUpdate();++I;
    }
    D.Notice=TEXT("Гараж открыт   •   Выберите автомобиль");
    UE_LOG(LogTemp,Display,TEXT("CITY_START crew=%d"),I);ForceNetUpdate();
}
void AFacilityState::ReturnToRoad(){
    if(!Library||!HasAuthority()||!Phase||D.Id<=1)return;
    const auto& Old=Bay();Previous=D.Id;
    StoreCrew();
    // Return to the very door used by the crew, retaining the session ledger and parked vehicles.
    ResetBay(1);
    Phase=1;int I=0;
    for(auto It=GetWorld()->GetPlayerControllerIterator();It;++It){
        auto* C=Cast<AFacilityController>(It->Get());if(!C)continue;
        auto* PS=C->GetPlayerState<ACoopPlayerState>();APawn* P=C->GetPawn();if(!PS||!P)continue;
        PS->Participates=true;PS->Ready=true;PS->ForceNetUpdate();
        auto R=FRotator(-10,Old.Heading+180,0);
        P->SetActorLocationAndRotation(Old.World({-290.-(I/2)*116,I%2?79.:-79.,95}),FRotator(0,R.Yaw,0),false,nullptr,ETeleportType::TeleportPhysics);
        C->SetControlRotation(R);C->ClientSetRotation(R,true);P->ForceNetUpdate();I++;
    }
    Target=Previous%46+1;
    D.Notice=TEXT("Машины остались на стоянке");ForceNetUpdate();
    UE_LOG(LogTemp,Display,TEXT("CITY_RETURN address=%d crew=%d"),Previous,I);
}
void AFacilityState::TravelGuard(){
    if(!HasAuthority()||!Library)return;
    for(auto It=GetWorld()->GetPlayerControllerIterator();It;++It){
        auto* C=Cast<AFacilityController>(It->Get());if(!C||!C->GetPawn()||!C->PlayerState||InCar(C->PlayerState))continue;
        auto* P=Cast<ACoopCharacter>(C->GetPawn());if(!P)continue;
        if(P->GetActorLocation().Z < -155){
            V Point=Bay().Spawn(C->PlayerState->GetPlayerId()%4);
            if(InTown()){
                double Best=1.e20;for(V Q:Library->Streets){
                    double Dist=V::DistSquared2D(Q,P->GetActorLocation());
                    if(Dist<Best){Best=Dist;Point=Q+V(0,0,120);}
                }
            }
            P->GetCharacterMovement()->StopMovementImmediately();P->SetActorLocation(Point,false,nullptr,ETeleportType::TeleportPhysics);
            C->Whisper(TEXT("Возврат на сушу"));P->ForceNetUpdate();
        }
    }
}
void AFacilityController::Steering_Implementation(ACityCar* Car,float Gas,float Wheel,bool Brake){
    auto* S=GetWorld()->GetGameState<AFacilityState>();
    if(IsValid(Car)&&S&&S->InTown()&&S->Fleet.Contains(Car))Car->Control(this,Gas,Wheel,Brake);
}
void AFacilityController::StreetAction(int32 Operation,int32 Destination){
    auto* S=GetWorld()->GetGameState<AFacilityState>();if(!S||!S->Library)return;
    RoadAction(S->D.Epoch,Operation,Destination);
}
void AFacilityController::RoadAction_Implementation(int32 Epoch,int32 Operation,int32 Destination){
    if(!HasAuthority())return;
    auto* S=GetWorld()->GetGameState<AFacilityState>();
    auto* PS=GetPlayerState<ACoopPlayerState>();
    APawn* P=GetPawn();
    if(!S||!P||!PS||!S->Library||S->D.Epoch!=Epoch)return;
    if(Operation==1&&S->D.Id==1&&S->Phase==0&&S->Library->Bays.IsValidIndex(Destination-1)){
        if(GetWorld()->GetTimeSeconds()<NextUse)return;
        NextUse=GetWorld()->GetTimeSeconds()+.16;
        S->Target=Destination;
        S->D.Notice=FString::Printf(TEXT("Из гаража в %02d   %s"),Destination,*S->Library->Bays[Destination-1].Title);
        S->ForceNetUpdate();return;
    }
    if(Operation==16){
        if(!S->InTown()||PS->Participates||PS->Ready||GetWorld()->GetTimeSeconds()<NextUse)return;
        NextUse=GetWorld()->GetTimeSeconds()+.65;
        JoinAtGarage(S);return;
    }
    if(!PS->Participates||S->Phase!=1)return;
    auto* Car=S->InCar(PS);
    double Now=GetWorld()->GetTimeSeconds();if(Now<NextUse)return;
    NextUse=Now+.16;
    if(Operation==2&&IsLocalController()&&!S->InTown()){S->ReturnToRoad();return;}
    if(!S->InTown())return;
    const auto* Robot=Cast<ACoopCharacter>(P);
    if(!Car&&S->PortUse(this,Operation))return;
    if(Operation==11||(Robot&&Robot->AtBench()&&(Operation==0||Operation==5))){
        if(!Car)S->StreetSeat(this);
        return;
    }
    if(Operation==13){
        if(S->Mail.Goal()>=0||Destination<=0)return;
        const int32 From=Destination/1000-1,To=Destination%1000-1;
        const auto& Addresses=S->Library->Counters;
        if(From==To||!Addresses.IsValidIndex(From)||!Addresses.IsValidIndex(To))return;
        if(Addresses[From].Number!=From+1||Addresses[To].Number!=To+1)return;
        S->VisitGallery=false;S->VisitPort=-1;S->Beacon.Visit=false;S->VisitTower=false;
        S->Mail.Collect=From;S->Mail.Deliver=To;S->Mail.Keeper=-1;S->Mail.Passed=0;
        S->D.Notice=FString::Printf(TEXT("P%03d   →   P%03d   •   Заберите посылку"),From+1,To+1);
        UE_LOG(LogTemp,Display,TEXT("CITY_POST_ORDER from=%d to=%d user=%d"),From+1,To+1,PS->GetPlayerId());
        S->ForceNetUpdate();return;
    }
    if(Operation==14){
        if(S->Mail.Goal()<0)return;
        if(!IsLocalController()&&S->Mail.Keeper>=0&&S->Mail.Keeper!=PS->GetPlayerId()){
            UE_LOG(LogTemp,Display,TEXT("CITY_POST_REFUSED player=%d keeper=%d"),PS->GetPlayerId(),S->Mail.Keeper);
            return;
        }
        UE_LOG(LogTemp,Display,TEXT("CITY_POST_RETURN player=%d keeper=%d"),PS->GetPlayerId(),S->Mail.Keeper);
        S->Mail.Clear();S->D.Notice=TEXT("Доставка возвращена на склад");S->ForceNetUpdate();return;
    }
    if(Robot&&Robot->AtBench()&&Operation!=10&&Operation!=1&&Operation!=6&&Operation!=7&&Operation!=8&&Operation!=12)return;
    if(Operation==10){
        if(Car){Car->OperateLift(this);return;}
        if(S->Mail.Keeper!=PS->GetPlayerId())S->Greet(Cast<ACoopCharacter>(P));
        return;
    }
    const bool Valid=S->Library->Bays.IsValidIndex(Destination-1);
    if(Operation==12&&Destination>=0&&Destination<=1){
        if(S->Mail.Goal()>=0){S->D.Notice=TEXT("Завершите доставку или нажмите P");return;}
        S->VisitTower=S->Beacon.Visit=S->VisitGallery=false;S->VisitPort=Destination;
        S->D.Notice=FPortLift::Address(Destination).Label+TEXT("   •   Два пульта на набережной");
        S->ForceNetUpdate();return;
    }
    if(Operation==8){
        if(S->Mail.Goal()>=0){S->D.Notice=TEXT("Завершите доставку или нажмите P");return;}
        S->VisitTower=false;S->Beacon.Visit=false;S->VisitGallery=true;S->VisitPort=-1;
        S->D.Notice=TEXT("Маршрут к Галерее профессий");S->ForceNetUpdate();return;
    }
    if(Operation==15){
        if(Car||!Valid||S->Mail.Goal()>=0||Meridian::Read(P->GetActorLocation())!=Destination||S->Closest(P)){
            UE_LOG(LogTemp,Display,TEXT("CITY_MERIDIAN_REJECT id=%d user=%d"),Destination,PS->GetPlayerId());
            return;
        }
        UE_LOG(LogTemp,Display,TEXT("CITY_MERIDIAN_SELECT id=%d user=%d"),Destination,PS->GetPlayerId());
        Operation=1;
    }
    if(Operation==9){
        if(Car||!Valid||TimeGallery::Sample(P->GetActorLocation())!=Destination)return;
        if(S->Mail.Goal()>=0){S->D.Notice=TEXT("Завершите доставку или нажмите P");return;}
        Operation=1;
    }
    if(Operation==1&&Valid){
        S->VisitGallery=false;S->VisitPort=-1;
        S->Beacon.Visit=false;S->VisitTower=false;S->Target=Destination;S->ForceNetUpdate();
        S->D.Notice=FString::Printf(TEXT("Команда выбрала %02d   %s"),Destination,*S->Library->Bays[Destination-1].Title);return;
    }
    if(Operation==7){
        if(S->Mail.Goal()>=0){S->D.Notice=TEXT("Завершите доставку или нажмите P");return;}
        S->VisitGallery=false;S->VisitPort=-1;S->VisitTower=false;S->Beacon.Visit=true;S->D.Notice=TEXT("Маршрут к маяку");S->ForceNetUpdate();return;
    }
    if(Operation==6&&S->Vista){
        if(S->Mail.Goal()>=0){S->D.Notice=TEXT("Завершите доставку или нажмите P");return;}
        S->VisitGallery=false;S->VisitPort=-1;S->Beacon.Visit=false;S->VisitTower=true;S->D.Notice=TEXT("Маршрут к обзорной башне");S->ForceNetUpdate();return;
    }
    if((Operation==0||Operation==5)&&!Car&&S->BeaconUse(this,Operation))return;
    if((Operation==4||Operation==5)&&!Car){S->PostAction(this,Operation);return;}
    if(Operation==0){
        if(Car){
            if(!Car->ExitSeat(this))ClientMessage(TEXT("Остановите машину и освободите выход"));
            return;
        }
        if(S->Vista&&S->Vista->Operate(this))return;
        if(auto* Nearest=S->Closest(P)){Nearest->Board(this);return;}
        if(S->PostAction(this,0))return;
        for(const auto& B:S->Library->Bays)if(V::Dist(P->GetActorLocation(),B.Entry)<350&&B.Number>1){
            if(IsLocalController()){
                S->Previous=B.Number;S->ResetBay(B.Number);S->ForceNetUpdate();
            }else{
                S->Beacon.Visit=false;S->VisitTower=false;S->VisitGallery=false;S->VisitPort=-1;
                S->Target=B.Number;
                S->D.Notice=FString::Printf(TEXT("Напарник у входа %02d   •   Хост входит через E"),B.Number);
            }
            return;
        }
    }
    if(Operation==3&&!Car&&Now>RecallAt&&P->GetActorLocation().Z<1700.){
        V Park=S->Library->Bays[0].Parking;double Best=V::DistSquared2D(P->GetActorLocation(),Park);
        float Angle=90;
        if(V::Dist2D(P->GetActorLocation(),FHarbourWatch::Centre())<6500.){Park=V(-70611.,45949.,0.);Best=V::DistSquared2D(P->GetActorLocation(),Park);Angle=0.;}
        for(auto& B:S->Library->Bays)if(B.Number>1){
            double Dist=V::DistSquared2D(P->GetActorLocation(),B.Parking);
            if(Dist<Best){Best=Dist;Park=B.Parking;Angle=B.Heading+90;}
        }
        if(V::Dist2D(P->GetActorLocation(),TimeGallery::Center())<3400.){
            Park=TimeGallery::Road();Best=0;Angle=180;
        }
        for(int Dock=0;Dock<2;++Dock){
            const auto Place=FPortLift::Address(Dock);
            if(V::Dist2D(P->GetActorLocation(),Place.Stand)<3460.||V::Dist2D(P->GetActorLocation(),Place.Road)<1330.){
                Park=Place.Road;Best=0;Angle=(S->Library->Streets[Place.Other]-S->Library->Streets[Place.Stop]).Rotation().Yaw;
            }
        }
        if(Best>FMath::Square(5500.)){
            for(V Q:S->Library->Streets)if(V::DistSquared2D(P->GetActorLocation(),Q)<Best){
                Best=V::DistSquared2D(P->GetActorLocation(),Q);Park=Q;Angle=GetControlRotation().Yaw;
            }
        }
        if(auto* Local=S->Closest(P,700);Local)return;
        for(ACityCar* R:S->Fleet)if(R&&!R->Count()&&!R->Lifting()){
            V Place=Park+V(0,0,105);
            FCollisionQueryParams Test(SCENE_QUERY_STAT(RecallCar),false,R);
            if(!GetWorld()->OverlapBlockingTestByChannel(Place,FRotator(0,Angle,0).Quaternion(),ECC_WorldDynamic,FCollisionShape::MakeBox(V(190,108,95)),Test)){
                R->Dock(Place,Angle);RecallAt=Now+6.;S->D.Notice=TEXT("Машина подана к ближайшей стоянке");return;
            }
        }
    }
}
void AFacilityController::CityInput(float Dt){
    auto* S=GetWorld()->GetGameState<AFacilityState>();if(!S||!S->Library||!GetPawn()||!PlayerState)return;
    auto* Car=S->InCar(PlayerState);
    if(Lookout>=0){
        const int Focus=Lookout>=101?TimeGallery::Sample(GetPawn()->GetActorLocation())+100:ACityVista::Viewpoint(GetPawn()->GetActorLocation());
        if(!S->InTown()||Car||MapOpen||!Optics.IsValid()||Focus!=Lookout)ToggleLens(true);
        else{
            auto Delta=(GetControlRotation()-LensOrigin).GetNormalized();
            Delta.Yaw=FMath::Clamp(Delta.Yaw,-28.,28.);Delta.Pitch=FMath::Clamp(Delta.Pitch,-14.,17.);Delta.Roll=0.;
            if(Lookout>=101){
                const V Center=TimeGallery::Focus(Lookout-100);
                Delta.Yaw=FMath::Clamp(Delta.Yaw,-24.,24.);
                FRotator Angle=LensOrigin+Delta;
                Optics->SetActorLocationAndRotation(Center-Angle.Vector()*TimeGallery::Distance,Angle);
            }else Optics->SetActorRotation(LensOrigin+Delta);
        }
    }
    const int Pilot=S->PortRole(PlayerState->GetPlayerId());
    if(Pilot>=0||PortViewSlot>=0)CraneInput(S,Pilot);
    if(Pilot>=0)return;
    if(LastCar.Get()!=Car){
        bool Riding=Car!=nullptr;
        if(auto* Robot=Cast<ACoopCharacter>(GetPawn()))Robot->SetInVehicle(Riding);
        SetViewTarget(Riding?static_cast<AActor*>(Car):static_cast<AActor*>(GetPawn()));
        LastCar=Car;
    }
    if(!S->InTown())return;
    double Now=GetWorld()->GetTimeSeconds();
    if(Car&&Car->SeatIndex(PlayerState)==0&&Now>=NextDrive){
        NextDrive=Now+.034;
        const float Gas=int(IsInputKeyDown(EKeys::W))-int(IsInputKeyDown(EKeys::S));
        const float Wheel=int(IsInputKeyDown(EKeys::D))-int(IsInputKeyDown(EKeys::A));
        Steering(Car,MapOpen?0.f:Gas,MapOpen?0.f:Wheel,MapOpen||IsInputKeyDown(EKeys::SpaceBar));
    }
    if(!MapOpen&&(S->TownTarget()!=RouteTarget||Now>=NextRoute)){
        RouteTarget=S->TownTarget();NextRoute=Now+.25;
        const V Origin=Car?Car->GetActorLocation():GetPawn()->GetActorLocation();
        if(RouteTarget==TimeGallery::RouteID&&!Car&&V::Dist2D(Origin,TimeGallery::Center())<1679.)Route.Reset();
        else if(!Car&&RouteTarget!=TimeGallery::RouteID&&TimeGallery::ExitLine(Origin,Route)){
            const auto Next=S->Library->Route(TimeGallery::Road(),RouteTarget);
            Route.Append(Next);
        }else if(RouteTarget!=48||Car||!S->Beacon.OnFoot(Origin,Route))
            Route=S->Library->Route(Origin,S->TownTarget());
        if(RouteTarget==50||RouteTarget==51){
            const int Dock=RouteTarget-50;
            const FCityAddress Address=FPortLift::Address(Dock);
            if(Car){
                const int End=Route.IndexOfByPredicate([&](const V& Next){return Next.Equals(Address.Road,1.);});
                if(End>=0)Route.SetNum(End+1);
                else if(V::Dist2D(Origin,Address.Road)<896.){Route.Reset();Route.Add(Address.Road);}
            }else if(V::Dist2D(Origin,Address.Stand)<696.){
                const int Side=S->Lift(Dock).Slide>=0?1:S->Lift(Dock).Reach>=0?0:
                    V::DistSquared2D(Origin,FPortLift::Pad(Dock*2))<V::DistSquared2D(Origin,FPortLift::Pad(Dock*2+1))?0:1;
                const V Branch=FPortLift::Point(Dock,Side?-380.:380.,267.4,16.);
                const V Station=FPortLift::Pad(Dock*2+Side);
                Route.Reset();
                if(V::Dist2D(Origin,FMath::ClosestPointOnSegment(Origin,Branch,Station))>128.)Route.Add(Branch);
                Route.Add(Station);
            }
        }
        if(RouteTarget==1&&Car&&!Car->Berth.Slot.IsNearlyZero()){
            // A car ends the trip under its own numbered hoist. Only pedestrians need the atrium approach.
            const auto& Home=S->Library->Bays[0];
            const V Slot=Car->HomeBay();
            if(Route.Num()&&Route.Last().Equals(Home.Entry,2.))Route.Pop();
            if(Route.Num()&&Route.Last().Equals(Home.Parking,2.))Route.Pop();
            if(V::Dist2D(Origin,Home.Parking)<2660.)Route.Reset();
            if(Origin.Y>Slot.Y+1300.||FMath::Abs(Origin.X-Slot.X)>930.)
                Route.Add(Slot+V(0.,1180.,0.));
            Route.Add(Slot);
        }else if(Car&&RouteTarget!=1&&!Car->Berth.Slot.IsNearlyZero()&&Origin.Y<Car->HomeBay().Y+847.&&
                    FMath::Abs(Origin.Y-Car->HomeBay().Y)<1000.&&FMath::Abs(Origin.X-Car->HomeBay().X)<362.){
            // Clear adjacent parked cars before merging into the common exit.
            const V Gate=Car->HomeBay()+V(0.,1040.,0.);
            while(Route.Num()&&Route[0].Y<Gate.Y&&V::Dist2D(Route[0],S->Library->Bays[0].Parking)<1300.)Route.RemoveAt(0);
            Route.Insert(Gate,0);
        }else if(RouteTarget==1&&!Car&&V::Dist2D(Origin,S->Library->Bays[0].Parking)<6610.){
            Route.Reset();Route.Add(S->Library->Bays[0].Entry);
        }
    }
}

bool AFacilityController::ToggleLens(bool Close){
    auto* S=GetWorld()->GetGameState<AFacilityState>();
    if(Lookout>=0){
        if(Lookout>=101&&GetPawn())HiddenActors.Remove(GetPawn());
        if(Optics.IsValid())Optics->Destroy();
        Optics.Reset();Lookout=-1;SetIgnoreMoveInput(false);
        if(GetPawn()){
            SetViewTarget(GetPawn());if(S&&S->InTown())SetControlRotation(BeforeLens);
        }
        return true;
    }
    if(Close||!IsLocalController()||!GetPawn()||!S||!S->InTown()||!S->Vista||S->InCar(PlayerState))return false;
    const int Gallery=TimeGallery::Sample(GetPawn()->GetActorLocation());
    const int J=Gallery>0?100+Gallery:ACityVista::Viewpoint(GetPawn()->GetActorLocation());
    if(J<0)return false;
    const double Angle=TimeGallery::Heading(FMath::Max(1,Gallery));
    const V Center=TimeGallery::Focus(FMath::Max(1,Gallery));
    const V Here=Gallery>0?Center-FRotator(-9.,Angle,0.).Vector()*TimeGallery::Distance:ACityVista::Centre()+FRotator(0,180+90*J,0).Vector()*2118.+V(0,0,167);
    LensOrigin=((Gallery>0?Center:ACityVista::Focus(J))-Here).Rotation();
    BeforeLens=GetControlRotation();
    auto* Cam=GetWorld()->SpawnActor<ACameraActor>(Here,LensOrigin);if(!Cam)return false;
    Cam->GetCameraComponent()->SetFieldOfView(Gallery>0?92.f:(J==0?24.f:38.f));
    Cam->GetCameraComponent()->bConstrainAspectRatio=false;
    if(Gallery>0){
        HiddenActors.AddUnique(GetPawn());
        UPointLightComponent* Fill=NewObject<UPointLightComponent>(Cam);
        Fill->SetupAttachment(Cam->GetRootComponent());
        Fill->SetMobility(EComponentMobility::Movable);
        Fill->SetCastShadows(false);
        Fill->SetRelativeLocation({63.,-46.,68.});
        Fill->SetAttenuationRadius(296.f);
        Fill->SetIntensityUnits(ELightUnits::Candelas);
        Fill->SetIntensity(3.42f);
        Fill->SetLightColor(FLinearColor(1.f,.94f,.83f));
        Fill->RegisterComponent();
    }
    SetControlRotation(LensOrigin);
    SetIgnoreMoveInput(true);SetViewTarget(Cam);
    Optics=Cam;Lookout=J;
    UE_LOG(LogTemp,Display,TEXT("CITY_VISTA optics=%d spot=%s"),J,*Here.ToCompactString());
    return true;
}
