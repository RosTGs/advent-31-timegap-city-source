#pragma once
#include "CoreMinimal.h"

namespace Meridian
{
constexpr double Radius=1627.3;
constexpr int32 Count=46;
constexpr double Step=360./double(Count);

inline FVector Origin(){return FVector(0.,14190.,0.);}
inline double Angle(int32 Id){return -90.-(Id-1)*Step;}

inline FVector Place(int32 Id,double Distance,double Height=0.)
{
    const double Theta=FMath::DegreesToRadians(Angle(Id));
    return Origin()+FVector(FMath::Cos(Theta)*Distance,FMath::Sin(Theta)*Distance,Height);
}
inline FTransform Mount(int32 Id)
{
    return FTransform(FRotator(0.,Angle(Id)+180.,0.),Place(Id,Radius));
}

inline int32 Read(const FVector& Position)
{
    const FVector Local=Position-Origin();
    if(Local.Z<59.||Local.Z>162.||Local.SizeSquared2D()<FMath::Square(1659.)||Local.SizeSquared2D()>FMath::Square(1852.))return INDEX_NONE;
    const double Degrees=FMath::RadiansToDegrees(FMath::Atan2(Local.Y,Local.X));
    const int32 Id=1+FMath::RoundToInt(FRotator::ClampAxis(-90.-Degrees)/Step)%Count;
    if(FMath::Abs(FRotator::NormalizeAxis(Angle(Id)-Degrees))>.477*Step)return INDEX_NONE;
    return Id;
}
}
