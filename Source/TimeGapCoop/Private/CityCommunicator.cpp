#include "Facility.h"
#include "Kismet/GameplayStatics.h"
#include "Components/AudioComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/StaticMesh.h"
#include "CityRig.h"
#include "Sound/SoundWaveProcedural.h"
#include "VoiceModule.h"
#include "Interfaces/VoiceCapture.h"
#include "Engine/GameViewportClient.h"
#include "UnrealClient.h"
#include "GameFramework/PlayerState.h"

namespace
{
// One 8-bit logarithmic sample per mono frame. Packets decode independently on loss.
uint8 EncodeVoice(int16 Sample){
    const int32 Magnitude=FMath::Min(FMath::Abs(int32(Sample)),32635)+132;
    const int32 Segment=FMath::FloorLog2(uint32(Magnitude))-7;
    const int32 Step=(Magnitude>>(Segment+3))&15;
    return uint8((Sample<0?0x7f:0xff)^((Segment<<4)|Step));
}
int16 DecodeVoice(uint8 Code){
    const int32 Bits=Code^0xff;
    const int32 Level=(((Bits&15)*8+132)<<((Bits>>4)&7))-132;
    return int16(Bits&128?-Level:Level);
}
int16 SampleAt(const uint8* Stream){
    return int16(Stream[0]|(uint16(Stream[1])<<8));
}
bool HasControl(const AFacilityController* C)
{
    const auto* Viewport=C->GetWorld()?C->GetWorld()->GetGameViewport():nullptr;
    return Viewport&&Viewport->Viewport&&Viewport->Viewport->HasFocus();
}
bool IsCrew(const AFacilityController* C){
    const auto* PS=C?C->GetPlayerState<ACoopPlayerState>():nullptr;
    return PS&&PS->Participates&&C->GetPawn();
}
}

void FCityVoiceFeed::Paint(APawn* Source,const FRotator& Camera,double Now)
{
    if(!IsValid(Source)||Now-LastSample>.61){
        if(Badge.IsValid())Badge->DestroyComponent();
        Badge.Reset();
        return;
    }
    auto* Ring=Badge.Get();
    if(Ring&&Ring->GetOwner()!=Source){Ring->DestroyComponent();Ring=nullptr;}
    if(!Ring){
        Ring=NewObject<UStaticMeshComponent>(Source,NAME_None,RF_Transient);
        Ring->SetMobility(EComponentMobility::Movable);
        Ring->SetCanEverAffectNavigation(false);
        Ring->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Ring->SetGenerateOverlapEvents(false);
        Ring->SetCastShadow(false);
        Ring->SetupAttachment(Source->GetRootComponent());
        Ring->SetAbsolute(true,true,true);
        Ring->RegisterComponent();
        Badge=Ring;
    }
    // Speech and the lab tone use different silhouettes as well as different colours.
    const FName Wanted=IsTest?FName(TEXT("SM_ToneLab")):FName(TEXT("SM_ToneLive"));
    if(!Ring->GetStaticMesh()||Ring->GetStaticMesh()->GetFName()!=Wanted){
        const FString Id=Wanted.ToString();
        Ring->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Game/TimeGap/City/Models/%s.%s"),*Id,*Id)));
    }
    const auto* Suit=Source->FindComponentByClass<UCityRig>();
    const FVector Face=Suit?Suit->GetSocketLocation(TEXT("head")):Source->GetActorLocation()+FVector(0.,0.,64.);
    const double Fade=FMath::Clamp((.61-Now+LastSample)/.213,0.,1.);
    const double Size=(.43+.59*FMath::Sqrt(double(Gain)))*(.967+.065*FMath::Sin(14.*Now))*Fade;
    Ring->SetWorldLocationAndRotation(Face+Camera.RotateVector(FVector(-4.,36.+9.*Size,11.)),Camera);
    Ring->SetWorldScale3D(FVector(FMath::Max(.003,Size)));
}

void AFacilityController::Indicate(int32 Epoch,bool IsTest)
{
    if(FeedEpoch!=INDEX_NONE&&FeedEpoch!=Epoch)Quiet();
    FeedEpoch=Epoch;
    Outgoing.IsTest=IsTest;
    Outgoing.LastSample=GetWorld()->GetRealTimeSeconds();
    Outgoing.Gain=1.f;
}

void FCityVoiceFeed::Close()
{
    if(Badge.IsValid())Badge->DestroyComponent();
    Badge.Reset();
    Gain=0.f;
    if(IsValid(Output))Output->Stop();
    if(Audio)Audio->ResetAudio();
    Output=nullptr;Audio=nullptr;
}
void AFacilityController::Quiet(){
    PTT(false);
    for(auto& Pair:Feeds)Pair.Value.Close();
    Outgoing.Close();
    Feeds.Reset();StreamsLive=StreamsPlayed=0;
    FeedEpoch=INDEX_NONE;
}
bool AFacilityController::CanTalk()const{
    const auto* S=GetWorld()?GetWorld()->GetGameState<AFacilityState>():nullptr;
    return S&&S->D.Id>=13&&S->D.Id<=15&&S->Phase==1&&!S->D.Won&&!S->D.Expired&&IsCrew(this);
}
void AFacilityController::TapRadio(){
    if(!CanTalk()||MapOpen||GetWorld()->GetGameState<AFacilityState>()->D.Id!=14)return;
    RadioOn=!RadioOn;InputArc(5);
}
void AFacilityController::TapMute(){
    if(!CanTalk()||MapOpen)return;
    Muted=!Muted;
    if(Muted){Quiet();InputArc(6);}
}
void AFacilityController::PTT(bool Start){
    if(!Start){
        if(Mic){Mic->Stop();Mic.Reset();}
        InputEpoch=INDEX_NONE;Speaking=false;return;
    }
    if(Muted||MapOpen||Speaking||!CanTalk()||!HasControl(this))return;
#if WITH_EDITOR
    if(FParse::Param(FCommandLine::Get(),TEXT("CitySuite")))return;
#endif
    InputEpoch=GetWorld()->GetGameState<AFacilityState>()->D.Epoch;
    Mic=FVoiceModule::Get().CreateVoiceCapture(TEXT(""),16000,1);
    Speaking=Mic.IsValid()&&Mic->Start();
    if(!Speaking){
        PTT(false);
        PrivateNote=GetWorld()->GetGameState<AFacilityState>()->D.Id==13?
            TEXT("Проверьте микрофон  •  Z X C передают значки"):TEXT("Проверьте микрофон  •  V даёт тестовый сигнал");
    }
}
void AFacilityController::Reception(){
#if WITH_EDITOR
    if(FramesLeft>0)StreamTestFrames();
#endif
    if(Feeds.IsEmpty()&&!Speaking&&Outgoing.Gain<=0.f)return;
    if(Muted||!CanTalk()){Quiet();return;}
    const auto* S=GetWorld()->GetGameState<AFacilityState>();
    if(FeedEpoch!=INDEX_NONE&&FeedEpoch!=S->D.Epoch){Quiet();return;}
    if(Speaking){
        if(InputEpoch!=S->D.Epoch||MapOpen||!IsInputKeyDown(EKeys::T)||!HasControl(this))PTT(false);
        else Listen();
    }
    const double Now=GetWorld()->GetRealTimeSeconds();
    const FRotator Camera=PlayerCameraManager?PlayerCameraManager->GetCameraRotation():GetControlRotation();
    if(Outgoing.Gain>0.f){
        if(Now-Outgoing.LastSample>.61)Outgoing.Close();
        else Outgoing.Paint(GetPawn(),Camera,Now);
    }
    for(auto It=Feeds.CreateIterator();It;++It){
        if(Now-It.Value().LastSample>.61){
            It.Value().Close();It.RemoveCurrent();
            continue;
        }
        APawn* Source=nullptr;
        for(APlayerState* Who:S->PlayerArray)if(Who&&Who->GetPlayerId()==It.Key()){Source=Who->GetPawn();break;}
        It.Value().Paint(Source,Camera,Now);
    }
    StreamsLive=Feeds.Num();
    StreamsPlayed=0;
    for(auto& Pair:Feeds)if(IsValid(Pair.Value.Output))++StreamsPlayed;
}
void AFacilityController::Listen(){
    uint32 Num=0;
    if(!Mic)return;
    const auto State=Mic->GetCaptureState(Num);
    if(State==EVoiceCaptureState::Error||State==EVoiceCaptureState::NotCapturing){PTT(false);return;}
    if(State!=EVoiceCaptureState::Ok||Num<320)return;
    TArray<uint8> PCM;PCM.SetNumUninitialized(FMath::Min(65536u,Num));uint32 Read=0;
    Mic->GetVoiceData(PCM.GetData(),PCM.Num(),Read);
    const auto* S=GetWorld()->GetGameState<AFacilityState>();
    if(!S||Read>uint32(PCM.Num())||Read%2||!Read||InputEpoch!=S->D.Epoch)return;
    Samples(InputEpoch,PCM.GetData(),Read,false);
}
void AFacilityController::Samples(int32 Epoch,const uint8* PCM,uint32 Read,bool Synthetic){
    const auto* S=GetWorld()->GetGameState<AFacilityState>();
    if(!S||Epoch!=S->D.Epoch||!PCM||!Read||Read%2||Muted||!CanTalk())return;
    if(S->D.Id==15){
        const double Now=GetWorld()->GetTimeSeconds();
        if(Now<LightNext)return;
        int Peak=0;
        for(uint32 i=0;i+1<Read;i+=2)Peak=FMath::Max(Peak,FMath::Abs(int(SampleAt(PCM+i))));
        if(Peak>1800){
            Command(Epoch,-1,Synthetic?4:7);LightNext=Now+.82;
#if WITH_EDITOR
            if(Synthetic)++TestSignals;
#endif
        }
        return;
    }
    if(S->D.Id==13||S->D.Id==14){
        Indicate(Epoch,Synthetic);
        for(uint32 i=Read>6144?Read-6144:0;i<Read;i+=768){
            TArray<uint8> Packet;
            const uint32 Count=FMath::Min(768u,Read-i)/2;
            Packet.SetNumUninitialized(Count);
            for(uint32 N=0;N<Count;++N)Packet[N]=EncodeVoice(SampleAt(PCM+i+N*2));
            Transmit(Epoch,Packet,RadioOn,Synthetic);
        }
    }
}
void AFacilityController::SendProbe(){
    const double Time=GetWorld()->GetTimeSeconds();
    if(Muted||MapOpen||!CanTalk()||Time<ProbeAt)return;
    ProbeAt=Time+.28;
    Pulse(GetWorld()->GetGameState<AFacilityState>()->D.Epoch);
}
void AFacilityController::Pulse(int32 Epoch){
    TArray<uint8> Pulse;Pulse.SetNumUninitialized(320);
    for(int j=0;j<320;j++){
        int16 N=int16(2140.*FMath::Sin(j*.29)*FMath::Square(FMath::Sin(j*PI/319.)));
        Pulse[j]=EncodeVoice(N);
    }
    Indicate(Epoch,true);
    Transmit(Epoch,Pulse,RadioOn,true);
}
void AFacilityController::Transmit_Implementation(int32 Epoch,const TArray<uint8>& Audio,bool Radio,bool Synthetic){
    auto* S=GetWorld()->GetGameState<AFacilityState>();
    if(!S||S->D.Epoch!=Epoch){
        if(Synthetic)++ProbeOld;
        return;
    }
    if(!CanTalk()||(S->D.Id!=14&&S->D.Id!=13)||S->D.Marks.Num()!=96||Audio.Num()>384||Audio.Num()<1)return;
    if(Synthetic&&(S->D.Id==13||Audio.Num()!=320)){
#if WITH_EDITOR
        if(Audio.Num()!=384||!FParse::Param(FCommandLine::Get(),TEXT("CitySuite")))return;
#else
        return;
#endif
    }
    const int32 Sender=PlayerState->GetPlayerId();
    if(Sender<0)return;
    Radio=S->D.Id==13||(Radio&&S->D.Marks[Sender%64]);
    const double Now=GetWorld()->GetTimeSeconds();
    if(SentEpoch!=Epoch){VoiceAt=0;SentEpoch=Epoch;}
    if(VoiceAt>Now+.20){if(Synthetic)++ProbeDrops;return;}
    VoiceAt=FMath::Max(VoiceAt,Now)+FMath::Max(Audio.Num(),80)/18000.;
    for(auto It=GetWorld()->GetPlayerControllerIterator();It;++It){
        auto* C=Cast<AFacilityController>(It->Get());
        if(C==this||!IsCrew(C))continue;
        FVector Other=C->GetPawn()->GetActorLocation();
        float Gain=Radio?.82f:1.f-FVector::Distance(Other,GetPawn()->GetActorLocation())/1400.f;
        if(!Radio&&!S->Line(GetPawn(),S->Bay().Local(Other)))Gain*=.075f;
        if(Synthetic&&Audio.Num()==320)UE_LOG(LogTemp,Display,TEXT("CITY_SIGNAL_PROBE sender=%d mode=%d gain=%.3f sent=%d"),Sender,Radio,Gain,int(Gain>.02));
        if(Gain>.02)C->Hear(Epoch,Sender,Audio,Gain,Synthetic);
    }
}
void AFacilityController::Hear_Implementation(int32 Epoch,int32 Sender,const TArray<uint8>& Audio,float Gain,bool Synthetic){
    auto* S=GetWorld()->GetGameState<AFacilityState>();
    if(!S||S->D.Epoch!=Epoch){if(Synthetic)++ProbeOld;return;}
    if(!CanTalk()||(S->D.Id!=14&&S->D.Id!=13)||!FMath::IsFinite(Gain)||Gain<=.02f||Gain>1.f)return;
    if(Muted){if(Synthetic){++ProbeMuted;++StreamsMuted;}return;}
    if(Audio.Num()<1||Audio.Num()>384||Sender<0||Sender==PlayerState->GetPlayerId())return;
    int32 Preset=INDEX_NONE;
    for(APlayerState* Item:S->PlayerArray){
        const auto* Other=Cast<ACoopPlayerState>(Item);
        if(Other&&Other->GetPlayerId()==Sender&&Other->Participates){Preset=Other->Preset;break;}
    }
    if(Preset<0)return;
    if(FeedEpoch!=INDEX_NONE&&FeedEpoch!=Epoch)Quiet();
    FeedEpoch=Epoch;
    FCityVoiceFeed& Feed=Feeds.FindOrAdd(Sender);
    Feed.LastSample=GetWorld()->GetRealTimeSeconds();
    Feed.Gain=Gain;
    Feed.Preset=Preset;
    Feed.IsTest=Synthetic;
    if(!Feed.Audio){
        Feed.Audio=NewObject<USoundWaveProcedural>(this);
        Feed.Audio->SetSampleRate(16000);
        Feed.Audio->NumChannels=1;
        Feed.Audio->Duration=INDEFINITELY_LOOPING_DURATION;
        Feed.Audio->bLooping=false;
        Feed.Output=UGameplayStatics::SpawnSound2D(this,Feed.Audio,Gain);
    }
    if(IsValid(Feed.Output))Feed.Output->SetVolumeMultiplier(Gain);
    if(Feed.Audio->GetAvailableAudioByteCount()>6400)Feed.Audio->ResetAudio();
    int16 PCM[384];
    for(int32 j=0;j<Audio.Num();++j)PCM[j]=DecodeVoice(Audio[j]);
    Feed.Audio->QueueAudio(reinterpret_cast<const uint8*>(PCM),Audio.Num()*sizeof(int16));
#if WITH_EDITOR
    if(Synthetic&&Audio.Num()==384){
        ++TestReceived;
        for(int32 j=0;j<Audio.Num();++j)TestPeak=FMath::Max(TestPeak,FMath::Abs(int(PCM[j])));
    }
#endif
    StreamsLive=Feeds.Num();
    StreamsPeak=FMath::Max(StreamsLive,StreamsPeak);
    if(Synthetic&&Audio.Num()==320){
        ProbeGain=Gain;++ProbeCount;
        PrivateNote=FString::Printf(TEXT("Тестовый импульс   •   TG %02d   •   уровень %.0f %%"),Preset+1,Gain*100);
        UE_LOG(LogTemp,Display,TEXT("CITY_PROBE_RX count=%d gain=%.3f bytes=%d paths=%d"),ProbeCount,ProbeGain,Audio.Num(),StreamsLive);
    }
}

#if WITH_EDITOR
void AFacilityController::StartTestFrames(int32 Count,int32 Peak){
    if(!FParse::Param(FCommandLine::Get(),TEXT("CitySuite"))||!CanTalk()||Muted||Speaking||Mic.IsValid())return;
    const auto* S=GetWorld()->GetGameState<AFacilityState>();
    TestRound=S->D.Epoch;FramesLeft=FMath::Clamp(Count,0,100);
    TestVolume=FMath::Clamp(Peak,0,25000);
    NextTestFrame=GetWorld()->GetTimeSeconds();
}
void AFacilityController::StreamTestFrames(){
    const auto* S=GetWorld()->GetGameState<AFacilityState>();
    if(!S||TestRound!=S->D.Epoch||!CanTalk()||Speaking||Muted){FramesLeft=0;return;}
    const double Now=GetWorld()->GetTimeSeconds();
    int Budget=7;
    while(FramesLeft>0&&NextTestFrame<=Now&&Budget-->0){
        int16 PCM[384];
        // A synthetic, windowed test signal. Its peak is exact for the two threshold cases.
        double SignalEnergy=0.,ErrorEnergy=0.;
        for(int32 j=0;j<384;++j){
            PCM[j]=j==192?int16(TestVolume):int16(TestVolume*FMath::Sin((.124+TestSent%9*.003)*j)*FMath::Square(FMath::Sin(UE_PI*j/383.)));
            SignalEnergy+=FMath::Square(double(PCM[j]));
            ErrorEnergy+=FMath::Square(double(PCM[j])-DecodeVoice(EncodeVoice(PCM[j])));
        }
        TestRatio=10.*FMath::LogX(10.,FMath::Max(SignalEnergy,1.)/FMath::Max(ErrorEnergy,1.));
        Samples(TestRound,reinterpret_cast<uint8*>(PCM),sizeof(PCM),true);
        --FramesLeft;++TestSent;NextTestFrame+=.024;
    }
}
#endif
