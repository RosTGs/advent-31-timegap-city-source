#pragma once
#include "Facility.h"

namespace TimeGallery {
    constexpr int RouteID=49;
    inline FVector Center(){return {-28295.126,-21860.468,0.};}
    inline FVector Road(){return {-28462.,-17071.,0.};}
    inline FCityAddress Address(){
        FCityAddress Place;
        Place.Stop=323;Place.Other=252;Place.Road=Road();Place.Number=RouteID;
        Place.Trail={{-28462.,-17936.,0.},{-28375.,-18854.,0.},{-28295.,-19754.,55.},{-28295.,-20285.,55.},{-28295.,-20625.,55.}};
        return Place;
    }
    inline double Heading(int Number){return 104.+180.*((Number-1)/23)+6.9*((Number-1)%23);}
    inline FVector Direction(double A){return FRotator(0.,A,0.).Vector();}
    inline FVector At(double A,double R,double H){return Center()+Direction(A)*R+FVector(0.,0.,H);}
    inline FVector Case(int Number){return At(Heading(Number),1492.2,55.1);}
    inline const TCHAR* Item(int Number){
        static const TCHAR* const Names[]={
            TEXT("Пилот ровера"),
            TEXT("Маячки слалома"),
            TEXT("Барьер с траекторией прыжка"),
            TEXT("Станция низкого прохода"),
            TEXT("Энергетическая ячейка"),
            TEXT("Панель удержания"),
            TEXT("Транспортный модуль"),
            TEXT("Хрупкая сфера"),
            TEXT("Блок бочек"),
            TEXT("Колесо ровера"),
            TEXT("Излучатель тягового луча"),
            TEXT("Верстак механика"),
            TEXT("Клавиша секретного кода"),
            TEXT("Рация"),
            TEXT("Датчик голоса"),
            TEXT("Часы на развилке"),
            TEXT("Комплект перезапуска"),
            TEXT("Знак согласия"),
            TEXT("Ящик противовеса"),
            TEXT("Модуль цепи питания"),
            TEXT("Осколки кристалла"),
            TEXT("Контейнер для вывоза"),
            TEXT("Дополнительный груз"),
            TEXT("Поворотные указатели"),
            TEXT("Звезда мастерской"),
            TEXT("Добывающий шнек"),
            TEXT("Личная звезда"),
            TEXT("Поворотный замок"),
            TEXT("Пляжный мяч"),
            TEXT("Блок головоломки"),
            TEXT("Вязаная шапка"),
            TEXT("Лунная щётка"),
            TEXT("Картофелина"),
            TEXT("Сердцевина артефакта"),
            TEXT("Секция маяка"),
            TEXT("Роторный триммер"),
            TEXT("Газонокосилка"),
            TEXT("Насадка пылесоса"),
            TEXT("Лопата"),
            TEXT("Швабра"),
            TEXT("Кресло из каюты"),
            TEXT("Мобильная мойка"),
            TEXT("Кассета трамвая"),
            TEXT("Весы для посылок"),
            TEXT("Телескопический скребок"),
            TEXT("Сачок")
        };
        static_assert(UE_ARRAY_COUNT(Names)==46);
        return Number>0&&Number<=46?Names[Number-1]:TEXT("");
    }
    inline constexpr double Distance=179.;
    inline FVector Focus(int Number){return At(Heading(Number),1483.,201.5);}
    inline int Sample(FVector Pos){
        const auto V=Pos-Center();const auto R=V.Size2D();
        if(Pos.Z<96.||Pos.Z>182.||R<1123.||R>1455.)return INDEX_NONE;
        const double Angle=FMath::Fmod(V.Rotation().Yaw+360.-104.,360.);
        const int Side=Angle>170.&&Angle<349.?1:0;
        const double Step=FRotator::NormalizeAxis(Angle-Side*180.-76.)+76.;
        const int Row=FMath::RoundToInt(Step/6.9);
        return Row<0||Row>22||FMath::Abs(Step-Row*6.9)>3.445?INDEX_NONE:1+Side*23+Row;
    }
    inline bool ExitLine(FVector Start,TArray<FVector>& Route){
        auto P=Start-Center();
        if(P.Size2D()>1950.||P.Size2D()<411.)return false;
        const double Angle=P.Rotation().Yaw;
        const double Turn=FRotator::NormalizeAxis(90.-Angle);
        const double Rad=P.Size2D();
        Route.Reset();
        if(FMath::Abs(Turn)>10.){
            const int Count=FMath::Max(1,FMath::CeilToInt(FMath::Abs(Turn)/13.));
            const double R=Rad>777.?1077.:536.;
            if(FMath::Abs(Rad-R)>75.)Route.Add(At(Angle,R,55.));
            for(int Step=1;Step<=Count;Step++)Route.Add(At(Angle+Turn*Step/Count,R,55.));
        }
        if(Rad<1540.||FMath::Abs(Turn)>10.)Route.Add(At(90.,1651.,55.));
        Route.Add(At(90.,2110.,55.));
        Route.Add({-28375.,-18854.,0.});Route.Add({-28462.,-17936.,0.});Route.Add(Road());
        return true;
    }
}
