#include "Facility.h"
#include "Pier.h"
#include "RoomView.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Animation/AnimationAsset.h"
#include "Net/UnrealNetwork.h"

AArcBody::AArcBody(){
    Body=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Load"));
    SetRootComponent(Body);Body->SetMobility(EComponentMobility::Movable);
    // A challenge owns at most two live bodies. At a cross-island transition the client
    // camera can still point at the previous address when the server opens their channels.
    // The pair belongs to the whole crew for the lifetime of this round, even while held.
    bReplicates=true;bAlwaysRelevant=true;
    SetReplicateMovement(true);SetNetUpdateFrequency(35);
}
void AArcBody::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps)const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);DOREPLIFETIME(AArcBody,Style);
}
void AArcBody::ApplyStyle(){
    Body->SetSimulatePhysics(false);
    static const TCHAR* Names[]={TEXT("MassCase"),TEXT("Fragile"),TEXT("Beach0"),TEXT("Beach1"),TEXT("Puzzle0"),TEXT("Puzzle1")};
    if(Style<0||Style>=UE_ARRAY_COUNT(Names))return;
    FString Path=FString::Printf(TEXT("/Game/TimeGap/City/Models/SM_%s.SM_%s"),Names[Style],Names[Style]);
    Body->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,*Path));
    if(!Body->GetStaticMesh()){UE_LOG(LogTemp,Error,TEXT("CITY_INTERACT_MISSING %s"),*Path);return;}
    Body->SetCollisionProfileName("PhysicsActor");
    Body->SetWorldScale3D(FVector(1));
    Body->SetUseCCD(true);
    Body->SetSimulatePhysics(true); Body->SetLinearDamping(.45f);
    Body->SetMassOverrideInKg(NAME_None,Style==0?38.f:Style==1?1.6f:Style==5?36.f:9.f,true);
}
void AArcBody::Drop(FVector Impulse){
    SetActorHiddenInGame(false);SetActorEnableCollision(true);Body->SetSimulatePhysics(true);Body->SetPhysicsLinearVelocity(Impulse);Thrown=true;Peak=0;ForceNetUpdate();
}
TArray<FPoint46> AFacilityState::Points()const{
    TArray<FPoint46> Out;
    const int Id=D.Id;const double L=Bay().Size.X*100;
    auto Add=[&](int Key,double X,double Y,FString Label,FString Prop="Stations/SyncConsole",double Z=94,bool Active=true,float Range=215){
        Out.Add({FVector(X,Y,Z),Label,Prop,Range,Active,Key});
    };
    
    if(Id==2)for(int i=0;i<4;i++)Add(i,780+i*755,i==0?0:i%2?440:-440,TEXT(""),"Gate",92,i==D.Stage);
    if(Id==3)for(int i=0;i<3;i++)Add(i,1030+650*i,0,TEXT(""),"Landing",92,D.Stage==i);
    if(Id==4)Add(0,1490,0,TEXT(""),"Landing",90,false);
    if(Id==5||Id==7){
        Add(0,710,-225,TEXT("Взять ядро"),"Stations/CellPedestal",96,D.Stage==0);
        Add(1,Id==5?1680:1790,235,TEXT("Установить ядро"),"Stations/EnergyCellReceiver",96,D.Stage==1);
        if(D.Stage==1&&D.Third>=0&&Carrier&&Carrier->GetPawn()){
            auto A=Bay().Local(Carrier->GetPawn()->GetActorLocation());
            Add(5,A.X,A.Y,TEXT("Принять ячейку у напарника"),"Flux",A.Z,true,230);
        }
    }
    if(D.MailOrDrive()&&D.Third>=0&&Carrier&&Carrier->GetPawn()){
        auto A=Bay().Local(Carrier->GetPawn()->GetActorLocation());
        Add(15,A.X,A.Y,Id==43?TEXT("Принять привод"):TEXT("Принять посылку"),"Parcel",A.Z,true,230);
    }
    if(Id==6||Id==7){
        bool On=(Id==6?D.Stage==0:D.Stage==2);
        for(int i=0;i<2;i++)Add(2+i,L-1020,i?375:-375,i?TEXT("Удерживать B"):TEXT("Удерживать A"),"Stations/SyncConsole",108,On);
        Add(4,L-215,0,TEXT("Выйти"),"Stations/ExitTerminal",106,D.Stage==3);
    }
    auto Pad=[&](int k,double x,double y,FString name,bool active=true,FString prop="Stations/SyncConsole"){Add(k,x,y,name,prop,98,active);};
    auto Cargo=[&](int k,double x,double y,FString name,bool active=true,FString prop="Cargo/CargoCrateLow"){if(active)Add(k,x,y,name,prop,65);};
    auto Exit=[&](bool ok){Pad(20,L-300,0,TEXT("Эвакуация"),ok,"Stations/ExitTerminal");};
    auto Field=[&](int count,int cols,double start,double dx,double dy,FString name,FString prop,int layers=1){
        for(int i=0;i<count;i++)if(D.Marks[i]<layers)
            Add(i,start+dx*(i/cols),dy*((i%cols)-(cols-1)*.5),name,prop,62,true,213);
    };
    switch(Id){
    case 8:case 29:case 30:
        for(int i=0;i<FMath::Min(Bodies.Num(),2);i++)if(IsValid(Bodies[i])&&D.Marks.IsValidIndex(i)
                &&Bodies[i]->Style==(Id==30?4:Id==29?2:0)+i&&!D.Marks[i]&&D.Item!=i
                &&(Id!=29||(D.Holders.IsValidIndex(i)&&D.Holders[i]<0))){
            FVector P=Bay().Local(Bodies[i]->Body->Bounds.Origin);
            P.Z=FMath::Max(P.Z,25.);
            Add(i,P.X,P.Y,Id==30?TEXT("Толкнуть блок"):Id==29?TEXT("Взять мяч   •   Q подача"):i&&Id==8?TEXT("Бросить лёгкий предмет"):TEXT("Поднять груз   •   Q бросить"),"Body",P.Z,true,306);
        }
        if(Id==8)Pad(2,1740,-450,TEXT("Сдать балласт"),D.Item==0,"Cargo/CargoPallet");
        if(Id==29){Add(2,1691,-425,TEXT("Показать жест"),"Play",138);Pad(3,2050,350,TEXT("Отскочить"),true,"Jump");}
        break;
    case 9:
        for(int i=0;i<2;i++)Add(i,D.Rig.X,D.Rig.Y+(i?215:-215),TEXT("Взяться за ручку"),"Handle",101);
        Pad(2,L-500,0,TEXT("Опора"),false,"Cargo/CargoPallet");break;
    case 10:
        for(int i=0;i<3;i++)Add(i,D.Rig.X-145.,D.Rig.Y+(i-1)*244.,i==0?TEXT("Руль   •   стрелки влево и вправо"):i==1?TEXT("Тяга   •   повтор для отключения"):TEXT("Тормоз"),"Stations/SyncConsole",114,true,238);
        break;
    case 11:
        Pad(0,2850,-570,TEXT("Разведать опору"),D.Stage==0,"Stations/CellPedestal");
        Pad(1,1260,510,D.Stage>1?TEXT("Подзарядить луч"):TEXT("Включить тяговый луч"),D.Stage>=1&&!D.Tool);
        Pad(2,D.Rig.X-145.,0,TEXT("Вести транспорт   •   W — ход"),D.Stage==2);
        Add(3,D.Rig.X-108.,D.Tool?89.:157.,D.Tool?TEXT("Подпитать луч с борта"):TEXT("Занять пульт на борту"),
            "Handle",D.Rig.Z+131.,D.Stage>=2&&(D.Tool||D.Speed<1.f),192.);
        break;
    case 12:
        Add(0,890,-493,D.Item>=0?TEXT("Вставить сменный блок"):TEXT("Проверить станцию"),"Service",128,D.Stage!=1,246);
        for(int i=0;i<3;++i)Add(i+1,855+390*i,501,FString::Printf(TEXT("Забрать блок %d"),i+1),"Part",115,D.Stage==1,227);
        break;
    case 13:
        Pad(0,890,-510,TEXT("Прочесть код"),D.Stage==0,"Laboratory/EquipmentRack");
        for(int i=0;i<3;i++)Pad(i+1,855+390*i,501,FString::Printf(TEXT("%d    %s"),i+1,i==0?TEXT("Треугольник"):i==1?TEXT("Круг"):TEXT("Квадрат")),D.Stage>0,"Service/ServiceCabinet");
        break;
    case 14:Pad(0,1170,-380,TEXT("Проверить ближнюю связь"),D.Stage==0);Pad(1,1170,380,TEXT("Проверить рацию за стеной"),D.Stage==1);break;
    case 15:Pad(0,L-320,0,TEXT("Подтвердить сигнал"),D.Until>0,"Stations/ExitTerminal");break;
    case 16:for(int i=0;i<2;i++)Add(i,3670,i?820:-820,TEXT("Активировать ветвь"),"Plunger",309.,!D.Marks[i]);break;
    case 17:Pad(0,1100,0,TEXT("Войти в сон"),D.Owner<0,"Jump");
        if(D.Owner>=0)Add(1,D.Rig.X,D.Rig.Y,TEXT("Перезапустить друга"),"Handle",D.Rig.Z,D.Stage==1);break;
    case 18:Pad(0,860,0,TEXT("Согласиться на подхват   •   Q выход"),D.Owner<0,"Jump");
        if(D.Owner>=0)Add(1,D.Rig.X,D.Rig.Y,D.Partner<0?TEXT("Подхватить друга"):TEXT("Подтолкнуть к цели"),"Handle",97,true,285);
        Pad(2,L-510,0,TEXT("Приём"),false,"Landing");break;
    case 19:
        for(int i=0;i<3;i++)Cargo(i,840,414*(i-1),FString::Printf(TEXT("Забрать груз %d кг"),i==2?14:6),!D.Marks[i]&&D.Holders.IsValidIndex(i)&&D.Holders[i]<0);
        for(int i=0;i<2;i++)Pad(3+i,1816,i?351:-351,TEXT("Погрузить или снять верхний ящик"),true,"Cargo/CargoPallet");
        Pad(5,2540,0,TEXT("Проверить вес и отправить"));break;
    case 20:for(int i=0;i<3;i++)Pad(i,661+i*555,(i-1)*230,i<D.Stage?TEXT("Разомкнуть звено"):TEXT("Восстановить звено"),true,"Service/ServiceCabinet");break;
    case 21:for(int i=0;i<5;i++)Cargo(i,1432,300*(i-2),TEXT("Послать импульс"),!D.Marks[i],"Shard");Exit(D.Score==5);break;
    case 22:case 23:
        for(int i=0;i<3;i++)Cargo(i,870+i*(Id==22?560:1280),i%2?635:-635,Id==22?TEXT("Взять посылку"):TEXT("Забрать контейнер   •   +45 жет.   −3 с"),D.Holders.IsValidIndex(i)&&D.Holders[i]<0&&!D.Marks[i]);
        if(Id==22)Pad(3,2820,0,TEXT("Сдать посылку"),D.Holders.ContainsByPredicate([](int32 A){return A>=0;}),"Stations/EnergyCellReceiver");
        if(Id==23)Pad(21,1676,-881,TEXT("Ранняя эвакуация"),D.Score>=1,"Stations/ExitTerminal");
        Exit(D.Score>=(Id==22?3:1));break;
    case 24:for(int i=0;i<3;i++)for(int j=0;j<2;j++)Pad(2*i+j,1500+i*2030,j?576:-576,TEXT("Подтвердить проход"),i==D.Stage,"Beacon");break;
    case 25:Add(0,981,-390,TEXT("Улучшить резак"),"MillTop",134,!D.Marks[0]);Add(1,1441,390,TEXT("Подняться и закрепить светильник"),"StarLamp",116,!D.Marks[1]&&D.Stage==0);break;
    case 26:Add(0,848,-373,TEXT("Бурить"),"Auger",147,D.Item<0);Add(1,1651,465,TEXT("Продать"),"Pan",124,D.Item>0);Add(2,2490,-250,TEXT("Улучшить бур"),"MillTop",142,D.Stock>=2&&D.Tool==0&&D.Item<0);break;
    case 27:
        for(int i=0;i<2;i++)Cargo(i,800,i?373:-373,TEXT("Взять заказ"),!D.Marks[i]&&D.Holders.IsValidIndex(i)&&D.Holders[i]<0);
        Add(2,1827,0,TEXT("Доставить"),"Parcel",126,D.Holders.ContainsByPredicate([](int32 User){return User>=0;}));
        for(int i=0;i<3;i++)Add(3+i,875+i*399,730,FString::Printf(TEXT("Метка %d"),i+1),"Insignia",136);break;
    case 28:{
        int Occupied=D.Stage;
        for(int i=0;i<3;++i)if(D.Holders.IsValidIndex(i)&&D.Holders[i]>=0)++Occupied;
        for(int i=0;i<3;++i)Add(i,763,(i-1)*395,i==0?TEXT("Взять линзу"):i==1?TEXT("Взять ротор"):TEXT("Взять импульс"),"Node",151,
            !D.Marks[i]&&Occupied<2&&D.Holders.IsValidIndex(i)&&D.Holders[i]<0);
        Add(3,1564,0,D.Stage==2?TEXT("Применить пару"):TEXT("Установить модуль"),"PortalKey",143);
        break;
    }
    case 31:
        Add(0,745,-287,TEXT("Подобрать колпак"),"Beanie",139,D.Item<0&&D.Stage==0);
        Pad(1,1492,257,TEXT("Надеть колпак"),D.Item==0,"Laboratory/EquipmentRack");
        Add(2,1510,-582,TEXT("Ускорить подъём для напарника"),"Windlass",401,D.Stage==0);
        break;
    case 32:
        Field(16,4,990,830,543,TEXT("Смести пыль"),"Dust");
        Add(20,766,1166,TEXT("Сдать мешок"),"LunaHaul",132,D.Stock>0);
        Add(21,1287,1270,TEXT("Улучшить щётку"),"MoonBroom",126,D.Score>=4&&!D.Tool);break;
    case 33:
        for(int j=0;j<24;j++)if(!D.Tool&&!D.Marks[j])Add(j,865+311*(j/4),310*((j%4)-1.5),TEXT("Очистить лоток"),"Tray0",112,true,187);
        Add(30,1220,-789,TEXT("Сдать кожуру"),"RibbonPeel",124,D.Stock>0);
        Add(31,1969,-789,TEXT("Включить автомат"),"Tumble",121,D.Score>=6&&!D.Tool&&!D.Stock&&D.Pickups.IsEmpty());break;
    case 34:Add(0,1450,0,TEXT("Снять оболочку"),"Pearl",145,true,548-31*D.Stage);break;
    case 35:case 38:
        for(int i=0;i<(Id==35?6:10);i++)Cargo(i,815+i/2*490,i%2?500:-500,Id==35?(i%2?TEXT("Взять деталь с янтарной подставки"):TEXT("Взять деталь с бирюзовой подставки")):(i%2?TEXT("Собрать банку"):TEXT("Собрать бутылку")),D.Holders.IsValidIndex(i)&&D.Holders[i]<0&&!D.Marks[i],"Part");
        for(int i=0;i<2;i++)Add(12+i,L-807,i?470:-470,i?TEXT("Янтарный лоток"):TEXT("Бирюзовый лоток"),"Sorter",148,D.Holders.ContainsByPredicate([](int32 A){return A>=0;}));
        if(Id==35)Add(14,2402,0,FString::Printf(TEXT("Установить секцию %d"),D.Stage+1),"Lighthouse",133,D.Score==6&&D.Stage<6);break;
    case 36:
        for(int j=0;j<24;j++){
            int X=945+(j/4)*955;double Y=657.*(j%4-1.5);
            if(D.Marks[j]<2)Add(j,X,Y,D.Marks[j]?TEXT("Собрать срез"):TEXT("Скосить участок"),"Grass",63,true,291);
            else if(!D.Stock&&D.Seed%24==j)Add(30,X,Y,TEXT("Забрать капсулу"),"Cache",53,true,221);
        }
        break;
    case 37:
        for(int j=0;j<2;j++)if((j?D.Partner:D.Owner)<0)Add(j,750,j?572:-572,TEXT("Занять косилку"),"PushMower",101,true,283);
        break;
    case 39:
        Field(6,2,896,698,610,TEXT("Копать и грузить пробу"),"Ore",2);
        Add(10,3262,0,TEXT("Разгрузить тележку"),"Wheelbarrow",135,D.Item>=0&&!D.Stock,286);
        Add(11,4004,0,TEXT("Проверить минералы"),"Sieve",144,D.Stock>0&&D.Stage==2);break;
    case 40:
        if(!D.Stage)Add(20,772,0,TEXT("Согласен на тайный саботаж"),"OptIn",121);
        else Field(12,3,1063,401,429,TEXT("Убрать следы"),"Boots");break;
    case 41:Field(4,2,828,371,337,TEXT("Убрать следы"),"Boots");
        for(int i=0;i<2;i++){
            Add(4+i,672,i?544:-544,i?TEXT("Перенести кресло"):TEXT("Перенести стол"),"Furniture",112,!D.Marks[4+i]&&D.Holders[4+i]<0);
            Pad(6+i,1620,i?486:-486,i?TEXT("Поставить кресло"):TEXT("Поставить стол"),D.Item>=0&&!D.Marks[4+i],"Trace");}break;
    case 42:for(int i=0;i<24;i++)if(D.Marks[i]<2)Add(i,i<12?790+(i/4)*185:1980,(i%4-1.5)*190,D.Marks[i]?TEXT("Смыть пену   •   Q ширина"):TEXT("Нанести пену   •   Q ширина"),"Wash",i<12?21:76+(i-12)/4*113,true,329);break;
    case 43:
        if(!D.Stage)for(int J=0;J<3;++J)if(!D.Marks[8+J])Add(8+J,1302,(J-1)*216.,TEXT("Смыть налёт"),"Tram",152,true,252);
        if(D.Stage==3)Add(0,1302,0,TEXT("Установить новый привод"),"Tram",111);
        if(D.Stage==1)Field(4,2,1819,454,1032,TEXT("Собрать лом"),"Scrap");
        Add(6,2881,0,TEXT("Переработать"),"Refiner",136,D.Stage==2);break;
    case 44:for(int i=0;i<7;i++){
        const TCHAR* Names[]={TEXT("Взять посылку"),TEXT("Взвесить"),TEXT("До 5 кг"),TEXT("От 5 кг"),TEXT("Упаковать"),TEXT("Доставить"),TEXT("Включить ленту")};
        int Step=i<3?i:i-1;Add(i,750+Step*720,i==2?-436:i==3?436:0,Names[i],"Depot",151,Step==D.Stage);
    }break;
    case 45:
        if(D.Speed==0){
            if(D.Stage>0)Add(14,1001,-374,TEXT("Вызвать кабину на площадку"),"Lift",117,true,184);
            Add(0,1474,-329,D.Stage==4?TEXT("Вернуться на ярус ниже"):TEXT("Подняться на ярус   •   Q спуск"),"Lift",D.Rig.Z+117,true,237);
            for(int i=0;i<12;i++)if(D.Stage==i/3+1&&!D.Marks[1+i])
                Add(1+i,1641,(i%3-1)*181,TEXT("Протереть стекло"),"Window",144+(i/3+1)*360,true,248);
        }
        break;
    case 46:
        Add(0,Tide::RodX,Tide::RodY,TEXT("Забросить луч"),"Rod",111,D.Owner<0&&GetServerWorldTimeSeconds()>=D.Next,190.f);
        Add(1,Tide::NetX,Tide::NetY,TEXT("Подхватить сачком"),"Net",113,D.Owner>=0&&D.Stage==2,185.f);
        break;
    }
    return Out;
}
void AFacilityState::Render(){
    if(!HasAuthority()){
        // Mirror the server's collision filters for predicted movement around carried objects and partners.
        AActor* Partner=nullptr;
        if(((D.Id==18&&D.Partner>=0)||(D.Id==25&&D.Stage>0))&&D.Owner>=0&&!D.Won)
            for(APlayerState* PS:PlayerArray)if(PS&&PS->GetPlayerId()==D.Owner)Partner=PS->GetPawn();
        AActor* Load=nullptr;
        if(D.Id==8&&Bodies.IsValidIndex(D.Item)&&IsValid(Bodies[D.Item]))Load=Bodies[D.Item];
        if(D.Id==29)for(int i=0;i<Bodies.Num();++i)if(IsValid(Bodies[i])&&D.Holders.IsValidIndex(i)){
            const bool Free=D.Holders[i]<0;
            if(Bodies[i]->GetActorEnableCollision()!=Free)Bodies[i]->SetActorEnableCollision(Free);
            if(Bodies[i]->IsHidden()==Free)Bodies[i]->SetActorHiddenInGame(!Free);
        }
        auto Mirror=[](TWeakObjectPtr<AActor>& Before,AActor* Held){
            if(Before.Get()==Held)return;
            if(Before.IsValid())Before->SetActorEnableCollision(true);
            if(Held)Held->SetActorEnableCollision(false);
            Before=Held;
        };
        Mirror(HeldPassenger,Partner);Mirror(HeldBody,Load);
    }
    int Hash=D.Epoch*50000+D.Stage*10+D.Won+PanelAActive*2+PanelBActive*4;
    uint32 Extra=FCrc::MemCrc32(D.Marks.GetData(),D.Marks.Num());
    Extra=FCrc::MemCrc32(D.Holders.GetData(),D.Holders.Num()*sizeof(int32),Extra);
    Extra=HashCombine(Extra,GetTypeHash(D.Expired));
    // A delayed effect can arrive after its mark. Reconcile the fixtures on that frame as well.
    for(const FWashStroke& Event:D.Streams)if(Event.Complete()){
        Extra=HashCombine(Extra,GetTypeHash(Event.User));
        Extra=HashCombine(Extra,GetTypeHash(Event.End));
    }
    for(const FMaterialPickup& Event:D.Pickups)if(Event.AtSlot(24)){
        Extra=HashCombine(Extra,GetTypeHash(Event.User));
        Extra=HashCombine(Extra,GetTypeHash(Event.Key));
        Extra=HashCombine(Extra,GetTypeHash(Event.End));
    }
    if(D.Id==11)Extra=HashCombine(Extra,GetTypeHash(D.Until>GetServerWorldTimeSeconds()));
    if(D.Id==45)Extra=HashCombine(Extra,GetTypeHash(D.Speed!=0));
    if(D.Id==46)Extra=HashCombine(Extra,GetTypeHash(D.Next>GetServerWorldTimeSeconds()));
    if(D.Id==43&&D.Stage==1)Extra=HashCombine(Extra,GetTypeHash(D.Next>GetServerWorldTimeSeconds()));
    if(D.Id==26)Extra=HashCombine(Extra,GetTypeHash(D.DoorTime>0&&GetServerWorldTimeSeconds()<D.DoorTime+.888));
    if(D.Id==27)if(auto* Desk=Cast<AFacilityController>(GetWorld()->GetFirstPlayerController()))Extra=HashCombine(Extra,GetTypeHash(Desk->PrivateNote));
    if(D.Id==13)if(auto* PC=Cast<AFacilityController>(GetWorld()->GetFirstPlayerController()))Extra=HashCombine(Extra,GetTypeHash(PC->GlyphOrder));
    if(D.Id==5||D.Id==7||D.Id>=19)for(const auto& PS:PlayerArray)if(PS)Extra=HashCombine(Extra,PointerHash(PS->GetPawn()));
    Extra=HashCombine(Extra,GetTypeHash(D.Item*16384+D.Score*193+D.Seed));
    Extra=HashCombine(Extra,GetTypeHash(D.Owner));
    Extra=HashCombine(Extra,GetTypeHash(Carrier?Carrier->GetPlayerId():-1));
    Extra=HashCombine(Extra,GetTypeHash(D.Partner));
    Extra=HashCombine(Extra,GetTypeHash(D.Third));
    Extra=HashCombine(Extra,GetTypeHash(D.Tool+D.Stock*16+D.Consents*4096));
    auto Pos=((D.Id>=9&&D.Id<=11)||D.Id==18||D.Id==37)?FVector::ZeroVector:D.Rig;
    Extra=HashCombine(Extra,GetTypeHash(FIntVector(FMath::RoundToInt(Pos.X/15),FMath::RoundToInt(Pos.Y/15),FMath::RoundToInt(Pos.Z/15))));
    if(D.Id==37){
        // Preserve both operators and moving parts for a whole run. Swaths use visibility changes in AnimateProps.
        Extra=HashCombine(GetTypeHash(D.Owner),GetTypeHash(D.Partner));
        Extra=HashCombine(Extra,GetTypeHash(int(D.Marks[86]==21)+2*int(D.Marks[87]==21)));
        for(const auto& PS:PlayerArray)if(const auto* AgentState=Cast<ACoopPlayerState>(PS.Get()))
            Extra=HashCombine(Extra,GetTypeHash(AgentState->Preset*2+int(AgentState->CityHelmet)));
    }
    Hash=int(HashCombine(Hash,Extra));
    if(Hash==RenderSign)return;
    RenderSign=Hash;
    for(USceneComponent* C:Props)if(IsValid(C))C->DestroyComponent();
    Mowers[0]=Mowers[1]=nullptr;Props.Reset();Rotors.Reset();FixedHolds.Reset();Implements.Reset();Shutters.Reset();Chassis=LightBeam=HandClock=DispatchBox=nullptr;TideDisplay=FTideDisplay();Terminals.Release();PortParts=FPortDisplay();Fixtures.Reset();RunningWheels.Reset();
    Nozzles.Reset();Inflight.Reset();Turf.Reset();
    for(int i=0;i<2;i++){Tyres[i].Reset();Brushes[i].Reset();RollDistance[i]=RollAngle[i]=0.;}
    for(auto& Gear:DeckGear)Gear=nullptr;
    for(int32 j=0;j<6;++j)if(D.Id!=39||D.Marks[j]>=2)
        PlotFloor[j]->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    if(D.Id!=45&&D.Id!=10&&D.Id!=11){LiftDeck->SetHiddenInGame(true);LiftDeck->SetCollisionEnabled(ECollisionEnabled::NoCollision);}
    if(D.Id<=7){FRoomView(*this).Campus();return;}
    if(D.Id<=12){FRoomView(*this).Physics();return;}
    if(D.Id<=18){FRoomView(*this).Support();return;}
    if(D.Id<=24){FRoomView(*this).Contracts();return;}
    if(D.Id<=31){FRoomView(*this).Workshop();return;}
    if(!D.Pickups.IsEmpty()&&D.Id!=42&&D.Id!=45)FRoomView(*this).Collection();
    if(D.Id<=35){FRoomView(*this).Botanic();return;}
    if(D.Id<=40){FRoomView(*this).Nature();return;}
    if(D.Id<=44){FRoomView(*this).Restoration();return;}
    FRoomView(*this).Harbour();
}
