#pragma once
#include "CoreMinimal.h"
#include "Serialization/Archive.h"

class AFacilityController;
class AFacilityState;

// Purely local mechanical sounds. The bus receives replicated gameplay properties only.
// Captures for QA are restricted to the synthetic PCM created here, before engine mixing.
class FCityFoley
{
public:
    void Tick(AFacilityController& Client,AFacilityState& Scene,double Dt);
    void Close(AFacilityController& Client);
private:
    static constexpr int32 Hz=24000;
    enum class EKind { Boot,Land,Clasp,Gate,Dust,Jet,Magnet,Glass,Ballast,Clip,Flint,Pump,Splash,Motor,Plank,Spring,Done };
    struct FImpulse {
        int32 Time=0,Total=0,Delay=0;
        float Left=0,Right=0,Low=0,Band=0,Pitch=0,Loss=0,Hiss=0,Sweep=0;
    };
    struct FCrew {
        FVector Last=FVector::ZeroVector;
        double Dist=0,LastStrike=-1.,MotionEnd=0.;
        int32 Motion=0,Leg=0;
        bool First=true;
    };
    struct FStatus {
        int32 Epoch=-1,Id=-1,Stage=-1,Score=0,Stock=0,Item=-1,Owner=-1;
        int32 Chosen=-1,Ready=-1,Mail=-1,Role=-1,Seat=-1,Tokens=-1;
        uint32 Marks=0;
        bool Open=false,Won=false,City=false;
    } Previous;
    TMap<int32,FCrew> Crew;
    TArray<FImpulse> Pulses;
    TArray<int16> Buffer;
    TUniquePtr<FArchive> Monitor;
    bool Initialised=false,Demo=false,Audio=false;
    int32 EventCount=0;
    int64 Frames=0;
    float Phase=0,Motor=0,Load=0,Coast=0,Gain=0;
    float AirA=0,AirB=0,Slow=0,Surf=0;
    uint32 Noise=9312;
    double SprayAt=0.,Fraction=0.;
    float Random();
    void Hit(EKind Kind,float Amplitude=1,float Pan=0,float Delay=0);
    void Update(AFacilityController& Client,AFacilityState& State);
    void Render(int32 Count,float Volume,float Road,float Water);
};
