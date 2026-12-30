#include "Facility.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/CharacterMovementComponent.h"

using V=FVector;
V FHarbourWatch::Pad(int32 Index){
    const bool High=Index>=4;
    return Centre()+FRotator(0.,(Index%4)*90.,0.).Vector()*(High?642.:1612.7)+V(0.,0.,High?2866.:12.);
}
int32 FHarbourWatch::StationAt(V P){
    if(V::DistSquared2D(P,Centre())>FMath::Square(1740.))return -1;
    for(int J=0;J<8;++J){
        auto D=P-Pad(J);
        if(D.SizeSquared2D()<FMath::Square(107.)&&D.Z>26.&&D.Z<125.)return J;
    }
    return -1;
}
FCityAddress FHarbourWatch::Address(){
    FCityAddress A;
    A.Label=TEXT("Маяк");A.Number=48;A.Road=Road();A.Stop=362;A.Other=362;
    A.Trail={V(-70629.,45927.,0.),V(-69684.,46100.,0.),V(-68912.7,46100.,0.)};
    A.Counter=Centre();A.Stand=A.Trail.Last();
    return A;
}
FString FHarbourWatch::Compass(int32 Bearing){
    const TCHAR* Names[]={TEXT("Восток"),TEXT("Юг"),TEXT("Запад"),TEXT("Север")};
    return Names[Bearing&3];
}
FString FHarbourWatch::Guide(V P,double Now)const{
    const double R=V::Dist2D(P,Centre());
    if(R>3367.)return {};
    const int I=StationAt(P);
    if(Ready()){
        if(I>=0)return TEXT("Маяк горит   •   Q   Повторить калибровку");
        return TEXT("Маяк горит   •   Четыре направления настроены");
    }
    if(I<0){
        if(R<1285.&&P.Z>174.&&P.Z<2844.)return TEXT("Поднимитесь по спирали на верхнюю галерею");
        if(P.Z>2844.)return TEXT("Верхняя галерея   •   Встаньте на янтарную метку компаса");
        return TEXT("Один робот у основания, второй на галерее   •   Вход с запада");
    }
    const bool High=I>=4;
    if(Flash==I&&Now<FlashEnd)return TEXT("Красная метка   •   Найдите янтарную пару");
    if((I&3)!=Bearing())return FString::Printf(TEXT("Перейдите на метку   •   %s"),*Compass(Bearing()));
    if(Sync>0)return TEXT("Идёт калибровка   •   Оставайтесь на метках");
    if((High?Upper:Lower)<0)return FString(High?TEXT("Галерея"):TEXT("Основание"))+TEXT("   •   E   Подтвердить направление");
    return FString(High?TEXT("Ожидаем оператора внизу"):TEXT("Ожидаем оператора наверху"))+TEXT("   •   Q   Отпустить");
}
bool AFacilityState::BeaconUse(AFacilityController* C,int32 Op){
    auto* R=C?Cast<ACoopCharacter>(C->GetPawn()):nullptr;
    auto* PS=C?C->GetPlayerState<ACoopPlayerState>():nullptr;
    if(!R||!PS||!PS->Participates||!HasAuthority()||!InTown()||InCar(PS))return false;
    int32 Id=PS->GetPlayerId();
    int K=FHarbourWatch::StationAt(R->GetActorLocation());
    if(K<0||!R->GetCharacterMovement()->IsMovingOnGround())return false;
    const double Now=GetServerWorldTimeSeconds();
    if(Op==5){
        if(Beacon.Ready()){
            Beacon.Step=0;Beacon.Last=Now;Beacon.Clear();
        }else if(Id==Beacon.Lower||Id==Beacon.Upper){
            if(Id==Beacon.Lower)Beacon.Lower=-1;else Beacon.Upper=-1;
            Beacon.Sync=0.;
            if(Beacon.Upper<0&&Beacon.Lower<0)Beacon.Close=0.;
        }else return false;
        R->ShowInteraction(ECoopMotion::Idle,0.);
        ForceNetUpdate();return true;
    }
    if(Op!=0||Beacon.Ready())return false;
    if((K&3)!=Beacon.Bearing()){
        Beacon.Flash=K;Beacon.FlashEnd=Now+1.37;
        ForceNetUpdate();return true;
    }
    int32& Slot=K<4?Beacon.Lower:Beacon.Upper;
    if(Slot>=0||Id==Beacon.Lower||Id==Beacon.Upper)return true;
    Slot=Id;
    if(Beacon.Close<=Now)Beacon.Close=Now+12.;
    R->ShowInteraction(ECoopMotion::PanelHold,Now+.66);
    if(Beacon.Lower>=0&&Beacon.Upper>=0){
        Beacon.Sync=Now+1.323;Beacon.Close=Beacon.Sync+.412;
    }
    UE_LOG(LogTemp,Display,TEXT("CITY_FARO ack=%d bearing=%d level=%d step=%d"),Id,Beacon.Bearing(),K/4,Beacon.Step);
    ForceNetUpdate();return true;
}
void AFacilityState::BeaconStep(){
    const double Now=GetServerWorldTimeSeconds();
    if(Beacon.Flash>=0&&Now>=Beacon.FlashEnd){Beacon.Flash=-1;ForceNetUpdate();}
    if(Beacon.Lower<0&&Beacon.Upper<0)return;
    auto Active=[&](int32 Id,int32 K){
        if(Id==-1)return true;
        for(auto& A:PlayerArray)if(A&&A->GetPlayerId()==Id){
            auto* PS=Cast<ACoopPlayerState>(A);
            auto* R=PS?Cast<ACoopCharacter>(PS->GetPawn()):nullptr;
            return PS&&PS->Participates&&R&&!InCar(PS)&&R->GetCharacterMovement()->IsMovingOnGround()
                &&FHarbourWatch::StationAt(R->GetActorLocation())==K;
        }
        return false;
    };
    if(!Active(Beacon.Lower,Beacon.Bearing())||!Active(Beacon.Upper,Beacon.Bearing()+4)||Now>Beacon.Close){
        Beacon.Clear();ForceNetUpdate();return;
    }
    if(Beacon.Sync<=0.||Beacon.Sync>Now||Beacon.Lower<0||Beacon.Upper<0||Beacon.Lower==Beacon.Upper)return;
    Beacon.Clear();Beacon.Last=Now;Beacon.Flash=-1;++Beacon.Step;
    if(Beacon.Ready()&&!Beacon.Paid){Earnings+=25;Beacon.Paid=true;StoreCrew();}
    UE_LOG(LogTemp,Display,TEXT("CITY_FARO confirm=%d paid=%d earnings=%d"),Beacon.Step,Beacon.Paid,Earnings);
    ForceNetUpdate();
}

void AFacilityState::BeaconView(){
    if(GetNetMode()==NM_DedicatedServer)return;
    auto Load=[](const FString& Name){
        return LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Game/TimeGap/City/Models/SM_%s.SM_%s"),*Name,*Name));
    };
    if(!LampDrum){
        auto Make=[&](UStaticMesh* Shape,V P){
            auto* M=NewObject<UStaticMeshComponent>(this);
            M->SetMobility(EComponentMobility::Movable);M->SetStaticMesh(Shape);
            M->SetCollisionEnabled(ECollisionEnabled::NoCollision);M->SetCanEverAffectNavigation(false);
            M->SetGenerateOverlapEvents(false);M->SetWorldLocation(P);M->RegisterComponent();return M;
        };
        const V Axis=FHarbourWatch::Centre()+V(0.,0.,3657.5);
        LampDrum=Make(Load(TEXT("LighthouseLens")),Axis);
        LampBeam=Make(Load(TEXT("SweepBeam")),Axis);LampBeam->SetCastShadow(false);
        for(int K=0;K<4;++K)PilotColors.Add(Load(FString::Printf(TEXT("CompassMark%d"),K)));
        for(int K=0;K<8;++K){
            auto* M=Make(PilotColors[0],FHarbourWatch::Pad(K));M->SetCastShadow(false);M->SetCullDistance(18700.f);
            CompassMarks.Add(M);
        }
    }
    const double Now=GetServerWorldTimeSeconds();
    const bool Live=Beacon.Ready();
    const double Alpha=FMath::SmoothStep(0.,1.,(Now-Beacon.Last)/.981);
    const double Heading=Live?450.+90.*Alpha+FMath::Max(0.,Now-Beacon.Last-.981)*29.4:
        180.+Beacon.Step*90.-(Beacon.Step?90.*(1.-Alpha):0.);
    const auto Rotation=FRotator(0.,Heading,0.);
    LampDrum->SetWorldRotation(Rotation);
    LampBeam->SetVisibility(Live||Beacon.Sync>0.);
    LampBeam->SetWorldRotation(Rotation);
    for(int J=0;J<8;++J){
        const bool Matching=(J%4==Beacon.Bearing());
        const int Mode=Live?2:Beacon.Flash==J&&Now<Beacon.FlashEnd?3:Matching?((J<4?Beacon.Lower:Beacon.Upper)<0?1:2):0;
        auto* Mark=CompassMarks[J].Get();
        if(Mark->GetStaticMesh()!=PilotColors[Mode])Mark->SetStaticMesh(PilotColors[Mode]);
        const double Pulse=Mode==1?.985+.086*FMath::Sin(Now*4.33):1.;
        if(FMath::Abs(Mark->GetComponentScale().X-Pulse)>.001)Mark->SetWorldScale3D(V(Pulse));
    }
}

bool FHarbourWatch::OnFoot(V P,TArray<V>& Out)const{
    const V Delta=P-Centre();
    const double R=Delta.Size2D();
    if(R>2270.)return false;
    Out.Reset();
    if(Ready())return true;
    auto Circle=[&](double R0,double A,double Z){
        return Centre()+FRotator(0.,A,0.).Vector()*R0+V(0.,0.,Z);
    };
    double Start=Delta.Rotation().Yaw;
    const bool Above=P.Z>2840.;
    if(!Above&&R<1230.&&P.Z>148.){
        // Report the remaining spiral, distinguishing the two turns by the current elevation.
        const double Estimate=180.+720.*FMath::Clamp((P.Z-95.)/2851.,0.,1.);
        Start+=360.*FMath::RoundToInt((Estimate-Start)/360.);
        for(double A=Start+13.;A<911.;A+=13.)Out.Add(Circle(1028.,A,95.+(A-180.)*2851./720.));
        Out.Add(Circle(1028.,914.,2947.));
        Out.Add(Circle(642.,914.,2947.));
        Start=914.;
    }else if(Above&&R>827.){
        Out.Add(Circle(1028.,194.,2947.));
        Out.Add(Circle(642.,194.,2947.));
        Start=194.;
    }
    const bool Gallery=Above||(P.Z>148.&&R<1230.);
    const int Focus=Bearing()+(Gallery?4:0);
    if(StationAt(P)==Focus)return true;
    const double Sweep=FRotator::NormalizeAxis(Bearing()*90.-Start);
    const int Count=FMath::Max(1,FMath::CeilToInt(FMath::Abs(Sweep)/15.));
    for(int k=1;k<Count;++k)Out.Add(Circle(Gallery?642.:1355.,Start+Sweep*k/Count,Gallery?2947.:90.));
    Out.Add(Pad(Focus));
    return true;
}
