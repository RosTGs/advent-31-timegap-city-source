#pragma once
#include "Facility.h"

// Local deck coordinates, in cm. The pair face the open break in the railing.
namespace Tide
{
constexpr double RodX=1036., RodY=-223., NetX=1161., NetY=18.;
constexpr double Haul=.91;
inline FVector NetStation(){return FVector(NetX,NetY,113.);}
inline FVector RodPeg(){return FVector(1023.,-279.,117.3);}
inline FVector NetPeg(){return FVector(1135.,71.,123.1);}
inline FVector Basket(int Slot)
{
    const double A=Slot*2.398;
    return FVector(877.+36*FMath::Cos(A),-653.+36*FMath::Sin(A),158.+Slot*9.);
}
inline bool Scooping(const FRunData& D,double Now){return D.Partner>=0&&D.Next>Now&&D.Owner<0;}
// Centimetres on the rubber rod grip, reel face and the two ends of the net grip.
inline FVector Control(bool Rod,bool Right)
{
    if(Rod)return Right?FVector(-22.6,0.,-9.34):FVector(-1.,-10.64,-10.83);
    return Right?FVector(-10.,0.,-5.35):FVector(8.2,0.,-3.96);
}
inline double Load(const FRunData& D,double Now)
{
    if(Scooping(D,Now))return FMath::SmoothStep(.12*Haul,.84*Haul,D.Next-Now);
    if(D.Owner<0)return 0.;
    return D.DoorTime>D.Next?FMath::SmoothStep(D.Next,D.DoorTime,Now):1.;
}
inline int Hand(const FRunData& D,double Now){return D.Owner>=0?D.Third:Scooping(D,Now)?D.Partner:INDEX_NONE;}
}
