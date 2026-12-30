#include "Facility.h"
#include "Meridian.h"
#include "CityCar.h"
#include "CityVista.h"
#include "Chartroom.h"
#include "TimeGallery.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "CanvasItem.h"
#include "Misc/PackageName.h"
using V=FVector;
namespace {
// Camera extent in centimetres. The eastern and western sea margins are cropped on the large map.
FVector2D PlanUV(V P){return {(P.X+86800.)/179200.,(P.Y+39450.)/100800.};}
FVector2D PlanXY(V P){
    const auto UV=PlanUV(P);return {68.+(UV.X-.0625)*789./.875,126.+UV.Y*451.};
}
}
FVector2D AFacilityController::AtlasPointer()const{
    int X=0,Y=0;GetViewportSize(X,Y);
    float A=0,B=0;
    const float Scale=FMath::Min(X/1440.f,Y/810.f);
    if(Scale<.1f||!GetMousePosition(A,B))return FVector2D(-60,-60);
    return FVector2D((A-X*.5)/Scale+720.,(B-Y*.5)/Scale+405.);
}
int32 AFacilityController::MapChoice(FVector2D P)const{
    auto* S=GetWorld()->GetGameState<AFacilityState>();
    if(!S||!S->Library)return 0;
    if(S->InTown()&&P.X>=1106&&P.X<=1368&&P.Y>=53&&P.Y<=100)return -10;
    if(OrdersOpen&&S->InTown()){
        const auto& Counters=S->Library->Counters;
        if(P.Y>=709&&P.Y<=760){
            if(P.X>=70&&P.X<=293)return -10;
            if(P.X>=570&&P.X<=837)return -14;
            if(P.X>=852&&P.X<=1147)return -13;
            if(P.X>=1160&&P.X<=1370)return -3;
        }
        if(S->Mail.Goal()>=0)return 0;
        if(P.Y>=611&&P.Y<=663){
            if(P.X>=883&&P.X<=1002)return -11;
            if(P.X>=1247&&P.X<=1368)return -12;
        }
        if(P.X>=882&&P.X<=1369&&P.Y>=164&&P.Y<164+PostPage*28){
            const int32 N=(PostCursor/PostPage)*PostPage+FMath::FloorToInt((P.Y-164)/28.);
            return Counters.IsValidIndex(N)?1000+N:0;
        }
        double Best=12.6;int32 Office=0;
        if(P.X>=68&&P.X<=857&&P.Y>=126&&P.Y<=577)
            for(int32 I=0;I<Counters.Num();++I){
                double Gap=FVector2D::Distance(P,PlanXY(Counters[I].Stand));
                if(Gap<Best){Best=Gap;Office=1000+I;}
            }
        return Office;
    }
    if(P.Y>700&&P.Y<764&&P.X>=67&&P.X<=1370){
        if(P.X<=292)return -6;
        if(P.X>=1160)return -3;
        if(P.X>851&&P.X<1147&&HasAuthority())return -2;
        if(P.X>569&&P.X<837&&S->D.Id==1)return -1;
    }
    if(S->InTown()&&S->Vista&&((P.X>444&&P.X<658&&P.Y>53&&P.Y<100)||FVector2D::Distance(P,PlanXY(ACityVista::Centre()))<10.))return -4;
    if(S->InTown()&&((P.X>670&&P.X<872&&P.Y>53&&P.Y<100)||FVector2D::Distance(P,PlanXY(FHarbourWatch::Centre()))<11.))return -5;
    if(S->InTown()&&((P.X>881&&P.X<1097&&P.Y>53&&P.Y<100)||FVector2D::Distance(P,PlanXY(TimeGallery::Center()))<10.))return -7;
    if(S->InTown())for(int Dock=0;Dock<2;++Dock)
        if(FVector2D::Distance(P,PlanXY(FPortLift::Origin(Dock)))<13.)return -8-Dock;
    double Best=16.;int32 Pick=0;
    for(auto& B:S->Library->Bays){
        int J=B.Number-1;float Y=120+(J%23)*24.8f,X=882+(J/23)*251;
        if(P.X>=X-5&&P.X<=X+239&&P.Y>=Y-1&&P.Y<Y+23.6)return B.Number;
        const double Score=FVector2D::Distance(P,PlanXY(B.Entry));
        if(Score<Best){Best=Score;Pick=B.Number;}
    }
    return Pick;
}
int32 AFacilityController::CheckCounterPins(){
    auto* State=GetWorld()->GetGameState<AFacilityState>();
    if(!State||!State->Library||!State->InTown()||!MapOpen||!OrdersOpen||State->Mail.Goal()>=0)return -1;
    int Problems=0;
    const int32 Restore=PostCursor;
    const auto& Offices=State->Library->Counters;
    for(int32 I=0;I<Offices.Num();++I){
        PostCursor=I;
        if(MapChoice(PlanXY(Offices[I].Stand))!=1000+I)++Problems;
        if(MapChoice({991.,178.+(I%PostPage)*28.})!=1000+I)++Problems;
    }
    PostCursor=Restore;
    UE_LOG(LogTemp,Display,TEXT("CITY_POST_UI dots=%d rows=%d faults=%d"),Offices.Num(),Offices.Num(),Problems);
    return Problems;
}
void AFacilityController::MapClick(){ApplyMapClick(AtlasPointer());}
void AFacilityController::ApplyMapClick(FVector2D Position){
    const int Id=MapChoice(Position);
    if(Id==-10){TogglePostDirectory();return;}
    if(Id>=1000){PostSelect(Id-1000);return;}
    if(Id==-11||Id==-12){PostStep(Id==-11?-PostPage:PostPage);return;}
    if(Id==-13){PostAccept();return;}
    if(Id==-14){
        if(auto* State=GetWorld()->GetGameState<AFacilityState>();State&&State->Mail.Goal()>=0){
            if(HasAuthority()||State->Mail.Keeper<0||(PlayerState&&State->Mail.Keeper==PlayerState->GetPlayerId())){
                StreetAction(14);OrdersOpen=MapOpen=false;
            }
        }else PostBack();
        return;
    }
    if(Id>0){Cursor=Id;return;}
    if(Id==-6){if(auto* S=GetWorld()->GetGameState<AFacilityState>())Cursor=S->NextChallenge(Cursor<46?Cursor+1:2);return;}
    if(Id==-1){StreetAction(1,Cursor);MapOpen=false;return;}
    if(Id==-2){ServerStart();return;}
    if(Id==-4){StreetAction(6);MapOpen=false;return;}
    if(Id==-5){StreetAction(7);MapOpen=false;return;}
    if(Id==-7){StreetAction(8);MapOpen=false;return;}
    if(Id==-8||Id==-9){StreetAction(12,-8-Id);MapOpen=false;return;}
    if(Id==-3)MapOpen=false;
}

void AFacilityHUD::DrawTown(AFacilityState* S,AFacilityController* C){
    UFacilityCatalog* Lib=S->Library;auto* PS=C->GetPlayerState<ACoopPlayerState>();
    if(!Lib||!PS||!C->GetPawn()||!Canvas)return;
    float K=FMath::Min(Canvas->SizeX/1440.f,Canvas->SizeY/810.f);
    const float X0=(Canvas->SizeX-1440*K)*.5f,Y0=(Canvas->SizeY-810*K)*.5f;
    const FLinearColor Paper(.96f,.94f,.84f),Ice(.18f,.96f,.87f),Gold(1.f,.65f,.13f),Ink(.006f,.017f,.026f,.925f),Night(.012f,.035f,.049f,.972f),Sage(.52f,.91f,.30f),Dim(.60f,.72f,.74f);
    auto R=[&](float x,float y,float w,float h,FLinearColor Color){DrawRect(Color,X0+x*K,Y0+y*K,w*K,h*K);};
    auto T=[&](FString Text,float x,float y,float Size,FLinearColor Color,float Max=1250,bool Center=false){
        float Width=0,Height=0;GetTextSize(Text,Width,Height,GEngine->GetMediumFont(),1.f);
        float Scale=FMath::Min(Size/FMath::Max(1.f,Height),Max/FMath::Max(1.f,Width));
        DrawText(Text,Color,X0+(x-(Center?.5f:0.f)*Width*Scale)*K,Y0+y*K,GEngine->GetMediumFont(),Scale*K,false);
    };
    auto L=[&](FVector2D A,FVector2D B,FLinearColor Col,float Size=2){
        DrawLine(X0+A.X*K,Y0+A.Y*K,X0+B.X*K,Y0+B.Y*K,Col,K*Size);
    };
    auto Colour=[&](int Index){return Index==1?Paper:Index<=7||Index==29||Index==30?Ice:Index<=31?Gold:Sage;};
    int Complete=0;
    for(const auto& B:Lib->Bays)Complete+=bool(S->Completed&(uint64(1)<<(B.Number-1)));
    auto* Car=S->InCar(PS);V Pos=Car?Car->GetActorLocation():C->GetPawn()->GetActorLocation();
    auto Name=[&](const FFacilityBay& B){return FString::Printf(TEXT("%02d   %s"),B.Number,*B.Title);};
    if(!C->MapOpen&&S->Phase&&!PS->Participates){
        R(25,22,599,100,Ink);R(25,22,5,100,Ice);
        T(S->InTown()?FString(TEXT("На улицах города")):Name(S->Bay()),47,33,33,Paper,556);
        T(C->SeenRobot>0?FString::Printf(TEXT("Наблюдение за TG %02d"),C->SeenRobot):FString(TEXT("Подключение к команде")),47,78,24,Ice,502);
        R(25,129,402,48,Ink);
        T(FString::Printf(TEXT("1–0   Ваш робот   TG %02d"),PS->Preset+1),47,139,24,Gold,356);
        R(268,727,904,58,Ink);
        T(TEXT("Q   Следующий робот"),294,742,25,Gold,272);
        T(S->InTown()?TEXT("F   Вернуться в игру у гаража"):TEXT("Возвращение с командой после выхода из зала"),868,742,24,Paper,551,true);
        if(S->D.Won){
            R(1014,22,400,61,Ink); T(TEXT("Задание выполнено"),1214,38,27,Ice,367,true);
        }
        return;
    }
    const int Target=FMath::Clamp(C->MapOpen?C->Cursor:S->Target,1,46);
    const auto& Goal=Lib->Bays[Target-1];
    const int Parcel=S->Mail.Goal();
    const bool Postal=S->InTown()&&Lib->Counters.IsValidIndex(Parcel);
    const bool Carry=Postal&&S->Mail.Keeper>=0;
    const auto* Desk=Postal?&Lib->Counters[Parcel]:nullptr;
    const bool Faro=S->InTown()&&S->Beacon.Visit&&!Postal;
    const bool Sight=S->InTown()&&S->VisitTower&&!Postal&&S->Vista;
    const bool Gallery=S->InTown()&&S->VisitGallery&&!Postal;
    const bool Quay=S->InTown()&&S->VisitPort>=0&&!Postal;
    static const FCityAddress Piers[]={FPortLift::Address(0),FPortLift::Address(1)};
    const int PierIndex=S->VisitPort==1?1:0;
    const auto& Port=Piers[PierIndex];
    const int Console=FPortLift::Station(Pos);
    const int Slot=S->PortRole(PS->GetPlayerId());
    if(!C->MapOpen&&Slot>=0){
        const int Dock=Slot/2;
        const auto& Crane=S->Lift(Dock);
        const auto Aim=FPortLift::Goal(Dock,Crane.Loaded);
        const auto Gap=Aim-Crane.Crate;
        const bool Done=Crane.Finished();
        const double Now=S->GetServerWorldTimeSeconds();
        const bool Down=Crane.Down>0.;
        const double Progress=Down?Crane.Lowered(Now):Crane.Still>0.?FMath::Clamp((Now-Crane.Still)/FPortLift::Hold,0.,1.):0.;
        const TCHAR* Info=Done?TEXT("Судно загружено   •   +30 жетонов"):!Crane.Together()?
            (Crane.Slide>=0?TEXT("Ждём напарника у бирюзового пульта"):TEXT("Ждём напарника у янтарного пульта")):
            Crane.Collecting(Now)?TEXT("Подхватываем следующий груз"):Down?TEXT("Опускаем контейнер"):Crane.Still>0.?TEXT("Удерживайте метку"):TEXT("Совместите рамки и отпустите клавиши");
        R(27,22,391,62,Ink);R(27,22,5,62,Dock?Ice:Gold);
        T(Piers[Dock].Label,50,35,31,Paper,350);
        R(442,22,558,62,Ink);T(Info,721,36,29,Done||Down?Ice:Paper,511,true);
        if(Progress>0.)R(442,79,558.f*Progress,5,Down?Ice:Gold);
        R(1023,22,389,62,Ink);
        T(FString::Printf(TEXT("Груз   %d / 3"),Crane.Loaded),1042,35,30,Paper,185);
        for(int j=0;j<3;++j){
            R(1232+j*55,43,44,18,j<Crane.Loaded?Ice:j==Crane.Loaded?Gold:FLinearColor(.088f,.195f,.231f));
            if(j==Crane.Loaded)R(1235+j*55,46,38,12,Ink);
        }
        auto Guidance=[&](int Axis,double Delta){
            const bool Me=Slot%2==Axis;
            const bool Taken=Crane.Occupant(Axis)>=0;
            const bool Good=Done||FMath::Abs(Delta)<=FPortLift::Tolerance;
            const auto Col=Axis?Ice:Gold;
            const float X=Axis?937:29;
            R(X,709,473,77,Ink);
            R(X,709,Me?473:5,Me?5:77,Col);
            T(Me?(Axis?TEXT("W   S"):TEXT("A   D")):Taken?TEXT("Пара"):TEXT("Пульт"),X+18,728,33,Me?Col:Paper,96);
            FString Prompt;
            if(!Taken)Prompt=TEXT("Свободен");
            else if(Done)Prompt=TEXT("Готово");
            else if(Good)Prompt=TEXT("В центре");
            else{
                const TCHAR* Direction=Axis?(Delta>0.?TEXT("Вперёд"):TEXT("Назад")):(Delta>0.?TEXT("Влево"):TEXT("Вправо"));
                Prompt=FString::Printf(TEXT("%s   %.1f м"),Direction,FMath::Abs(Delta)*.01);
            }
            T(Prompt,X+143,730,28,Good&&Taken?Sage:Paper,287);
            const float U=X+444;
            R(U-7,739,14,14,!Taken?Dim:Good?Sage:Col);
        };
        Guidance(0,Gap.X);Guidance(1,Gap.Y);
        R(521,719,398,67,Ink);
        T(Done?TEXT("V   Ещё рейс      E   Выйти"):TEXT("E   Отойти от пульта"),720,737,28,Done?Gold:Paper,366,true);
        return;
    }
    const bool HomeSlot=Car&&Target==1&&!Postal&&!Faro&&!Sight&&!Gallery&&!Quay;
    const int32 BerthNumber=HomeSlot?S->Fleet.IndexOfByKey(Car)+1:0;
    const int32 Dial=Car||!S->InTown()||Postal?INDEX_NONE:Meridian::Read(Pos);
    const bool Reading=Dial>0&&!S->Closest(C->GetPawn());
    const bool InPlaza=!Car&&S->InTown()&&!Postal&&V::DistSquared2D(Pos,Meridian::Origin())<FMath::Square(4621.);
    const int32 Exhibit=Car||!S->InTown()?INDEX_NONE:TimeGallery::Sample(Pos);
    const bool InsideGallery=S->InTown()&&!Car&&V::Dist2D(Pos,TimeGallery::Center())<1750.;
    if(!C->MapOpen&&C->Lookout>100&&Lib->Bays.IsValidIndex(C->Lookout-101)){
        const auto& Hall=Lib->Bays[C->Lookout-101];
        const bool Visited=bool(S->Completed&(uint64(1)<<(Hall.Number-1)));
        R(33,31,443,103,Ink);R(33,31,6,103,Visited?Ice:Gold);
        T(Name(Hall),58,44,33,Paper,402);
        T(TimeGallery::Item(Hall.Number),58,88,26,Visited?Ice:Gold,402);
        R(1194,31,212,59,Ink);
        T(Visited?TEXT("Пройдено"):TEXT("Открыто"),1300,46,27,Visited?Ice:Gold,193,true);
        R(184,689,1072,97,Ink);
        T(Hall.Task,720,702,26,Paper,1028,true);
        T(TEXT("Мышь   Осмотреть      Q   Выбрать поездку для всех      E   Отойти от витрины"),720,746,23,Ice,996,true);
        return;
    }
    if(C->Lookout>=0&&!C->MapOpen){
        R(477,32,486,55,Ink);T(ACityVista::Caption(C->Lookout),720,42,32,Paper,469,true);
        R(408,733,624,54,Ink);T(TEXT("Мышь   Осмотреться       E   Вернуться к группе"),720,746,24,Paper,610,true);
        for(int J:{-1,1})for(int U:{-1,1}){
            L({720.+J*387,405.+U*233},{720.+J*323,405.+U*233},Ice,2.8f);
            L({720.+J*387,405.+U*233},{720.+J*387,405.+U*173},Ice,2.8f);
        }
        R(710,404,20,2,Paper);R(719,395,2,20,Paper);return;
    }
    auto PostTitle=[&](){return Desk?FString::Printf(TEXT("P%03d   %s"),Desk->Number,*Desk->Label):FString();};
    if(!RequestedMap){
        RequestedMap=true;
        if(FPackageName::DoesPackageExist(TEXT("/Game/TimeGap/City/Maps/T_Archipelago")))
            AtlasImage=LoadObject<UTexture2D>(nullptr,TEXT("/Game/TimeGap/City/Maps/T_Archipelago.T_Archipelago"));
    }
    if(C->MapOpen){
        int Hover=C->MapChoice(C->AtlasPointer());
        R(36,30,1368,750,Night);
        if(C->OrdersOpen&&S->InTown()&&!Lib->Counters.IsEmpty()){
            const auto& Items=Lib->Counters;
            const int32 Total=Items.Num(),PageSize=C->PostPage;
            const bool Typing=!Postal&&!C->PostDigits.IsEmpty()&&C->GetWorld()->GetTimeSeconds()<=C->PostTypedUntil;
            const int32 From=Postal?S->Mail.Collect:C->PostSender;
            const int32 Focus=Postal?Parcel:FMath::Clamp(C->PostCursor,0,Total-1);
            const bool Picking=!Items.IsValidIndex(From);
            const int32 Dest=Postal?S->Mail.Deliver:Picking?-1:Focus;
            const bool Invalid=(!Postal&&Focus==From)||(Typing&&FCString::Atoi(*C->PostDigits)!=Focus+1);
            auto Label=[&](int Id){return Items.IsValidIndex(Id)?FString::Printf(TEXT("P%03d   %s"),Id+1,*Items[Id].Label):FString(TEXT("Выбор при получении"));};
            auto Button=[&](int Id,float X,float Y,float W,FString Text,bool Enabled=true){
                const bool Hot=Hover==Id&&Enabled;
                R(X,Y,W,47,Hot?Ice:Enabled?FLinearColor(.04f,.20f,.21f):Ink);
                T(Text,X+W*.5f,Y+11,22,Hot?Ink:Enabled?Paper:Dim,W-12,true);
            };
            T(TEXT("Доставка"),72,49,41,Paper,293);
            T(FString::Printf(TEXT("%d адресов    •    Доставлено %d"),Total,S->Mail.Count),73,94,18,Ice,337);
            T(Postal?Carry?TEXT("В пути к получателю"):TEXT("Посылка готова"):Picking?TEXT("1     Выберите место выдачи"):TEXT("2     Выберите получателя"),446,57,31,Ice,634);
            Button(-10,1106,53,262,TEXT("P    Карта залов"));
            R(68,126,789,451,Ink);
            if(AtlasImage)DrawTexture(AtlasImage,X0+68*K,Y0+126*K,789*K,451*K,.0625f,0,.875f,1,FLinearColor(.50f,.56f,.58f,1),BLEND_Opaque);
            const V Start=Postal||Picking?Pos:Items[From].Road;
            const int Cache=2000000+1000*(Postal||Picking?0:From+1)+Focus;
            if(C->RouteTarget!=Cache){
                C->Route=Lib->Route(Start,-1-Focus);C->RouteTarget=Cache;
            }
            double Length=0;
            V Previous=Start;
            for(V Stop:C->Route){
                L(PlanXY(Previous),PlanXY(Stop),Ink,7.f);
                Length+=V::Dist2D(Previous,Stop);Previous=Stop;
            }
            Previous=Start;
            for(V Stop:C->Route){L(PlanXY(Previous),PlanXY(Stop),Gold,3.6f);Previous=Stop;}
            for(int I=0;I<Total;++I){
                auto A=PlanXY(Items[I].Stand);
                const bool Hot=Hover==1000+I;
                const float W=Hot?7.f:3.1f;
                R(A.X-W-1,A.Y-W-1,W*2+2,W*2+2,Ink);
                R(A.X-W,A.Y-W,W*2,W*2,Hot?Gold:Ice);
            }
            auto Pin=[&](int Id,FLinearColor ColourPin){
                if(!Items.IsValidIndex(Id))return;
                auto A=PlanXY(Items[Id].Stand);
                const auto Chosen=PlanXY(Items[Focus].Stand);
                if(Id!=Focus&&FMath::Abs(A.X-Chosen.X)<55&&FMath::Abs(A.Y-Chosen.Y)<31){
                    const auto Base=A;
                    const double Dir=Chosen.Y<170?1.:Chosen.Y>539?-1.:A.Y>=Chosen.Y?1.:-1.;
                    A.Y=Chosen.Y+Dir*41.;
                    L(Base,A,Night,5.f);L(Base,A,ColourPin,2.25f);
                }
                R(A.X-26,A.Y-13,52,26,Night);R(A.X-24,A.Y-11,48,22,ColourPin);
                T(FString::Printf(TEXT("P%03d"),Id+1),A.X,A.Y-10,19,Ink,44,true);
            };
            if(From!=Focus)Pin(From,Ice);
            if(Dest!=Focus)Pin(Dest,Ice);
            Pin(Focus,Gold);
            auto Here=PlanXY(Pos);
            R(Here.X-5,Here.Y-5,10,10,Ink);R(Here.X-3,Here.Y-3,6,6,Paper);
            T(Label(Focus),72,589,31,Gold,620);
            T(FString::Printf(TEXT("%.0f м"),Length/100),786,593,26,Paper,127,true);
            if(Postal){
                T(Carry?S->Mail.Keeper==PS->GetPlayerId()?TEXT("Q    Передайте посылку роботу рядом"):TEXT("Сопровождайте курьера до стойки"):TEXT("E    Заберите посылку у стойки"),73,638,23,Paper,764);
                T(TEXT("Место выдачи"),890,163,22,Dim,465);
                T(Label(From),890,199,26,Paper,466);
                T(TEXT("Получатель"),890,281,22,Dim,465);
                T(Label(Dest),890,317,26,Paper,466);
                T(FString::Printf(TEXT("Передач в пути    %d"),S->Mail.Passed),890,429,25,Ice,460);
                T(TEXT("35 жетонов за доставку"),890,508,22,Paper,468);
                T(TEXT("60 жетонов с передачей напарнику"),890,544,22,Paper,468);
            }else{
                T(Invalid?Typing&&FCString::Atoi(*C->PostDigits)!=Focus+1?FString::Printf(TEXT("Введите номер от 1 до %d"),Total):FString(TEXT("Выберите другой адрес")):
                    Picking?FString(TEXT("Нажмите на стойку или введите её номер")):TEXT("Забрать у стойки    ")+Label(From),73,638,23,Invalid?Gold:Paper,764);
                const int Page=Focus/PageSize;
                T(TEXT("Адрес"),889,125,23,Dim,152);
                T(Typing?FString(TEXT("P"))+C->PostDigits:FString(TEXT("001 — "))+FString::FromInt(Total),987,125,21,Typing?Gold:Dim,194);
                T(TEXT("По прямой"),1294,126,20,Dim,135,true);
                for(int I=Page*PageSize;I<FMath::Min(Total,(Page+1)*PageSize);++I){
                    const float Y=164+28*(I%PageSize);
                    const bool Active=I==Focus;
                    if(Active||Hover==1000+I)R(882,Y,487,27,Active?FLinearColor(.025f,.265f,.265f):FLinearColor(.05f,.147f,.16f));
                    T(FString::Printf(TEXT("P%03d"),I+1),891,Y+2,20,I==From?Ice:Active?Gold:Dim,65);
                    T(Items[I].Label,967,Y+2,20,Active?Paper:I==From?Ice:Dim,266);
                    const double Gap=V::Dist2D(Picking?Pos:Items[From].Stand,Items[I].Stand);
                    T(I==From?FString(TEXT("Выдача")):FString::Printf(TEXT("%.0f м"),Gap/100.),1304,Y+2,19,Active?Paper:I==From?Ice:Dim,113,true);
                }
                if(Total-Page*PageSize<9){
                    R(888,412,478,2,FLinearColor(.08f,.17f,.19f));
                    const FFacilityBay* Neighbour=&Lib->Bays[0];
                    const V AddressPoint=Items[Focus].Stand;
                    for(const auto& BayDesc:Lib->Bays)if(V::DistSquared2D(BayDesc.Entry,AddressPoint)<V::DistSquared2D(Neighbour->Entry,AddressPoint))Neighbour=&BayDesc;
                    T(TEXT("Ближайший зал"),891,435,21,Dim,440);
                    T(Name(*Neighbour),891,475,26,Paper,456);
                    T(FString::Printf(TEXT("От стойки до входа по прямой   %.0f м"),V::Dist2D(Neighbour->Entry,AddressPoint)/100.),891,520,21,Ice,457);
                }
                Button(-11,883,613,119,TEXT("Назад"));
                Button(-12,1247,613,121,TEXT("Далее"));
                T(FString::Printf(TEXT("%d   /   %d"),Page+1,FMath::DivideAndRoundUp(Total,PageSize)),1124,623,22,Paper,189,true);
            }
            R(70,698,1298,2,FLinearColor(.08f,.17f,.19f));
            Button(-10,70,711,223,TEXT("P    Карта залов"));
            T(Postal?TEXT("Общий заказ"):TEXT("Стрелки   •   Колесо"),314,722,20,Dim,240);
            Button(-14,570,711,267,Postal?TEXT("Вернуть заказ"):Typing?TEXT("Стереть номер"):Picking?TEXT("Вернуться"):TEXT("Изменить выдачу"),!Postal||C->HasAuthority()||S->Mail.Keeper<0||S->Mail.Keeper==PS->GetPlayerId());
            Button(-13,852,711,295,Postal?TEXT("G    К маршруту"):Picking?TEXT("G    Выбрать адрес"):TEXT("G    Принять заказ"),!Invalid);
            Button(-3,1160,711,210,TEXT("M    Закрыть"));
            return;
        }
        T(TEXT("Город Time Gap"),72,49,39,Paper,350);
        if(S->InTown()&&S->Vista){
            R(444,53,214,47,Hover==-4?Ice:FLinearColor(.045f,.226f,.242f));
            T(TEXT("O   Башня   105 м"),551,64,22,Hover==-4?Ink:Paper,202,true);
        }
        if(S->InTown()){
            R(670,53,202,47,Hover==-5?Ice:FLinearColor(.045f,.226f,.242f));
            T(TEXT("L   Маяк   29 м"),771,64,22,Hover==-5?Ink:Paper,183,true);
            R(881,53,216,47,Hover==-7?Ice:FLinearColor(.045f,.226f,.242f));
            T(TEXT("I   Галерея"),989,64,23,Hover==-7?Ink:Paper,192,true);
        }
        T(FString::Printf(TEXT("Пройдено   %d / 46"),Complete),73,94,18,Ice,326);
        if(S->InTown()){
            R(1106,53,262,47,Hover==-10?Ice:FLinearColor(.045f,.226f,.242f));
            T(Postal?FString::Printf(TEXT("P    Заказ P%03d"),Parcel+1):FString(TEXT("P    Доставка")),1237,64,23,Hover==-10?Ink:Paper,240,true);
        }
        R(68,126,789,451,Ink);
        if(AtlasImage)DrawTexture(AtlasImage,X0+68*K,Y0+126*K,789*K,451*K,.0625f,0,.875f,1,FLinearColor(.47f,.54f,.57f,1),BLEND_Opaque);
        auto XY=[](V P){return PlanXY(P);};
        for(int j=0;j+1<Lib->Roads.Num();j+=2)L(XY(Lib->Streets[Lib->Roads[j]]),XY(Lib->Streets[Lib->Roads[j+1]]),FLinearColor(.07f,.14f,.17f,.78f),2.55f);
        const int Preview=Postal?-1-Parcel:Hover==-8||Hover==-9?50+(-8-Hover):Hover>0?Hover:Target;
        if(C->RouteTarget!=Preview){C->Route=Lib->Route(Pos,Preview);C->RouteTarget=Preview;}
        if(S->InTown()){
            const auto Q=XY(TimeGallery::Center());
            R(Q.X-10,Q.Y-10,20,20,Hover==-7||Gallery?Gold:Ice);T(TEXT("I"),Q.X,Q.Y-11,21,Ink,18,true);
        }
        V Previous=Pos;
        for(V P:C->Route){L(XY(Previous),XY(P),Ink,6.f);Previous=P;}
        Previous=Pos;
        for(V P:C->Route){L(XY(Previous),XY(P),Gold,3.1f);Previous=P;}
        for(const auto& B:Lib->Bays){
            auto A=XY(B.Entry);if(B.Number==Target)continue;
            if(B.Number==Hover)R(A.X-13,A.Y-12,26,24,Ice);
            R(A.X-10,A.Y-9,20,18,Night);
            T(FString::Printf(TEXT("%02d"),B.Number),A.X,A.Y-9,17,Colour(B.Number),19,true);
        }
        if(S->InTown()&&S->Vista){
            const auto B=XY(ACityVista::Centre());R(B.X-10,B.Y-10,20,20,Hover==-4||Sight?Gold:Ice);
            T(TEXT("O"),B.X,B.Y-10,19,Ink,18,true);
        }
        if(S->InTown()){
            const auto A=XY(FHarbourWatch::Centre());R(A.X-10,A.Y-10,20,20,Hover==-5||Faro?Gold:Ice);
            T(TEXT("L"),A.X,A.Y-10,19,Ink,18,true);
            for(int Dock=0;Dock<2;++Dock){
                const auto H=XY(FPortLift::Origin(Dock));
                const bool Focus=Hover==-8-Dock||(Quay&&Dock==PierIndex);
                R(H.X-13,H.Y-13,26,26,Ink);
                R(H.X-11,H.Y-11,22,22,Focus?Gold:Ice);
                T(Dock?TEXT("X"):TEXT("Z"),H.X,H.Y-11,21,Ink,20,true);
            }
        }
        auto Q=XY(Goal.Entry);R(Q.X-17,Q.Y-14,34,28,Gold);T(FString::Printf(TEXT("%02d"),Target),Q.X,Q.Y-13,24,Ink,30,true);
        for(APlayerState* A:S->PlayerArray)if(A&&A->GetPawn()){
            auto P=XY(A->GetPawn()->GetActorLocation());R(P.X-5,P.Y-5,10,10,A==PS?Paper:Ice);R(P.X-2,P.Y-2,4,4,Ink);
        }
        if(Postal){
            auto Office=XY(Desk->Stand);
            R(Office.X-22,Office.Y-13,44,26,Ice);
            T(FString::Printf(TEXT("P%03d"),Desk->Number),Office.X,Office.Y-10,19,Ink,42,true);
            T(PostTitle(),73,592,32,Gold,751);
            T(Carry?TEXT("Получатель    •    E    Сдать посылку"):TEXT("Пункт выдачи    •    E    Забрать посылку"),74,640,24,Paper,748);
        }else if(Hover==-8||Hover==-9){
            T(Piers[-8-Hover].Label,73,592,32,Gold,751);
            T(TEXT("Вдвоём погрузите на судно три контейнера. Нажмите на метку."),74,640,24,Paper,748);
        }else{
            T(Name(Goal),73,592,32,Colour(Target),751);T(Goal.Task,74,640,24,Paper,748);
        }
        for(const auto& B:Lib->Bays){
            int j=B.Number-1;float Y=120+(j%23)*24.8f,X=882+(j/23)*251;
            bool Current=B.Number==Target,Done=(S->Completed&(uint64(1)<<j))!=0;
            if(B.Number==Hover&&!Current)R(X-5,Y-1,244,24,FLinearColor(.065f,.124f,.148f));
            if(Current)R(X-5,Y-1,244,24,FLinearColor(.024f,.254f,.25f));
            if(Done)R(X-4,Y+3,3,17,Ice);
            T(Name(B),X+4,Y,19.8f,Current?Paper:Done?Ice:Dim,231);
        }
        R(70,699,1295,2,FLinearColor(.06f,.16f,.18f));
        const TCHAR* Journal[]={TEXT("Тренировка"),TEXT("Новая команда"),TEXT("Прогресс загружен"),
            TEXT("Сохранено у хоста"),TEXT("Резервная копия"),TEXT("Защита сохранения"),TEXT("Повтор при победе")};
        T(Journal[FMath::Clamp(S->JournalState,0,6)],308,723,20,S->JournalState>=4?Gold:Dim,244);
        auto Action=[&](int KeyId,float Start,float Width,const FString& Label,bool On){
            const bool Focus=Hover==KeyId&&On;
            R(Start,710,Width,48,Focus?Ice:On?FLinearColor(.03f,.17f,.18f):Ink);
            T(Label,Start+Width*.5f,722,21,Focus?Ink:On?Paper:Dim,Width-15,true);
        };
        Action(-6,70,221,Complete==46?TEXT("U    Атриум"):TEXT("U    Следующий"),true);
        Action(-1,570,265,S->Phase?TEXT("G    Проложить путь"):TEXT("G    Выбрать поездку"),S->D.Id==1);
        Action(-2,852,294,C->HasAuthority()?TEXT("Enter    Запуск зала"):TEXT("Запуск у хоста"),C->HasAuthority());
        Action(-3,1161,207,TEXT("M    Закрыть"),true);
        return;
    }
    R(28,23,496,104,Ink);R(28,23,5,104,Colour(Target));
    T(Postal?PostTitle():Quay?Port.Label:Gallery?FString(TEXT("Галерея профессий")):Faro?FString(TEXT("Маяк   •   Западный мыс")):Sight?FString(TEXT("Обзорная башня   •   105 м")):Name(Goal),52,34,31,Paper,452);
    double Distance=0;V Prev=Pos;
    for(V Q:C->Route){Distance+=V::Dist2D(Prev,Q);Prev=Q;}
    T(FString::Printf(TEXT("%.0f м     •     %d / 46 пройдено     •     %d жет."),Distance/100,Complete,S->Earnings),52,80,22,Ice,445);
    if(!Postal&&S->Mail.ReceiptEnd>S->GetServerWorldTimeSeconds()&&Lib->Counters.IsValidIndex(S->Mail.LastOffice)){
        const double Remaining=S->Mail.ReceiptEnd-S->GetServerWorldTimeSeconds();
        R(28,132,496,58,Ink);R(28,187,496*FMath::Clamp(Remaining*.25,0.,1.),3,Ice);
        T(FString::Printf(TEXT("P%03d    Посылка доставлена    +%d жет."),S->Mail.LastOffice+1,S->Mail.LastReward),46,145,24,Ice,459);
    }else if(InPlaza){
        R(28,132,496,46,Ink);
        if(Reading){
            const bool Passed=(S->Completed&(uint64(1)<<(Dial-1)))!=0;
            const bool Current=Dial==S->TownTarget();
            T(Name(Lib->Bays[Dial-1])+(Passed?TEXT("    •    Пройдено"):Current?TEXT("    •    В пути"):TEXT("    •    Открыто")),46,143,22,Passed?Ice:Current?Gold:Paper,460);
        }else T(Complete==46?TEXT("Все 46 огней зажжены   •   Город пройден"):TEXT("Площадь Времени   •   Номера у монумента"),46,142,22,Complete==46?Ice:Paper,462);
    }else if(InsideGallery&&!Postal){
        R(28,132,496,46,Ink);
        if(Exhibit>=1){
            const bool Earned=bool(S->Completed&(uint64(1)<<(Exhibit-1)));
            T(Name(Lib->Bays[Exhibit-1])+(Earned?TEXT("    •    Пройдено"):TEXT("    •    Открыто")),46,143,22,Earned?Ice:Gold,460);
        }else T(TEXT("46 экспонатов   •   Подойдите к витрине"),46,143,22,Gold,460);
    }else if(Postal){
        R(28,132,496,42,Ink);
        T(!Carry?TEXT("Заберите посылку у подсвеченной стойки"):Car?TEXT("Посылка в багажнике   •   Следуйте к стойке"):S->Mail.Keeper==PS->GetPlayerId()?TEXT("Несите посылку  •  Q   Передать напарнику"):TEXT("Проводите курьера до получателя"),46,142,20,Gold,460);
        if(!Car&&V::Dist(Desk->Stand,Pos)<4950){
            const V Tip=Desk->Counter+V(0,0,322);
            V Marker=Project(Tip);
            if(Marker.Z>0){
                auto P=FVector2D((Marker.X-X0)/K,(Marker.Y-Y0)/K);
                if(P.X>84&&P.X<1356&&P.Y>180&&P.Y<610){
                    R(P.X-53,P.Y-34,106,43,Ink);
                    T(FString::Printf(TEXT("P%03d"),Desk->Number),P.X,P.Y-28,27,Ice,99,true);
                    for(int Sgn:{-1,1})L(P+FVector2D(14*Sgn,14),P+FVector2D(0,26),Gold,4);
                }
            }
        }
    }else if(Quay){
        const auto& Gantry=S->Lift(PierIndex);
        R(28,132,496,45,Ink);
        T(FString::Printf(TEXT("Пульты   %d / 2     •     Контейнеры   %d / 3"),int(Gantry.Slide>=0)+int(Gantry.Reach>=0),Gantry.Loaded),47,141,23,Gantry.Finished()?Ice:Gold,445);
    }else if(Faro||V::Dist2D(FHarbourWatch::Centre(),Pos)<3877.){
        const auto& F=S->Beacon;
        R(28,132,496,51,Ink);
        const bool Paired=F.Sync>0.,Timed=F.Close>0.;
        const FString Marker=F.Ready()?TEXT("Маяк горит"):FHarbourWatch::Compass(F.Bearing());
        const auto Left=Timed?FString::Printf(TEXT("    %d с"),int(FMath::CeilToInt(FMath::Max(0.,F.Close-S->GetServerWorldTimeSeconds())))):FString();
        T(FString::Printf(TEXT("%s    %d / 4    •    %s    %s%s"),*Marker,F.Step,
            F.Lower>=0?TEXT("✓ Низ"):TEXT("Низ"),F.Upper>=0?TEXT("✓ Верх"):TEXT("Верх"),*Left),47,143,22,F.Ready()||Paired?Ice:Gold,452);
        if(Paired)R(29,177,494*FMath::Clamp(1.-(F.Sync-S->GetServerWorldTimeSeconds())/1.323,0.,1.),4,Ice);
    }else if(auto* Local=C->GetPlayerState<ACoopPlayerState>();Local&&Local->Merit){
        R(28,132,328,42,Ink);T(TEXT("★   Звезда из мастерской 27"),46,142,20,Gold,293);
    }
    R(1142,23,270,103,Ink);
    T(Car?FString::Printf(TEXT("%02d км/ч     %d / 4"),FMath::RoundToInt32(FMath::Abs(Car->Motion.Speed)*.036),Car->Count()):TEXT("Пешком"),1163,35,28,Gold,231);
    T(Car?TEXT("M   Карта    C   Камера"):TEXT("M   Карта города"),1164,78,22,Paper,229);
    if(Faro&&!Car&&V::Dist2D(Pos,FHarbourWatch::Centre())<2485.){
        const auto& Pilot=S->Beacon;
        if(!Pilot.Ready()&&Pos.Z<169.){
            const V Gate=FHarbourWatch::Centre()+V(-1028.,318.,182.);
            const auto Tip=Project(Gate);
            if(Tip.Z>0&&V::Dist2D(Gate,Pos)<1557){
                const float U=(Tip.X-X0)/K,V1=(Tip.Y-Y0)/K;
                if(U>265&&U<1300&&V1>189&&V1<591){
                    R(U-78,V1-53,156,33,Ink);T(TEXT("Галерея   ↑"),U,V1-49,21,Ice,138,true);
                }
            }
        }
    }
    const bool Rear=Car&&Car->ParkingActive&&Car->ParkingView&&Car->SeatIndex(PS)==0;
    if(Rear){
        constexpr float X=548.f,Y=25.f,W=376.f,H=158.625f;
        R(X-5,Y-5,W+10,H+10,Night);
        DrawTexture(Car->ParkingView,X0+X*K,Y0+Y*K,W*K,H*K,1.f,0.f,-1.f,1.f,FLinearColor::White,BLEND_Opaque);
        using P2=FVector2D;
        auto Track=[&](double Depth,double Side){
            auto P=Car->ParkingGuide(Depth,Side);return P2(X+W*P.X,Y+H*P.Y);
        };
        auto Guide=[&](P2 A,P2 B,FLinearColor Tint){
            auto Inside=[&](P2 P){return P.X>=X+3&&P.X<=X+W-3&&P.Y>=Y+3&&P.Y<=Y+H-3;};
            if(Inside(A)&&Inside(B)){L(A,B,Ink,4.25f);L(A,B,Tint,2.15f);}
        };
        const FLinearColor Red(.96f,.071f,.024f);
        for(int Side:{-1,1}){
            for(int D=30;D<=548;D+=7)
                Guide(Track(D,Side*99.),Track(D+7,Side*99.),D<145?Red:D<290?Gold:Ice);
            for(int D:{145,290,462})Guide(Track(D,Side*99.),Track(D,Side*65.),D<=145?Red:D<=290?Gold:Ice);
        }
        const float Space=Car->RearGapCm;
        R(X+6,Y+6,32,29,Ink);T(TEXT("R"),X+22,Y+8,24,Paper,28,true);
        if(Car->Motion.CrewBrake){
            R(X+78,Y+H-34,220,30,Ink);
            T(TEXT("Напарник   •   тормоз"),X+188,Y+H-32,21,Paper,209,true);
        }
        if(Space<599.f){
            R(X+W-110,Y+6,104,29,Ink);
            T(FString::Printf(TEXT("%.2f м"),Space*.01f),X+W-58,Y+8,22,Space<145?Red:Space<290?Gold:Ice,97,true);
        }
    }
    if(C->Route.Num()){
        FVector V1=C->Route.Last();
        for(auto& W:C->Route)if(V::Dist2D(W,Pos)>(Car?690.:180.)){V1=W;break;}
        float View=C->PlayerCameraManager?C->PlayerCameraManager->GetCameraRotation().Yaw:C->GetControlRotation().Yaw;
        double Y=FMath::DegreesToRadians(FRotator::NormalizeAxis((V1-Pos).Rotation().Yaw-View));
        const float CompassX=Rear?995.f:720.f;
        FVector2D M(CompassX,69),Ax(FMath::Sin(Y),-FMath::Cos(Y)),Right(-Ax.Y,Ax.X);
        R(CompassX-44,25,88,87,Ink);L(M-Ax*22,M+Ax*22,Gold,6);
        for(float s:{-1.f,1.f})L(M+Ax*22,M+Right*17*s,Gold,6);
    }
    // Near-field navigator, oriented to the active view in the car or on foot.
    if(PS->Participates){
        using P2=FVector2D;
        constexpr double Half=109.;
        const P2 Centre(148,534);
        const double Bearing=C->PlayerCameraManager?C->PlayerCameraManager->GetCameraRotation().Yaw:C->GetControlRotation().Yaw;
        const FRotator Spin(0,Bearing,0);
        const double Units=Car?Half/(5790.+FMath::Abs(Car->Motion.Speed)*2.17):Half/3350.;
        auto Pin=[&](V World){
            auto D=Spin.UnrotateVector(World-Pos);
            return P2(D.Y,-D.X)*Units;
        };
        auto Segment=[&](P2 A,P2 B,FLinearColor Col,double W){
            const P2 Step=B-A;
            double Cut=0.,End=1.;
            auto Clip=[&](double Start,double Change){
                if(FMath::Abs(Change)<1.e-5)return FMath::Abs(Start)<Half;
                const double Lo=(-Half-Start)/Change,Hi=(Half-Start)/Change;
                Cut=FMath::Max(Cut,FMath::Min(Lo,Hi));End=FMath::Min(End,FMath::Max(Lo,Hi));
                return End>Cut;
            };
            if(Clip(A.X,Step.X)&&Clip(A.Y,Step.Y))L(Centre+A+Step*Cut,Centre+A+Step*End,Col,W);
        };
        auto On=[](P2 Point,double Space){return FMath::Max(FMath::Abs(Point.X),FMath::Abs(Point.Y))<109.-Space;};
        R(28,414,240,240,Ink);
        if(AtlasImage){
            auto Coordinates=[&](P2 Point){
                return PlanUV(Pos+Spin.RotateVector(V(-Point.Y/Units,Point.X/Units,0)));
            };
            auto Pixel=[&](P2 Point){return P2(X0,Y0)+(Point+Centre)*K;};
            TArray<FCanvasUVTri> Tiles;
            const P2 A(-Half,-Half),B(Half,-Half),D(Half,Half),E(-Half,Half);
            for(int i=0;i<2;i++){
                FCanvasUVTri Tile;
                auto P=i?D:B,Q=i?E:D;
                Tile.V0_Pos=Pixel(A);Tile.V1_Pos=Pixel(P);Tile.V2_Pos=Pixel(Q);
                Tile.V0_UV=Coordinates(A);Tile.V1_UV=Coordinates(P);Tile.V2_UV=Coordinates(Q);
                Tile.V0_Color=Tile.V1_Color=Tile.V2_Color=FLinearColor(.376f,.397f,.41f,.96f);
                Tiles.Add(Tile);
            }
            Canvas->K2_DrawTriangle(AtlasImage,Tiles);
        }
        const FLinearColor Asphalt(.09f,.20f,.246f),Mark(.21f,.341f,.375f);
        for(int k=0;k+1<Lib->Roads.Num();k+=2){
            auto A=Pin(Lib->Streets[Lib->Roads[k]]),B=Pin(Lib->Streets[Lib->Roads[k+1]]);
            Segment(A,B,Asphalt,Car?10:17);Segment(A,B,Mark,1.17);
        }
        V Here=Pos;const V Stop=Postal?Desk->Road:Quay?Port.Road:Faro?FHarbourWatch::Road():Sight?ACityVista::Park():Gallery?TimeGallery::Road():HomeSlot?Car->HomeBay():Goal.Parking;
        bool Walking=!Car&&V::Dist2D(Stop,Pos)<998;
        for(const auto& Q:C->Route){
            Segment(Pin(Here),Pin(Q),Walking?Ice:Gold,Walking?3.15:4.31);
            if(V::Dist2D(Q,Stop)<57.)Walking=true;
            Here=Q;
        }
        for(const auto& B:Lib->Bays){
            auto Q=Pin(B.Entry);if(!On(Q,13.))continue;
            const bool Focus=B.Number==Target&&!Postal&&!Sight&&!Faro&&!Gallery&&!Quay;
            auto Z=Centre+Q;R(Z.X-12,Z.Y-10,24,20,Focus?Gold:Night);
            T(FString::Printf(TEXT("%02d"),B.Number),Z.X,Z.Y-10,19,Focus?Ink:Colour(B.Number),22,true);
        }
        for(int Dock=0;Dock<2;++Dock)if(On(Pin(FPortLift::Origin(Dock)),12.)){
            const auto M=Centre+Pin(FPortLift::Origin(Dock));
            R(M.X-11,M.Y-11,22,22,Quay&&PierIndex==Dock?Gold:Ice);
            T(Dock?TEXT("X"):TEXT("Z"),M.X,M.Y-11,21,Ink,19,true);
        }
        if(On(Pin(TimeGallery::Center()),12.)){
            auto Q=Centre+Pin(TimeGallery::Center());
            R(Q.X-11,Q.Y-11,22,22,Gallery?Gold:Ice);T(TEXT("I"),Q.X,Q.Y-10,21,Ink,20,true);
        }
        if(On(Pin(FHarbourWatch::Centre()),12.)){
            auto Q=Centre+Pin(FHarbourWatch::Centre());
            R(Q.X-11,Q.Y-11,22,22,Faro?Gold:Ice);T(TEXT("L"),Q.X,Q.Y-10,21,Ink,20,true);
        }
        if(Faro&&V::Dist2D(Pos,FHarbourWatch::Centre())<7320.){
            for(int i=0;i<8;++i){
                const auto P=Pin(FHarbourWatch::Pad(i));
                if(!On(P,8.))continue;
                const auto A=Centre+P;
                R(A.X-4,A.Y-4,8,8,S->Beacon.Ready()?Ice:i%4==S->Beacon.Bearing()?Gold:Dim);
            }
        }
        if(S->Vista&&On(Pin(ACityVista::Origin()),12.)){
            auto Q=Centre+Pin(ACityVista::Origin());
            R(Q.X-11,Q.Y-11,22,22,Sight?Gold:Ice);T(TEXT("O"),Q.X,Q.Y-10,21,Ink,20,true);
        }
        if(Postal&&On(Pin(Desk->Stand),12.)){
            auto Q=Centre+Pin(Desk->Stand);
            R(Q.X-10,Q.Y-10,20,20,Ice);T(TEXT("P"),Q.X,Q.Y-9,18,Ink,18,true);
        }
        if(On(Pin(Stop),7.)&&Car){
            const P2 H=Centre+Pin(Stop);
            R(H.X-6,H.Y-6,12,12,Gold);R(H.X-3,H.Y-3,6,6,Night);
        }
        for(ACityCar* Other:S->Fleet)if(IsValid(Other)&&Other!=Car){
            auto Dot=Pin(Other->GetActorLocation());
            if(!On(Dot,8))continue;
            auto Z=Centre+Dot;R(Z.X-4,Z.Y-4,8,8,Dim);R(Z.X-2,Z.Y-2,4,4,Night);
        }
        for(auto& Mate:S->PlayerArray)if(Mate&&Mate!=PS&&Mate->GetPawn()){
            ACityCar* Taxi=S->InCar(Mate);
            P2 Dot=Pin(Taxi?Taxi->GetActorLocation():Mate->GetPawn()->GetActorLocation());
            if(!On(Dot,8)||Dot.Size()<11)continue;
            auto Z=Centre+Dot;R(Z.X-5,Z.Y-5,10,10,Ink);R(Z.X-3,Z.Y-3,6,6,Ice);
        }
        const double Yaw=FMath::DegreesToRadians((Car?Car->GetActorRotation():C->GetPawn()->GetActorRotation()).Yaw-Bearing);
        const P2 F(FMath::Sin(Yaw),-FMath::Cos(Yaw)),Side(-F.Y,F.X);
        for(double Sign:{-1.,1.}){
            L(Centre+F*10,Centre-F*6+Side*8*Sign,Ink,7);
            L(Centre+F*10,Centre-F*6+Side*8*Sign,Paper,4);
            L(Centre-F*6+Side*8*Sign,Centre-F*3,Paper,3);
        }
        if(Car&&C->Route.Num()>0){
            V A0=Pos;
            double Length=0;FString Move;bool OnFoot=false;
            for(int j=0;j<C->Route.Num();j++){
                V B=C->Route[j];double Len=V::Dist2D(A0,B);
                if(Len<360)continue;
                Length+=Len;
                if(V::Dist2D(B,Stop)<90.||j+1==C->Route.Num()){
                    Move=TEXT("Стоянка");break;
                }
                const V After=C->Route[j+1];
                const double Angle=FRotator::NormalizeAxis((After-B).Rotation().Yaw-(B-A0).Rotation().Yaw);
                if(FMath::Abs(Angle)>22.&&V::Dist2D(After,B)>170){
                    Move=FMath::Abs(Angle)>143.?TEXT("Разворот"):Angle>0?TEXT("Направо"):TEXT("Налево");break;
                }
                A0=B;
            }
            if(V::Dist2D(Stop,Pos)<950.){Move=TEXT("Парковка");OnFoot=true;}
            if(HomeSlot&&V::Dist2D(Stop,Pos)<2720.){
                Move=FString::Printf(TEXT("Гараж %02d"),BerthNumber);
                Length=V::Dist2D(Stop,Pos);
            }
            if(Move.Len()>0){
                R(28,366,240,44,Ink);
                T(OnFoot?Move:FString::Printf(TEXT("%s    %.0f м"),*Move,Length*.01),148,376,23,OnFoot?Ice:Gold,219,true);
            }
        }
    }
    FString Hint;bool Driver=Car&&Car->SeatIndex(PS)==0;
    const auto* Walker=Cast<ACoopCharacter>(C->GetPawn());
    FStreetRest Seat;
    if(!PS->Participates)Hint=TEXT("Наблюдение   •   Возврат с группой через Home");
    else if(Car){
        Hint=Driver?TEXT("W S   Ход и реверс      A D   Руль      Пробел   Тормоз      E   Выйти"):TEXT("Пассажир      E   Выйти на остановке      M   Выбрать маршрут");
        if(Faro&&V::Dist2D(Pos,FHarbourWatch::Road())<1421.)Hint=TEXT("Маяк   •   Остановитесь у разметки и выйдите через E");
        else if(Sight&&V::Dist2D(Pos,ACityVista::Park())<986.)Hint=TEXT("Остановитесь   •   E   Выйти и пройти к лифту по стрелкам");
        else if(Gallery&&V::Dist2D(Pos,TimeGallery::Road())<1109.)Hint=TEXT("Галерея   •   E   Выйти и пройти по ступеням под белые арки");
        else if(Quay&&V::Dist2D(Pos,Port.Road)<1540.)Hint=TEXT("Причал   •   E   Выйти и пройти к крану по цветной дорожке");
        else if(!Faro&&!Sight&&!Gallery&&!Quay&&V::Dist2D(Pos,Postal?Desk->Road:Goal.Parking)<930)Hint=TEXT("Стоянка   •   Остановитесь, выйдите через E и подойдите к номеру");
        if(HomeSlot&&V::Dist2D(Car->HomeBay(),Pos)<2200.)
            Hint=FString::Printf(TEXT("Гараж %02d    •    Выровняйте ровер под захватом и остановитесь"),BerthNumber);
        if(Car->Lifting())Hint=Car->Berth.Raised?TEXT("Захват снимает крышу     •     Ровер на тормозе"):TEXT("Установка крыши     •     Ровер на тормозе");
        else if(Driver&&Car->AtLift()&&FMath::Abs(Car->RoadSpeed())<1.f)
            Hint=Car->Berth.Raised?TEXT("W S   Ход    A D   Руль     V   Вернуть крышу      E   Выйти"):TEXT("W S   Ход    A D   Руль     V   Снять крышу      E   Выйти");
    }else if(Walker&&Walker->AtBench()){
        Hint=TEXT("Скамья     V   Помахать      Мышь   Осмотреться      B   Встать");
    }else if(Console>=0){
        if(S->Lift(Console/2).Occupant(Console%2)>=0)Hint=TEXT("Пульт занят   •   Выберите второй пульт");
        else if(S->Mail.Keeper==PS->GetPlayerId())Hint=TEXT("Передайте посылку напарнику или доставьте её по адресу");
        else if(Walker&&Walker->bIsCrouched)Hint=TEXT("Встаньте, чтобы управлять краном");
        else Hint=Console%2?TEXT("E   Пульт глубины     W S   Вперёд и назад"):TEXT("E   Пульт каретки     A D   Влево и вправо");
    }else if(S->Mail.Keeper!=PS->GetPlayerId()&&S->BenchNear(Pos,Seat)){
        Hint=TEXT("B   Сесть на скамью     •     Два места рядом");
    }else if(Reading){
        Hint=FString::Printf(TEXT("%02d     E   Показать на карте      Q   Проложить маршрут для команды"),Dial);
    }else if(Chartroom::Close(Pos)){
        Hint=TEXT("E    Выбрать путь на макете");
    }else if(Exhibit>0){
        Hint=TEXT("E    Осмотреть экспонат       Q    Выбрать поездку для команды");
    }else if(InsideGallery){
        Hint=TEXT("Бирюзовые кольца отмечают пройденные залы");
    }else if(S->Vista&&!(Hint=S->Vista->Guide(Pos)).IsEmpty()){
    }else if(S->Closest(C->GetPawn())){
        Hint=TEXT("E   Сесть в машину");
    }else if(!(Hint=S->Beacon.Guide(Pos,S->GetServerWorldTimeSeconds())).IsEmpty()){
    }else{
        for(auto& B:Lib->Bays)if(B.Number>1){
            double Dist=V::Dist(Pos,B.Entry);
            if(Dist<350){Hint=FString(C->HasAuthority()?TEXT("E   Войти    "):TEXT("E   Позвать команду    "))+Name(B);break;}
        }
    }
    if(Hint.IsEmpty()){
        const int Office=S->CounterNear(Pos,249);
        if(Office>=0){
            if(Postal&&Parcel!=Office)Hint=(Carry?FString(TEXT("Получатель у стойки")):FString(TEXT("Место выдачи")))+FString::Printf(TEXT("   •   P%03d"),Parcel+1);
            else if(!Carry)Hint=FString::Printf(TEXT("E   Принять посылку   •   P%03d"),Office+1);
            else if(Office==Parcel)Hint=S->Mail.Keeper==PS->GetPlayerId()?TEXT("E   Передать получателю"):TEXT("Здесь получатель   •   Позовите курьера");
            else Hint=FString::Printf(TEXT("Ваша стойка   •   P%03d"),Desk->Number);
        }
    }
    if(Hint.IsEmpty()){
        if(auto* Nearest=S->Closest(C->GetPawn(),12000)){
            double Angle=FRotator::NormalizeAxis((Nearest->GetActorLocation()-Pos).Rotation().Yaw-C->GetControlRotation().Yaw);
            const TCHAR* Dir=FMath::Abs(Angle)>118?TEXT("позади"):FMath::Abs(Angle)<35?TEXT("впереди"):Angle<0?TEXT("слева"):TEXT("справа");
            Hint=FString::Printf(TEXT("Машина %s    %.0f м      H   Вызвать к стоянке"),Dir,V::Dist2D(Pos,Nearest->GetActorLocation())/100.);
        }else Hint=TEXT("H   Вызвать машину      M   Выбрать адрес");
    }
    R(279,672,882,57,Ink);T(Hint,720,685,26,Paper,846,true);
    if(C->EffectsMuted)T(TEXT("N   Включить эффекты"),1221,156,19,Paper,258,true);
    R(91,741,1258,45,Ink);
    const bool FreeHands=!Car&&PS->Participates&&S->Mail.Keeper!=PS->GetPlayerId();
    T(FString::Printf(TEXT("M   Маршрут     E   Действие     %sP   %s     N   Эффекты     Home   Атриум     Backspace   Меню"),FreeHands?TEXT("V   Помахать     "):TEXT(""),Car||(Walker&&Walker->AtBench())||(Postal&&Carry&&S->Mail.Keeper!=PS->GetPlayerId()&&!C->HasAuthority())?TEXT("Доставка"):Postal?TEXT("Вернуть заказ"):TEXT("Ближайшая посылка")),720,751,21,Paper,1200,true);
    if(S->Mail.Count>0){
        R(1142,131,270,42,Ink);T(FString::Printf(TEXT("Доставок    %d"),S->Mail.Count),1163,141,20,Ice,227);
    }
}
