#include "CityFoley.h"
#include "Facility.h"
#include "CityRig.h"
#include "CityCar.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundWaveProcedural.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "Misc/Crc.h"
#include "HAL/FileManager.h"

float FCityFoley::Random()
{
    Noise=Noise*196314165u+907633515u;
    return float(Noise>>8)*(1.f/8388608.f)-1.f;
}

void FCityFoley::Hit(EKind Kind,float Amplitude,float Pan,float Delay)
{
    if(Amplitude<.018f||Pulses.Num()>=32)return;
    // Length (ms), resonator, damping, broadband component, sweep, level.
    static constexpr float Settings[][6]={
        {108,.051f,.51f,.094f,-.011f,.28f}, // rubber foot
        {221,.039f,.47f,.078f,-.021f,.45f},
        {96,.42f,.16f,.16f,-.14f,.16f},
        {412,.075f,.42f,.099f,-.031f,.36f},
        {335,.411f,.55f,.43f,-.284f,.16f},
        {586,.811f,.68f,.42f,-.062f,.18f},
        {213,.19f,.36f,.12f,.457f,.155f},
        {292,.797f,.128f,.274f,-.49f,.135f},
        {323,.085f,.273f,.117f,-.045f,.30f},
        {71,.579f,.213f,.113f,-.355f,.168f},
        {176,.38f,.235f,.25f,-.263f,.157f},
        {407,.057f,.19f,.107f,.049f,.27f},
        {529,.321f,.497f,.333f,-.216f,.22f},
        {175,.145f,.318f,.12f,-.068f,.174f},
        {162,.084f,.27f,.067f,.011f,.238f},
        {168,.228f,.19f,.044f,-.172f,.164f},
        {477,.156f,.283f,.093f,.187f,.19f}
    };
    const float* V=Settings[int32(Kind)];
    FImpulse& P=Pulses.AddDefaulted_GetRef();
    P.Total=FMath::RoundToInt(V[0]*.001f*Hz);
    P.Delay=FMath::RoundToInt(Delay*Hz);
    P.Pitch=V[1]*(1+.077f*Random());P.Loss=V[2];P.Hiss=V[3];P.Sweep=V[4];
    const float Level=Amplitude*V[5]*(1+.08f*Random());
    P.Left=Level*FMath::Sqrt(1.f-Pan*.83f);
    P.Right=Level*FMath::Sqrt(1.f+Pan*.83f);
    ++EventCount;
#if WITH_EDITOR && !UE_BUILD_SHIPPING
    if(Monitor)UE_LOG(LogTemp,Display,TEXT("CITY_EFFECT room=%d type=%d frame=%lld pan=%.2f level=%.3f"),Previous.Id,int32(Kind),Frames+P.Delay,Pan,Level);
#endif
}

void FCityFoley::Render(int32 Count,float Volume,float Road,float Water)
{
    Buffer.SetNumUninitialized(2*Count,EAllowShrinking::No);
    for(int32 J=0;J<Count;++J){
        Gain+=(Volume-Gain)*.0024f;
        Motor+=(Road-Motor)*.00053f;
        Coast+=(Water-Coast)*.00026f;
        const float A=Random(),B=Random();
        AirA+=.116f*(A-AirA);AirB+=.11f*(B-AirB);
        Slow+=.027f*(AirA+AirB-Slow);
        Surf+=.0012f*(B-Surf);
        Phase+=.00191f+.00763f*Motor;
        if(Phase>1.f)Phase-=1.f;
        // A soft electric drivetrain with brush friction and tyre noise, continuously tied to road speed.
        const float Rotor=Phase*(1.f-Phase)*(.5f-Phase)*18.f;
        Load+=.18f*((.070f*Rotor+.057f*Slow+.018f*AirA)*Motor-Load);
        const float Wind=.023f+Coast*(.075f+.36f*FMath::Abs(Surf));
        const float Bass=Slow*(.057f+Coast*.07f);
        float L=Load+Wind*AirA+Bass;
        float R=Load+Wind*AirB+Bass;
        for(FImpulse& P:Pulses){
            if(P.Delay>0){--P.Delay;continue;}
            if(P.Time>=P.Total)continue;
            const float T=P.Time/float(P.Total);
            const float Envelope=(1.f-T)*(1.f-T)*FMath::Min(1.f,P.Time*.034f);
            const float White=Random();
            const float Cut=FMath::Clamp(P.Pitch+P.Sweep*T,.015f,1.09f);
            P.Low+=Cut*P.Band;
            const float Error=White-P.Low-P.Loss*P.Band;
            P.Band+=Cut*Error;
            const float Sample=Envelope*(P.Low*.58f+White*P.Hiss+P.Band*.24f);
            L+=Sample*P.Left;R+=Sample*P.Right;++P.Time;
        }
        auto Encode=[this](float Sample){
            const float T=Sample*Gain;
            return int16(29490.f*T/(1.f+FMath::Abs(T)));
        };
        Buffer[J*2]=Encode(L);Buffer[J*2+1]=Encode(R);
    }
    Pulses.RemoveAllSwap([](const FImpulse& P){return P.Time>=P.Total;},EAllowShrinking::No);
    Frames+=Count;
}

void FCityFoley::Update(AFacilityController& C,AFacilityState& S)
{
    using K=EKind;
    APawn* Body=C.GetPawn();
    if(!Body||!C.PlayerState)return;
    const auto& D=S.D;
    FStatus State;
    State.Epoch=D.Epoch;State.Id=D.Id;State.Stage=D.Stage;State.Score=D.Score;State.Stock=D.Stock;
    State.Owner=D.Owner;State.Item=D.Item;State.Won=D.Won;State.Open=C.MapOpen;
    State.Mail=S.Mail.Goal();State.Ready=S.ReadyCount;State.Role=D.Partner;State.Tokens=S.Earnings;
    State.City=S.InTown();
    if(const auto* Person=C.GetPlayerState<ACoopPlayerState>())State.Chosen=Person->Preset;
    if(const auto* Cart=S.InCar(C.PlayerState))State.Seat=Cart->SeatIndex(C.PlayerState);
    State.Marks=FCrc::MemCrc32(D.Marks.GetData(),D.Marks.Num());
    const int Room=D.Id;
    const double Now=S.GetServerWorldTimeSeconds();
    const auto Earlier=Previous;Previous=State;
    if(Earlier.Epoch!=State.Epoch||Earlier.City!=State.City){
        Crew.Reset();SprayAt=0.;Pulses.Reset();
        if(Earlier.Epoch>=0){Hit(K::Gate,.72f);Hit(K::Clasp,.66f,.18f,.218f);}
        return;
    }
    if(Earlier.Open!=State.Open)Hit(K::Clip,.43f);
    if(Earlier.Ready!=State.Ready||Earlier.Chosen!=State.Chosen)Hit(K::Clasp,.72f);
    if(Earlier.Mail!=State.Mail)Hit(K::Magnet,.49f);
    if(Earlier.Seat!=State.Seat){Hit(K::Clasp);Hit(K::Land,.53f,.2f,.056f);}
    if(State.Won&&!Earlier.Won){
        Hit(K::Gate,.83f);Hit(K::Done,.86f,-.21f,.13f);Hit(K::Clasp,.73f,.31f,.389f);
    }
    const bool Status=State.Stage!=Earlier.Stage||State.Marks!=Earlier.Marks||State.Score!=Earlier.Score||
        State.Stock!=Earlier.Stock||State.Item!=Earlier.Item||State.Owner!=Earlier.Owner||State.Role!=Earlier.Role;
    if(Status&&Room!=14&&Room!=15&&Room!=13){
        switch(Room){
        case 2:case 3:case 4:Hit(K::Clip,.57f);break;
        case 5:case 6:case 7:case 25:case 20:case 28:
            Hit(K::Clasp,.76f);Hit(K::Magnet,.76f,0,.051f);break;
        case 8:case 21:case 34:
            if((Room==8&&D.Marks.IsValidIndex(1)&&D.Marks[1]!=1)||State.Marks==Earlier.Marks){Hit(K::Ballast,.64f);break;}
            Hit(K::Glass,.84f);Hit(K::Flint,.58f,.38f,.091f);Hit(K::Glass,.37f,-.52f,.145f);break;
        case 9:case 18:case 19:case 22:case 30:case 41:
            Hit((Room==41&&State.Score<=4)?K::Dust:K::Ballast,.81f);break;
        case 10:case 11:case 37:case 45:
            Hit(K::Motor,.64f);Hit(K::Clip,.45f,0,.076f);break;
        case 26:case 39:Hit(K::Flint,.89f);Hit(K::Dust,.84f,.013f,.095f);break;
        case 32:case 36:case 40:Hit(K::Dust,.97f);break;
        case 33:Hit(K::Flint,.61f);Hit(K::Clip,.52f,.13f,.113f);break;
        case 38:Hit(K::Pump,.52f);Hit(K::Dust,.83f,0,.076f);break;
        case 42:case 43:
            if(Room==43&&State.Stage>0)Hit(K::Magnet,.72f);
            else Hit(K::Clip,.47f);
            break;
        case 46:
            if(State.Stage==1)Hit(K::Spring,.88f);
            else if(!State.Stage&&Earlier.Stage==2){Hit(K::Splash,.91f,.17f);Hit(K::Glass,.47f,-.54f,.587f);}
            else Hit(K::Splash,.56f,.17f);
            break;
        default:Hit(K::Clasp,.61f);break;
        }
    }
    if(Room==42||Room==43)for(const auto& Stream:D.Streams){
        if(Stream.End>Now&&Stream.End>SprayAt){
            SprayAt=Stream.End;Hit(K::Jet,Stream.Wide?.86f:.58f,Stream.User==C.PlayerState->GetPlayerId()?0.f:.56f);
        }
    }
    FVector RightAxis=FRotationMatrix(FRotator(0.,C.GetControlRotation().Yaw,0.)).GetUnitAxis(EAxis::Y);
    for(auto& Entry:S.PlayerArray){
        auto* Person=Cast<ACoopPlayerState>(Entry.Get());
        if(!Person)continue;
        auto* Robot=Cast<ACoopCharacter>(Person->GetPawn());
        if(!Robot||Robot->IsHidden())continue;
        const FVector At=Robot->GetActorLocation(),Rel=At-Body->GetActorLocation();
        if(Rel.SizeSquared()>1800.*1800.)continue;
        const bool Mine=Body==Robot;
        FCrew& Record=Crew.FindOrAdd(Person->GetPlayerId());
        const int Motion=Robot->MotionState;
        const double Delta=FVector::Dist2D(At,Record.Last);
        if(!Record.First&&Delta<116.){
            const float Pan=Mine?0.f:float(Rel.GetSafeNormal()|RightAxis);
            const float Level=Mine?.86f:float(.68/(1.+Rel.SizeSquared()*.000004));
            if(Motion==1||Motion==2||Motion==4){
                Record.Dist+=Delta;
                int Foot=0;
                if(auto* Skin=Robot->FindComponentByClass<UCityRig>()){
                    const double DHeight=Skin->GetSocketLocation("foot_r").Z-Skin->GetSocketLocation("foot_l").Z;
                    if(FMath::Abs(DHeight)>2.9)Foot=DHeight>0.?-1:1;
                }
                const double Stride=Motion==2?146.:Motion==4?58.:93.;
                const bool Ground=(Foot&&Foot!=Record.Leg&&Record.Dist>Stride*.52);
                if((Ground||Record.Dist>=Stride*1.195)&&Now-Record.LastStrike>.14){
                    Record.Dist=0.;Record.LastStrike=Now;Record.Leg=Foot?Foot:-Record.Leg;
                    const float Volume=Level*(Motion==2?1.09f:Motion==4?.36f:.74f);
                    const float Spread=Mine?.103f*Record.Leg:Pan;
                    Hit(Room==46?K::Plank:K::Boot,Volume,Spread);
                    Hit(K::Motor,Volume*.22f,Spread,.043f);
                }
            }else Record.Dist=0.;
            if(Motion!=Record.Motion){
                if(Motion==7||((Record.Motion==6||Record.Motion==5)&&Motion<5))Hit(K::Land,Level,Pan);
                if(Motion==5)Hit(K::Spring,Level*.53f,Pan);
                if(Motion==8||Motion==9)Hit(K::Clip,Level*.39f,Pan);
            }
        }
        Record.Motion=Motion;Record.First=false;Record.Last=At;
    }
}

void FCityFoley::Tick(AFacilityController& C,AFacilityState& S,double Dt)
{
    if(!S.Library||!C.GetPawn()||!C.PlayerState||S.D.Marks.Num()!=96)return;
    if(!Initialised){
        Initialised=true;
#if WITH_EDITOR && !UE_BUILD_SHIPPING
        FString Label;
        if(FParse::Value(FCommandLine::Get(),TEXT("CityFoley="),Label)&&Label.Len()>0&&Label.Len()<=32&&
            Label.GetCharArray().FindByPredicate([](TCHAR Ch){return Ch&&!FChar::IsAlnum(Ch);})==nullptr){
            const FString Folder=FPaths::ProjectDir()/TEXT("Proof/Foley");
            IFileManager::Get().MakeDirectory(*Folder,true);
            const FString File=Folder/(Label+(C.HasAuthority()?TEXT("-host.pcm"):TEXT("-guest.pcm")));
            Monitor.Reset(IFileManager::Get().CreateFileWriter(*File));
            Demo=Monitor.IsValid();
        }
#endif
        if(!FParse::Param(FCommandLine::Get(),TEXT("NoSound"))&&C.GetWorld()->AllowAudioPlayback()){
            C.Mechanisms=NewObject<USoundWaveProcedural>(&C);
            C.Mechanisms->SetSampleRate(Hz);
            C.Mechanisms->NumChannels=2;
            C.Mechanisms->Duration=INDEFINITELY_LOOPING_DURATION;
            C.Mechanisms->VirtualizationMode=EVirtualizationMode::PlayWhenSilent;
            C.MachineBus=UGameplayStatics::CreateSound2D(&C,C.Mechanisms,1.f,1.f,0.f,nullptr,false,false);
            Audio=IsValid(C.MachineBus);
        }
        UE_LOG(LogTemp,Display,TEXT("CITY_FOLEY opened audio=%d syntheticTest=%d channels=2 rate=%d"),Audio,Demo,Hz);
    }
    if(!Demo&&!Audio)return;
    Update(C,S);
    const ACityCar* Cart=S.InCar(C.PlayerState);
    const bool Aboard=Cart!=nullptr;
    if(!Cart&&S.InTown())Cart=S.Closest(C.GetPawn(),1216);
    float Rate=0.f;
    if(Cart){
        const double Distance=FVector::Distance(Cart->GetActorLocation(),C.GetPawn()->GetActorLocation());
        const float Attenuation=Aboard?1.f:float(.52/(1.+Distance*Distance*.000005));
        Rate=Attenuation*(.043f+FMath::Clamp(FMath::Abs(Cart->RoadSpeed())/1530.f,0.f,1.f));
    }else if(!S.D.Won){
        if(S.D.Id==10||S.D.Id==11)Rate=FMath::Clamp(FMath::Abs(S.D.Speed)/850.f,0.f,.66f);
        if(S.D.Id==37&&S.D.Stage>0)Rate=.32f;
        if(S.D.Id==45&&S.D.Speed!=0)Rate=.29f;
    }
    const float Water=S.D.Id==46?1.f:S.InTown()?.47f:0.f;
    const float Volume=C.EffectsMuted?0.f:(C.MapOpen?.26f:(S.D.Id==13||S.D.Id==14||S.D.Id==15||C.Speaking)?.117f:.72f);
    int Count=0;
    if(Audio&&IsValid(C.MachineBus)&&IsValid(C.Mechanisms)){
        Count=FMath::Clamp(2496-C.Mechanisms->GetAvailableAudioByteCount()/4,0,2496);
    }else{
        if(!Demo)return;
        Fraction+=Hz*FMath::Clamp(Dt,0.,.2);
        Count=FMath::FloorToInt(Fraction);Fraction-=Count;
    }
    if(Count<=0)return;
    Render(Count,Volume,Rate,Water);
    const int Bytes=Buffer.Num()*sizeof(int16);
    if(Audio){
        C.Mechanisms->QueueAudio(reinterpret_cast<const uint8*>(Buffer.GetData()),Bytes);
        if(!C.MachineBus->IsPlaying())C.MachineBus->Play();
    }
    if(Monitor&&Frames<Hz*600)Monitor->Serialize(Buffer.GetData(),Bytes);
}
void FCityFoley::Close(AFacilityController& C)
{
    if(IsValid(C.MachineBus)){
        C.MachineBus->Stop();
        C.MachineBus->DestroyComponent();
    }
    C.MachineBus=nullptr;C.Mechanisms=nullptr;
    if(Monitor){Monitor->Close();Monitor.Reset();}
    UE_LOG(LogTemp,Display,TEXT("CITY_FOLEY closed audio=%d samples=%lld effects=%d"),Audio,Frames,EventCount);
}
