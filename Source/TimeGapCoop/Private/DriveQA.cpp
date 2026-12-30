#include "Facility.h"
#include "CityFrames.h"
#include "CityCar.h"
#include "UnrealClient.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "Camera/PlayerCameraManager.h"

void AFacilityState::DriveQA(float Dt){
#if WITH_EDITOR && !UE_BUILD_SHIPPING
    using V=FVector;
    if(!FParse::Param(FCommandLine::Get(),TEXT("CityRide"))||!Library||D.Marks.Num()!=96)return;
    const bool Auth=HasAuthority();
    const bool Movie=FParse::Param(FCommandLine::Get(),TEXT("CityMovie"));
    const int Want=FParse::Param(FCommandLine::Get(),TEXT("TwoRiders"))?2:1;
    auto* C=Cast<AFacilityController>(GetWorld()->GetFirstPlayerController());
    if(!C||!C->GetPawn()||!C->PlayerState||!C->IsLocalController())return;
    auto* PS=C->GetPlayerState<ACoopPlayerState>();
    auto* Pawn=Cast<ACoopCharacter>(C->GetPawn());
    if(!PS||!Pawn)return;
    auto* Car=InCar(PS);
    auto End=[](){CityFrames::Flush();FPlatformMisc::RequestExit(false);};
    auto Key=[&](FName K,bool Press=true){C->DriveKey(K,Press);};
    const FString Tag=Auth?TEXT("Pilot"):TEXT("Guest");
    const FString Proof=FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()/TEXT("Proof/Drive"));
    const double Now=GetServerWorldTimeSeconds();
    static double T=0,Base=0,LastShot=0,Idle=0,LastLog=0;
    static int Count=0,Shot=0,Step=0;
    static bool Locked=false,Pass=true,MoveTest=false;
    static TArray<V> Path;
    static V Last;
    static float Length=0,MaxSpeed=0;
    Clock+=Dt;
    if(Clock>136){
        UE_LOG(LogTemp,Error,TEXT("CITY_RIDE_TIMEOUT state=%d bay=%d crew=%d ready=%d epoch=%d seat=%d"),Frame,D.Id,PlayerCount,ReadyCount,D.Epoch,Car?Car->SeatIndex(PS):-1);
        End();return;
    }
    if(Clock<1.4)return;
    if(Frame==0){
        IFileManager::Get().MakeDirectory(*Proof,true);
        Key(Auth?"One":"Three");Key("F");Frame=1;T=Now;
        UE_LOG(LogTemp,Display,TEXT("CITY_RIDE_READY %s"),*Tag);return;
    }
    if(Frame==1){
        if(Auth&&!Phase&&ReadyCount==Want&&PlayerCount==Want&&Now>T+1.3){
            Key("Enter");T=Now;return;
        }
        if(!InTown())return;
        if(Auth){Target=7;ForceNetUpdate();}
        T=Now;Frame=2;return;
    }
    if(!Base&&Now-T>.05){Base=Now;LastShot=Now-.1;}
    if(Movie&&Base&&Now>=LastShot+1./29.&&Shot<2400&&!FScreenshotRequest::IsScreenshotRequested()){
        CityFrames::Capture(Proof/FString::Printf(TEXT("%s%04d.png"),*Tag,Shot++),true);LastShot=Now;
    }
    if(Frame==2){
        if(Now-T>(Auth?.81:1.52)){
            Key("Enter",false);Key("F",false);Key("E");Frame=3;T=Now;
        }return;
    }
    if(Frame==3){
        if(Now-T>.25)Key("E",false);
        if(Car&&Car->Count()==Want&&C->GetViewTarget()==Car){
            Count=Car->Count();Pass&=Car->SeatIndex(PS)==(Auth?0:1)&&Pawn->IsHidden();
            Last=Car->GetActorLocation();
            UE_LOG(LogTemp,Display,TEXT("CITY_RIDE_SEATED %s count=%d index=%d hidden=%d start=%s"),*Tag,Count,Car->SeatIndex(PS),Pawn->IsHidden(),*Last.ToCompactString());
            if(Auth){
                Path=Library->Route(Last,7);
                if(Path.Num()>1)Path.Pop();
                while(Path.Num()&&V::Dist2D(Path[0],Last)<400)Path.RemoveAt(0);
                Path.Insert(Last,0);Step=1;
                for(int j=0;j<Path.Num();j++)UE_LOG(LogTemp,Display,TEXT("CITY_DRIVE_POINT %d %s"),j,*Path[j].ToCompactString());
                D.Next=Now+.95;ForceNetUpdate();
            }else{
                C->Steering(Car,-1,1,false); // a passenger must be unable to take over steering
            }
            Frame=4;T=Now;
        }
        return;
    }
    if(Frame==4){
        if(!Car){Pass=false;Frame=7;T=Now;return;}
        if(!D.Next||Now<D.Next)return;
        const auto& B=Library->Bays[6];
        V P=Car->GetActorLocation();
        double Speed=FMath::Abs(Car->RoadSpeed());
        MaxSpeed=FMath::Max(MaxSpeed,float(Speed));
        double Distance=V::Dist2D(P,B.Parking);
        Length+=V::Dist2D(Last,P);Last=P;
        if(!Locked){
            Pass&=Speed<1.;Locked=true;
            if(Auth)Key("W");
            UE_LOG(LogTemp,Display,TEXT("CITY_RIDE_LOCK %s speed=%.1f"),*Tag,Speed);
        }
        if(Now-D.Next<.71)return;
        if(!MoveTest){
            MoveTest=true;Pass&=Speed>60;
            if(Auth)Key("W",false);
            UE_LOG(LogTemp,Display,TEXT("CITY_RIDE_ACCEL %s speed=%.1f"),*Tag,Speed);
        }
        if(Distance<135&&Speed<15){
            if(Auth){C->Steering(Car,0,0,true);C->NextDrive=GetWorld()->TimeSeconds+.2;}
            UE_LOG(LogTemp,Display,TEXT("CITY_RIDE_PARKED %s gap=%.1f count=%d"),*Tag,Distance,Car->Count());
            T=Now;Frame=5;return;
        }
        if(!Auth)return;
        if(!Path.IsValidIndex(Step)){End();return;}
        while(Step<Path.Num()-1&&(V::Dist2D(P,Path[Step])<317||((Path[Step]-P).GetSafeNormal2D()|Car->GetActorForwardVector())<-.04))++Step;
        V Aim=Path[Step];
        V Forward=Car->GetActorForwardVector();
        double Dist=V::Dist2D(P,Aim), SpeedGoal=1320.;
        double Look=FMath::Clamp(390+Speed*.23,390.,715.);
        auto D2=[](V A,V B){return V::Dist2D(A,B);};
        auto TargetAngle=[&](int j){
            if(j+1>=Path.Num())return 128.;
            return FMath::Abs(FRotator::NormalizeAxis((Path[j+1]-Path[j]).Rotation().Yaw-(Path[j]-Path[j-1]).Rotation().Yaw));
        };
        double Travel=Dist;
        for(int j=Step;j<Path.Num();++j){
            double Bend=TargetAngle(j);
            double Corner=j==Path.Num()-1?0.:FMath::Clamp(1370.-Bend*10.4,386.,1370.);
            SpeedGoal=FMath::Min(SpeedGoal,FMath::Sqrt(Corner*Corner+2*610.*FMath::Max(0.,Travel-(j==Path.Num()-1?62:365))));
            if(Travel>2900||j+1==Path.Num())break;
            Travel+=D2(Path[j],Path[j+1]);
        }
        if(Step+1<Path.Num()&&Dist<Look){
            Aim+=(Path[Step+1]-Aim).GetSafeNormal2D()*FMath::Min(Look-Dist,D2(Aim,Path[Step+1]));
        }
        double Err=FRotator::NormalizeAxis((Aim-P).Rotation().Yaw-Forward.Rotation().Yaw);
        if(FMath::Abs(Err)>18)SpeedGoal=FMath::Min(SpeedGoal,520.);
        if(Distance<153)SpeedGoal=0.;
        const float Wheel=FMath::Clamp(float(Err/(Speed>740?15.:24.)),-1.f,1.f);
        const bool Brake=Speed>SpeedGoal+105||Distance<140;
        float Gas=FMath::Clamp(float(SpeedGoal/1550),0.f,1.f);
        C->Steering(Car,Gas,Wheel,Brake);C->NextDrive=GetWorld()->TimeSeconds+.25;
        if(Speed<4)Idle+=Dt;else Idle=0;
        if(Now-LastLog>1.5){
            UE_LOG(LogTemp,Display,TEXT("CITY_DRIVE step=%d speed=%.1f aim=%.1f err=%.1f left=%.1f p=%s"),Step,Speed,SpeedGoal,Err,Distance,*P.ToCompactString());
            LastLog=Now;
        }
        if(Idle>4){UE_LOG(LogTemp,Error,TEXT("CITY_RIDE_STOPPED"));End();}
        return;
    }
    if(Frame==5&&Now>T+.67){
        Key("E");Frame=6;T=Now;return;
    }
    if(Frame==6&&Now>T+.25){
        Key("E",false);
        if(Car)return;
        Pass&=!Pawn->IsHidden()&&Pawn->GetActorEnableCollision();
        UE_LOG(LogTemp,Display,TEXT("CITY_RIDE_WALK %s position=%s"),*Tag,*Pawn->GetActorLocation().ToCompactString());
        Frame=7;T=Now;return;
    }
    if(Frame==7){
        if(Auth&&InTown()){
            const V Goal=Library->Bays[6].Entry;
            const V Offset=Goal-Pawn->GetActorLocation();
            const bool Walk=Offset.Size2D()>240.;
            C->SetControlRotation(FRotator(-10,Offset.Rotation().Yaw,0));
            if(Walk&&Now>T+.5)Pawn->AddMovementInput(Offset.GetSafeNormal2D(),1);
            if(!Walk&&Now>T+.78){Key("E");T=Now;}
        }
        if(D.Id!=7)return;
        Frame=8;T=Now;return;
    }
    if(Frame==8&&Now>T+1.25){
        Pass&=Count==Want&&MaxSpeed>825&&Length>23000&&D.Id==7&&Phase==1&&PS->Participates&&!Car;
        UE_LOG(LogTemp,Display,TEXT("CITY_RIDE_END %s pass=%d riders=%d metres=%.2f vmax=%.1f gate=%d frames=%d elapsed=%.3f"),*Tag,int(Pass),Count,Length/100.,MaxSpeed,D.Id,Shot,Now-Base);
        Frame=9;T=Now;
    }
    if(Frame==9&&Now>T+(Auth?2.05:.65))End();
#endif
}
