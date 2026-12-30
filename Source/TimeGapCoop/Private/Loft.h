#pragma once
#include "Facility.h"

// Ladder geometry in Authoring/trades.py. Coordinates are centimetres from the entrance.
// The server, viewing clients and the skeleton evaluate a single climb curve.
namespace Loft
{
constexpr double Approach=.64, Rise=2.12, Reach=Approach+Rise, Fit=Reach+.59, Rest=Reach+1.14, Duration=Rest+Reach;
struct FPose
{
    FVector Origin;
    FVector Feet[2];
    FVector Hands[2];
    double Height=0,Socket=0,Ink=0;
};
inline bool Active(const FRunData& D){return D.Id==25&&D.Owner>=0&&D.Stage>0&&!D.Won;}
inline double Elapsed(const FRunData& D,double Now){return FMath::Clamp(Duration+Now-D.Next,0.,Duration);}
inline FPose Sample(const FRunData& D,double Now)
{
    using V=FVector;
    FPose Pose;
    double T=Elapsed(D,Now);
    const double Up=FMath::Min(T,Duration-T);
    const double Contact=FMath::SmoothStep(0.,Approach,Up);
    const double Raw=FMath::Clamp((Up-Approach)/Rise,0.,1.)*6.;
    const double S=Raw+.033*FMath::Sin(2.*UE_PI*Raw);
    const double ReachMix=FMath::SmoothStep(Reach-.26,Fit-.112,T)*FMath::SmoothStep(Reach-.24,Reach+.121,Duration-T);
    Pose.Origin=FMath::Lerp(D.Rig,V(1424.7+S*10.1,390.,96.+35.58*S),Contact);
    Pose.Height=S/6.;
    Pose.Socket=ReachMix;
    Pose.Ink=Contact;
    // Each foot rests on a separate rung until the weight crosses over to the other side.
    for(int j=0;j<2;++j){
        const double Side=j?1.:-1.;
        int N=FMath::FloorToInt(Raw);
        const double Part=Raw-N;
        int Stance=N>0&&(N%2==j)?N:N-1;
        Stance=FMath::Max(0,Stance);
        const bool Step=N<6&&(N+1)%2==j;
        const int Next=Step?N+1:Stance;
        auto Ankle=[&](int k){return V(k==0?1421.:1454.7+10.1*(k-1),390.+Side*16.,k==0?14.:49.6+(k-1)*36.);};
        const double FootT=Step?FMath::SmoothStep(.01,.87,Part):0.;
        V Foot=FMath::Lerp(Ankle(Stance),Ankle(Next),FootT);
        Foot.Z+=FMath::Sin(UE_PI*FootT)*17.6;
        Foot.X-=FMath::Sin(UE_PI*FootT)*10.5;
        if(j)Foot=FMath::Lerp(Foot,Ankle(6),FMath::SmoothStep(Reach-.071,Reach+.231,Up));
        Pose.Feet[j]=Foot-Pose.Origin;
        // Contact the stiles, then reach for the lower brass rim of the lantern.
        const double Rail=14.+Side*FMath::Sin(Raw*UE_PI)*7.;
        V Palm(27.26+Rail*.284,Side*31.5,Rail);
        Pose.Hands[j]=FMath::Lerp(Palm,V(34.1,Side*24.1,37.4+FMath::Sin((T-Reach)*7.)*3.2),ReachMix);
    }
    return Pose;
}
}

namespace Winch
{
using V=FVector;
constexpr double Duration=1.781, Contact=.516, Return=1.369;
inline V Axle(){return {1512.,-582.1,401.3};}
inline V Stance(){return {1462.2,-589.6,384.25};}
inline double Phase(const FRunData& D,double Now){return D.Pickups.IsEmpty()?0.:Duration+Now-D.Pickups[0].End;}
inline bool Active(const FRunData& D){return D.Id==31&&D.Partner>=0&&D.Marks.IsValidIndex(9)&&D.Marks[9]!=0&&!D.Pickups.IsEmpty();}
inline double Roll(double t){return -9.+61.*FMath::SmoothStep(Contact+.045,Return-.102,t);}
inline V Position(const FRunData& D,double t){
    const double a=FMath::SmoothStep(0.,Contact-.15,t)*FMath::SmoothStep(0.,Duration-Return,Duration-t);
    return FMath::Lerp(D.Pickups[0].Point,Stance(),a);
}
inline V Grip(double t){return Axle()+FRotator(0,0,Roll(t)).RotateVector({-16.9,0,42.3});}
}
