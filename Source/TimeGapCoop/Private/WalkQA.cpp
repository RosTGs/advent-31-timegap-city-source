#include "Facility.h"
#include "CityFrames.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "UnrealClient.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"

// Both local controllers use the normal walking component and interact bindings.
// A shared start state is obtained through the same map action available in the lobby.
void AFacilityState::WalkQA(float Dt){
#if WITH_EDITOR && !UE_BUILD_SHIPPING
    using V=FVector;
    if(!FParse::Param(FCommandLine::Get(),TEXT("CityWalk"))||!Library||D.Marks.Num()!=96)return;
    auto* C=Cast<AFacilityController>(GetWorld()->GetFirstPlayerController());
    auto* R=C?Cast<ACoopCharacter>(C->GetPawn()):nullptr;
    auto* PS=C?C->GetPlayerState<ACoopPlayerState>():nullptr;
    if(!PS||!R||!C->IsLocalController())return;
    const bool Host=HasAuthority(),Film=FParse::Param(FCommandLine::Get(),TEXT("CityMovie"));
    const FString Tag=Host?TEXT("Lead"):TEXT("Wing");
    const FString Folder=FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()/TEXT("Proof/Walk"));
    auto Key=[&](FName K,bool Press=true){C->DriveKey(K,Press);};
    auto Quit=[](){CityFrames::Flush();FPlatformMisc::RequestExit(false);};
    const double Now=GetServerWorldTimeSeconds();
    static int Step=0,Count=0,Events=0;
    static V Last=V::ZeroVector;
    static double T=0,Start=0,Shot=-1,Record=-1,Distance=0,MaxDelta=0,MaxError=0,Joint=0;
    static bool Capturing=false,Running=false,Pass=true;
    Clock+=Dt;
    if(Clock>85.){
        UE_LOG(LogTemp,Error,TEXT("CITY_WALK_TIMEOUT %s room=%d step=%d stage=%d phase=%d count=%d ready=%d near=%d position=%s"),*Tag,D.Id,Step,D.Stage,Phase,PlayerCount,ReadyCount,Nearest(R),*Bay().Local(R->GetActorLocation()).ToCompactString());
        Quit();return;
    }
    if(Clock<1.3)return;
    if(Frame==0){
        if(Film)IFileManager::Get().MakeDirectory(*Folder,true);
        Key(Host?"One":"Three");Key("F");Frame=1;T=Now;return;
    }
    if(Frame==1){
        if(Host&&Phase==0&&PlayerCount==2&&ReadyCount==2&&Now>T+1.1){
            C->MapOpen=true;C->Cursor=7;Key("Enter");T=Now;return;
        }
        if(D.Id!=7||!PS->Participates||ParticipantCount!=2)return;
        if(Host)Key("Enter",false);
        Key("F",false);Frame=2;T=Now;return;
    }
    if(Frame==2){
        if(Now-T<.85)return;
        Start=T=Now;Frame=3;Last=Bay().Local(R->GetActorLocation());Capturing=true;
        UE_LOG(LogTemp,Display,TEXT("CITY_WALK_START %s p=%s"),*Tag,*Last.ToCompactString());
    }
    if(Film&&Capturing&&Now>=Shot+1./29.&&Count<1100&&!FScreenshotRequest::IsScreenshotRequested()){
        CityFrames::Capture(Folder/FString::Printf(TEXT("%s%04d.png"),*Tag,Count++),true);
        Shot=Now;
    }
    if(Frame==4){if(Now>T+(Host?2.4:.82))Quit();return;}
    const V P=Bay().Local(R->GetActorLocation());
    const double Speed=R->GetVelocity().Size2D();
    double Gap=V::Dist2D(P,Last);
    MaxError=FMath::Max(MaxError,Gap-565.*Dt);
    MaxDelta=FMath::Max(MaxDelta,Gap);
    Distance+=Gap;Last=P;
    if(Now>Record+.28){
        UE_LOG(LogTemp,Display,TEXT("CITY_WALK_TRACE %s %.3f step=%d phase=%d px=%.2f py=%.2f pz=%.2f v=%.2f anim=%d closest=%d"),*Tag,Now-Start,Step,D.Stage,P.X,P.Y,P.Z,Speed,R->MotionState,Nearest(R));
        Record=Now;
    }
    auto Look=[&](double A,double Pitch=-14.){
        C->SetControlRotation(FMath::RInterpTo(C->GetControlRotation(),FRotator(Pitch,Bay().Heading+A,0),Dt,4.1f));
    };
    auto Next=[&](){
        UE_LOG(LogTemp,Display,TEXT("CITY_WALK_PASS %s %.3f step=%d x=%.2f y=%.2f speed=%.2f state=%d"),*Tag,Now-Start,Step,P.X,P.Y,Speed,D.Stage);
        ++Step;T=Now;
    };
    auto Sprint=[&](bool On){
        if(On==Running)return;
        Key("LeftShift",On);Running=On;
    };
    const double Side=Host?1.:-1.;
    auto Walk=[&](double X,double Y,double Range,double A,bool Fast=false){
        Look(A);
        V Difference=V(X,Y,P.Z)-P;
        double Left=Difference.Size2D();
        Sprint(Fast&&Left>172.);
        if(Left<Range){Next();return;}
        R->AddMovementInput((Bay().World(V(X,Y,P.Z))-R->GetActorLocation()).GetSafeNormal2D(),1.f);
    };
    if(D.Stage>=1)Events|=1;
    if(D.Stage>=2)Events|=2;
    if(PanelAActive&&PanelBActive&&HoldEnd>0){Joint+=Dt;Events|=4;}
    if(D.Stage>=3)Events|=8;
    switch(Step){
    case 0: Look(Host?-12:-26);if(Now>Start+.9)Next();break;
    case 1: if(Host)Walk(625,-225,24,-15);else Walk(739,184,37,-32);break;
    case 2:
        Look(Host?0:-48,Host?-19.:-13.);
        if(Host){if(Speed<2&&Now>T+.42&&Nearest(R)==0){Key("E");Next();}}
        else if(D.Stage==1)Next();break;
    case 3:
        Look(Host?18:-33);
        if(D.Stage>=1&&Now>T+(Host?.72:1.17)){if(Host)Key("E",false);Next();}break;
    case 4: if(Host)Walk(602,2,28,33);else Walk(1160,296,38,-15);break;
    case 5: if(Host)Walk(1075,45,48,14);else Walk(1405,-184,37,6);break;
    case 6: if(Host)Walk(1698,235,29,11);else Walk(1604,-222,31,34);break;
    case 7:
        Look(Host?0:46,Host?-18.:-11.);
        if(Host){if(Speed<4&&Now>T+.37&&Nearest(R)==1){Key("E");Next();}}
        else if(D.Stage>=2)Next();break;
    case 8:
        Look(Host?-14:20);
        if(D.Stage>=2&&Now>T+(Host?.83:.67)){if(Host)Key("E",false);Next();}break;
    case 9: if(Host)Walk(1671,27,36,-22);else Walk(1984,-165,50,5);break;
    case 10: Walk(2160,Side*134,44,0);break;
    case 11: Walk(3360,Side*136,72,0,true);break;
    case 12: Walk(3540,Side*212,42,Side*10);break;
    case 13: Walk(3697,Side*369,24,Side*12);break;
    case 14:
        Look(0,-14);
        if(Speed<3&&Now>T+.5&&Nearest(R)==(Host?3:2)){Key("E");Next();}break;
    case 15:
        Look(-Side*16,-12);
        if(D.Stage==3){Key("E",false);Next();}
        else if(Now>T+1.&&((Host?D.Partner:D.Owner)!=PS->GetPlayerId())){Key("E",false);Step=14;T=Now;}
        break;
    case 16: Look(-Side*18,-10);if(Now>T+.68)Next();break;
    case 17: Walk(3800,Side*124,44,-Side*23);break;
    case 18: Walk(4060,Side*92,45,-Side*4);break;
    case 19: Walk(4512,Side*82,32,-Side*3);break;
    case 20:
        Look(-Side*12,-15);
        if(Host&&Now>T+.76&&Nearest(R)==4){Key("E");Next();}
        else if(!Host&&D.Won)Next();
        break;
    case 21:
        if(D.Won&&Now>T+1.86){
            if(Host)Key("E",false);
            Pass&=PlayerCount==2&&PS->Participates&&Events==15&&Joint>1.5&&Distance>4200.&&MaxError<43.&&P.X>4300;
            UE_LOG(LogTemp,Display,TEXT("CITY_WALK_END %s pass=%d won=%d events=%d joint=%.3f metres=%.3f maxframe=%.3f overshoot=%.3f time=%.3f frames=%d"),*Tag,Pass,D.Won,Events,Joint,Distance*.01,MaxDelta,MaxError,Now-Start,Count);
            Capturing=false;Frame=4;T=Now;
        }
        break;
    }
#endif
}
