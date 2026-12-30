#pragma once
#include "Facility.h"

// Read-only projection of the replicated state, expressed in the units used by the current job.
struct FRoomReadout {
    FString Line;
    float Fill=-1.f;
    void Step(const TCHAR* Label,int32 Value,int32 Limit,const FString& Extra=FString()){
        Line=FString::Printf(TEXT("%s    %d из %d"),Label,Value,Limit);
        if(!Extra.IsEmpty())Line+=TEXT("     •     ")+Extra;
        Fill=FMath::Clamp(float(Value)/FMath::Max(1,Limit),0.f,1.f);
    }
    FRoomReadout(const AFacilityState& State,const ACoopPlayerState& Player){
        const auto& D=State.D;
        const int32 UID=Player.GetPlayerId(),N=D.Score,S=D.Stage,B=D.Stock,K=D.Item;
        const auto& M=D.Marks;
        auto Hands=[&]()->FString{return D.Owner==UID?TEXT("Груз у вас"):TEXT("Груз у напарника");};
        auto Sum=[&](int From,int Count){
            int Total=0;
            for(int j=From;j<From+Count;++j)Total+=M[j]?1:0;
            return Total;
        };
        auto Unit=[](int Value,const TCHAR* Word){return FString::Printf(TEXT("%d %s"),Value,Word);};
        if(!State.Phase){
            Line=FString::Printf(TEXT("Готовы    %d из %d     •     Ваш робот   TG %02d"),State.ReadyCount,State.PlayerCount,Player.Preset+1);
            Fill=float(State.ReadyCount)/FMath::Max(1,State.PlayerCount);
            return;
        }
        auto Cell=[&]()->FString{
            if(S==0)return TEXT("Возьмите ячейку");
            if(S>=2)return TEXT("В гнезде");
            if(D.Third==UID)return TEXT("E   Принять у напарника");
            if(State.Carrier.Get()==&Player)return D.Third>=0?TEXT("Ждём напарника   •   Q отмена"):TEXT("Q   Передать рядом с напарником");
            return TEXT("У напарника");
        };
        switch(D.Id){
        case 2:Step(TEXT("Метки"),S,4,S==0?TEXT("Первый участок шагом"):TEXT("Бег с поворотами"));break;
        case 3:Step(TEXT("Приземления"),S,3);break;
        case 4:Step(TEXT("Тоннель"),D.Won?3:S,3,S==2?TEXT("Выпрямитесь за створом"):TEXT("Высота прохода   142 см"));break;
        case 5:Step(TEXT("Ячейка"),S,2,Cell());break;
        case 6:case 7:
            if(D.Id==7&&S<2)Step(TEXT("Питание шлюза"),S,2,Cell());
            else if(S==3)Step(TEXT("Панели"),2,2,TEXT("Шлюз открыт"));
            else {
                Line=FString::Printf(TEXT("A    %s       B    %s       Удержание   2 с"),State.PanelAActive?TEXT("контакт"):TEXT("ждёт"),State.PanelBActive?TEXT("контакт"):TEXT("ждёт"));
                Fill=(int(State.PanelAActive)+int(State.PanelBActive))*.5f;
            }
            break;
        case 8:Step(TEXT("Испытания"),N,2,M[1]?TEXT("Колба разбита"):TEXT("Колба цела"));break;
        case 9:Step(TEXT("Ручки"),S,2,S==2?TEXT("Держите балку ровно"):TEXT("По роботу с каждой стороны"));break;
        case 10:Step(TEXT("Створы"),N,3,D.Speed>0?TEXT("Тяга включена"):TEXT("Тормоз"));break;
        case 11:Step(TEXT("Экипаж"),S,3,S<1?TEXT("Найдите якорь"):S<2?TEXT("Подайте луч"):S<3?TEXT("Займите руль"):TEXT("Ведите к кольцу"));break;
        case 12:Step(TEXT("Ремонт"),S,3,B>0?FString::Printf(TEXT("Нужен блок    %d"),B):FString(TEXT("Начните со сканера")));break;
        case 13:Step(TEXT("Комбинация"),B,3,!S?TEXT("Откройте экран A"):D.Owner==UID?TEXT("Вы передаёте код"):TEXT("Вы вводите код в B"));break;
        case 14:Step(TEXT("Связь"),D.Won?3:S,3,S==0?TEXT("Проверка рядом"):S==1?TEXT("Проверка за стеной"):TEXT("Местный звук"));break;
        case 15:Line=D.Until>0?TEXT("Свет включён"):TEXT("Подайте сигнал у входа");break;
        case 16:Step(TEXT("Ветви"),Sum(0,2),2,TEXT("Бонус за работу в паре    25 жетонов"));break;
        case 17:
            if(S==2){Line=TEXT("Восстановление заряда");Fill=FMath::Clamp(float(1.-(D.Next-State.GetServerWorldTimeSeconds())/1.58),0.f,1.f);break;}
            Line=!S||D.Won?TEXT("Экипаж на ногах"):D.Owner==UID?TEXT("Вы ждёте помощи"):TEXT("Поднимите напарника");break;
        case 18:Line=!S?TEXT("Подхват по согласию"):D.Owner==UID?TEXT("Q    Освободиться"):TEXT("Несите к кольцу");break;
        case 19:Line=FString::Printf(TEXT("Слева   %d кг      Справа   %d кг      Лимит   12 кг"),N,B);Fill=FMath::Min(N+B,12)/12.f;break;
        case 20:Step(TEXT("Связанные узлы"),S,3);break;
        case 21:Step(TEXT("Разобранные секции"),N,5,N==5?TEXT("Идите за арку"):TEXT("Импульс по кристаллу"));break;
        case 22:Step(TEXT("Квота"),N,3,D.Holders.Contains(UID)?TEXT("Заказ у вас"):N==3?TEXT("К шлюзу"):TEXT("Погрузка"));break;
        case 23:Step(TEXT("Тайники"),N,3,FString::Printf(TEXT("Рекорд   %d     •     За прирост   +%d"),State.BestCargo,FMath::Max(0,N-State.BestCargo)*45));break;
        case 24:Step(TEXT("Пройденные ворота"),S,3);break;
        case 25:Step(TEXT("Дом"),Sum(0,2),2,FString::Printf(TEXT("В общем фонде    %d"),B));break;
        case 26:Line=FString::Printf(TEXT("Продано   %d     •     Баланс   %d     •     Бур   %d ур."),N,B,D.Tool+1);break;
        case 27:Step(TEXT("Доставлено"),N,2,D.Holders.Contains(UID)?TEXT("На приёмку"):TEXT("Взять заказ"));break;
        case 28:Step(TEXT("Модули"),S,2,D.Holders.Contains(UID)?TEXT("E у верстака   •   Q вернуть"):S==2?TEXT("E проверить   •   Q снять"):TEXT("Принесите модуль"));break;
        case 29:Line=D.Holders.Contains(UID)?TEXT("Мяч в руках   •   Q подача    E на трамплине"):TEXT("Свободная игра     •     Жесты, трамплин и мячи");break;
        case 30:Step(TEXT("Блоки в проёмах"),N,2);break;
        case 31:
            if(S)Line=D.Won?TEXT("Башня в колпаке"):D.Tool?TEXT("Два привода   •   быстрый подъём"):TEXT("Колпак растёт");
            else if(D.Partner==UID)Line=TEXT("Верхний привод готов   •   ждём напарника");
            else if(K>=0)Line=D.Owner==UID?TEXT("К основанию крана   •   Q положить обратно"):TEXT("Напарник с колпаком   •   помогите с галереи");
            else Line=TEXT("Колпак на столе   •   верхний привод ускоряет подъём");
            break;
        case 32:Step(TEXT("Сдано пыли"),N,16,FString::Printf(TEXT("Мешок    %d из %d"),B,4+4*D.Tool));break;
        case 33:Step(TEXT("Обработано лотков"),N,24,FString::Printf(TEXT("Кожура    %d    •    %s"),B,D.Tool?TEXT("Автомат"):D.Pickups.IsEmpty()?TEXT("Ручная чистка"):TEXT("Q отменить")));break;
        case 34:Step(TEXT("Снято слоёв"),S,6);break;
        case 35:
            if(N==6)Step(TEXT("Собрано секций"),S,6,D.Won?TEXT("Маяк зажжён"):TEXT("Удерживайте E у основания"));
            else Step(TEXT("Разложено деталей"),N,6,D.Holders.Contains(UID)?TEXT("Сверьте лоток   •   Q вернуть"):TEXT("Сверьте цвет лотка"));break;
        case 36:Step(TEXT("Собрано срезов"),FMath::Min(8,N),8,B?TEXT("Капсула у вас"):TEXT("Найдите капсулу"));break;
        case 37:Step(TEXT("Участки"),N,42,FString::Printf(TEXT("Слева   %d      Справа   %d"),int(M[86]),int(M[87])));break;
        case 38:Step(TEXT("Переработано"),N,10,D.Holders.Contains(UID)?TEXT("Отнесите в свой лоток"):TEXT("Сбор пылесосом"));break;
        case 39:{
            const bool Load=D.Holders.Contains(UID);
            const TCHAR* Message=D.Won?TEXT("Аметист найден"):S==2?TEXT("E у анализатора"):S==1?TEXT("Сито отделяет грунт"):Load?TEXT("Везите пробу к ситу   •   Q вернуть"):TEXT("Лопата   •   удерживайте E");
            Line=FString::Printf(TEXT("Проверено   %d из 6     •     %s"),FMath::Min(6,N+int(D.Won)),Message);break;
        }
        case 40:if(!S)Step(TEXT("Согласие"),D.Consents,FMath::Max(2,State.ParticipantCount),M[32+UID%32]?TEXT("Q отозвать выбор"):TEXT("Особый режим   •   E у пульта"));else Step(TEXT("Чистые участки"),N,12);break;
        case 41:{
            const int Held=D.Holders.IndexOfByKey(UID);
            Step(TEXT("Порядок"),N,6,Held>=0?FString(Held==4?TEXT("Стол   •   Q вернуть"):TEXT("Кресло   •   Q вернуть")):
                FString::Printf(TEXT("Пятна   %d из 4     Мебель   %d из 2"),Sum(0,4),Sum(4,2)));
            break;
        }
        case 42:Step(TEXT("Чистые участки"),N,24,FString::Printf(TEXT("Пена   %d     •     %s"),Sum(0,24)-N,M[32+FMath::Max(UID,0)%32]?TEXT("Веер"):TEXT("Точка")));break;
        case 43:if(!S)Step(TEXT("Чистые секции"),Sum(8,3),3);else if(S<3)Step(TEXT("Лом"),B,4,S==2?TEXT("Запустите пресс"):TEXT("Сбор магнитом"));else Line=D.Won?FString(TEXT("Привод установлен")):D.Owner==UID?FString(TEXT("Привод у вас   •   Q передача")):Hands();break;
        case 44:{
            FString Status=S>=5?FString(TEXT("Конвейер")):B?Unit(B,TEXT("кг")):FString(TEXT("Ручная обработка"));
            if(D.Owner==UID)Status+=TEXT("    Q передача");
            Step(TEXT("Отправлено"),N,3,Status);break;
        }
        case 45:Step(TEXT("Вымыты окна"),N,12,FString::Printf(TEXT("Ярус   %d из 4    %s"),S,M[20]?TEXT("Внизу ждут"):!D.Pickups.IsEmpty()?TEXT("Щётка на стекле"):TEXT("")));break;
        case 46:Step(TEXT("Улов, кг"),B,6,TEXT("Цель команды   5–6 кг"));break;
        default:Line=FString::Printf(TEXT("Команда   %d из 4"),State.PlayerCount);break;
        }
        if(D.Won&&D.Id!=1)Fill=1.f;
    }
};
