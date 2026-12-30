#pragma once
#include "Meridian.h"
#include "StreetGrade.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace ClockSurvey
{
inline int32 Park(UWorld* World,const FCollisionQueryParams& Ray,const FString& Directory)
{
    using V=FVector;
    const V Up(0,0,1);
    int Faults=0,FloorSamples=0;
    double PeakRise=0.;
    FString Rows=TEXT("path\ti\tx_cm\ty_cm\tz_cm\tdial\tclear\n");
    auto Check=[&](const FString& Path,const TArray<V>& Points,int Expected)
    {
        V Prior{};
        bool First=true;
        for(int j=0;j<Points.Num();++j){
            V G=Points[j];
            bool Floor=StreetGrade::Ground(World,Points[j],G);
            const V At=G+Up*93.;
            FHitResult H;
            const double Change=First?0.:FMath::Abs(Prior.Z-At.Z);
            PeakRise=FMath::Max(PeakRise,Change);
            const V From=First?At:Prior;
            const double Height=FMath::Max(From.Z,At.Z);
            const bool OK=Floor&&Change<18.&&
                !World->SweepSingleByChannel(H,V(From.X,From.Y,Height),V(At.X,At.Y,Height),FQuat::Identity,ECC_Pawn,
                     FCollisionShape::MakeCapsule(36.,88.),Ray);
            const int Number=Meridian::Read(At);
            const bool Target=Expected<1||Number==Expected+j;
            Rows+=FString::Printf(TEXT("%s\t%d\t%.2f\t%.2f\t%.2f\t%d\t%d\n"),*Path,j,G.X,G.Y,G.Z,Number,int(OK&&Target));
            ++FloorSamples;
            if(!OK||!Target){
                if(Faults<10)UE_LOG(LogTemp,Warning,TEXT("CITY_DIAL_FAULT path=%s at=%s dial=%d blocker=%s"),*Path,*G.ToCompactString(),Number,*GetNameSafe(H.GetComponent()));
                ++Faults;
            }
            Prior=At;First=false;
        }
    };
    for(int k=0;k<8;++k){
        TArray<V> Route;
        const V Axis=FRotator(0.,45.*k,0.).Vector();
        for(int j=0;j<=80;++j)Route.Add(Meridian::Origin()+Axis*(4825.-38.5*j));
        Check(FString::Printf(TEXT("arm-%d"),k),Route,0);
    }
    for(int r:{1750,2125,2332}){
        TArray<V> Orbit;
        for(int j=0;j<=368;++j)Orbit.Add(Meridian::Origin()+FRotator(0.,-90.-360.*j/368.,0.).Vector()*r);
        Check(FString::Printf(TEXT("arc-%d"),r),Orbit,0);
    }
    TArray<V> Addresses;
    for(int n=1;n<=Meridian::Count;++n){
        Addresses.Add(Meridian::Place(n,1755.));
        if(Meridian::Read(Meridian::Place(n,2010.,112))!=INDEX_NONE||Meridian::Read(Meridian::Place(n,1735.,255))!=INDEX_NONE)++Faults;
        FHitResult H;
        if(!World->LineTraceSingleByChannel(H,Addresses.Last()+Up*73.,Meridian::Place(n,1570.,73.),ECC_Visibility,Ray))++Faults;
    }
    Check(TEXT("dial"),Addresses,1);
    if(!FFileHelper::SaveStringToFile(Rows,*(Directory/TEXT("Meridian.tsv")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))++Faults;
    UE_LOG(LogTemp,Display,TEXT("CITY_DIAL slots=%d paths=8 samples=%d rise=%.2f faults=%d"),Addresses.Num(),FloorSamples,PeakRise,Faults);
    return Faults;
}

inline int32 Walks(UWorld* World,const TArray<FVector>& Walks,const FCollisionQueryParams& Ray){
    using V=FVector;
    int Hits=0,Samples=0;
    double Peak=0.;
    for(int t=0;t+1<Walks.Num();t+=2){
        FHitResult H;
        const int Steps=FMath::Max(1,FMath::CeilToInt(V::Dist2D(Walks[t],Walks[t+1])/40.));
        V Prior{};
        for(int i=0;i<=Steps;++i){
            const V P=FMath::Lerp(Walks[t],Walks[t+1],double(i)/Steps);
            V Ground=P;
            const bool OnFoot=StreetGrade::Ground(World,P,Ground);
            if(i==0)Prior=Ground;
            const double Height=FMath::Max(Ground.Z,Prior.Z)+93.;
            const double Rise=FMath::Abs(Ground.Z-Prior.Z);
            Peak=FMath::Max(Peak,Rise);++Samples;
            if(!OnFoot||Rise>18.||World->SweepSingleByChannel(H,V(Prior.X,Prior.Y,Height),V(P.X,P.Y,Height),FQuat::Identity,
                ECC_Pawn,FCollisionShape::MakeCapsule(36,88),Ray)){
                ++Hits;
                if(Hits<=21)UE_LOG(LogTemp,Warning,TEXT("CITY_CROWD_CLIP index=%d pos=%s ground=%d rise=%.2f owner=%s"),t/2,*Ground.ToCompactString(),OnFoot,Rise,*GetNameSafe(H.GetComponent()));
                break;
            }
            Prior=Ground;
        }
    }
    UE_LOG(LogTemp,Display,TEXT("CITY_CROWD paths=%d blocked=%d samples=%d rise_cm=%.2f"),Walks.Num()/2,Hits,Samples,Peak);
    return Hits;
}
}
