#pragma once
#if WITH_EDITOR && !UE_BUILD_SHIPPING
#include "Facility.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

// Optional client render regression exercise. Operates for one frame, without publishing input,
// gameplay changes, a network request, or new particles to the rest of the team.
class FCityEffectProbe final
{
    int32 OldStrokes=INDEX_NONE;
    int32 OldPickups=INDEX_NONE;
    int32 Tests=0;
    bool WithPayload=false;
public:
    explicit FCityEffectProbe(AFacilityState& S)
    {
        static const bool Enabled=FParse::Param(FCommandLine::Get(),TEXT("CityEffectProbe"))
            &&FParse::Param(FCommandLine::Get(),TEXT("CitySuite"))
            &&FPlatformMisc::GetEnvironmentVariable(TEXT("CITY_PROOF_ID")).Len()==32;
        if(!Enabled||S.HasAuthority()||S.GetNetMode()!=NM_Client)return;
        FRunData& D=S.D;
        const int Room=D.Id;
        const bool Stroke=Room==36||Room==38||Room==40||Room==41;
        if(!Stroke&&Room!=21&&Room!=33&&Room!=42)return;
        static int32 LastEpoch=-1;
        static uint8 Flags=0;
        if(LastEpoch!=D.Epoch){LastEpoch=D.Epoch;Flags=0;}
        const int Limit=Room==21?5:Room==38?10:Room==40?12:Room==41?6:24;
        const double Now=S.GetServerWorldTimeSeconds();
        WithPayload=Stroke?
            D.Streams.ContainsByPredicate([&](const FWashStroke& T){return T.AtSlot(Limit)&&T.End>Now;})
            :D.Pickups.ContainsByPredicate([&](const FMaterialPickup& T){return T.AtSlot(Limit)&&T.End>Now;});
        const uint8 Bit=WithPayload?2:1;
        if(Flags&Bit)return;
        Flags|=Bit;
        OldStrokes=D.Streams.Num();
        OldPickups=D.Pickups.Num();
        if(Stroke)D.Streams.AddDefaulted();
        else D.Pickups.AddDefaulted();
        ++Tests;
        // First, a default element. Then an absent index, the exact upper bound, and a stale ID.
        // Both the construction pass and the animation pass see all four entries.
        for(const int32 Index:{-1,Limit,257}){
            if(Stroke){
                auto& E=D.Streams.AddDefaulted_GetRef();
                E.User=Index;E.End=Now+.34;E.Impact={1100.,0.,10.};
                check(!E.AtSlot(Limit));
            }else{
                auto& E=D.Pickups.AddDefaulted_GetRef();
                E.User=257;E.Key=Index;E.End=Now+.34;E.Point={1100.,0.,10.};
                check(!E.AtSlot(Limit));
            }
            ++Tests;
        }
    }
    void Finish(AFacilityState& S) const
    {
        if(OldStrokes==INDEX_NONE)return;
        auto& D=S.D;
        check(D.Streams.Num()+D.Pickups.Num()==OldStrokes+OldPickups+Tests);
        D.Streams.SetNum(OldStrokes,EAllowShrinking::No);
        D.Pickups.SetNum(OldPickups,EAllowShrinking::No);
        UE_LOG(LogTemp,Display,TEXT("CITY_EFFECT_PROBE id=%02d epoch=%d live=%d rejected=%d restored=%d"),
          D.Id,D.Epoch,WithPayload,Tests,int32(D.Streams.Num()==OldStrokes&&D.Pickups.Num()==OldPickups));
    }
};
#endif
