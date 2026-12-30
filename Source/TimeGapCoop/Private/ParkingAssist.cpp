#include "CityCar.h"
#include "Facility.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/BoxComponent.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "RHIGlobals.h"

namespace {
constexpr double TailX=170.,LensZ=167.,Tilt=26.,LensDegrees=113.;
constexpr int Width=512,Height=216;
constexpr float Scan=600.f;
}
float ACityCar::AxleDegrees()const{
    return Motion.Steer*FMath::Lerp(34.f,13.f,FMath::Min(1.f,FMath::Abs(Motion.Speed)/1550.f));
}
// Return normalised mirrored UV for a rear corner, assuming the current steering lock is held.
FVector2D ACityCar::ParkingGuide(const double Run,const double Side)const{
    const double K=ParkingCurvature,Rad=-K*Run;
    const double X=FMath::Abs(K)<1.e-7?-Run:FMath::Sin(Rad)/K;
    const double Y=FMath::Abs(K)<1.e-7?0.:(1.-FMath::Cos(Rad))/K;
    const FVector Corner=FVector(X,Y,0)+FRotator(0,FMath::RadiansToDegrees(Rad),0).RotateVector(FVector(-177.,Side,0));
    const auto P=FRotator(-Tilt,180.,0).UnrotateVector(Corner-FVector(-TailX,0,LensZ));
    if(P.X<5.)return {-1.,-1.};
    const double Inv=.5/(P.X*FMath::Tan(FMath::DegreesToRadians(LensDegrees*.5)));
    return {.5-P.Y*Inv,.5-P.Z*Inv*Width/Height};
}
void ACityCar::UpdateParkingView(){
    if(GetNetMode()==NM_DedicatedServer||GUsingNullRHI)return;
    UWorld* World=GetWorld();
    auto* PC=Cast<AFacilityController>(World->GetFirstPlayerController());
    const double Now=World->GetTimeSeconds();
    if(!PC||!PC->IsLocalController()||SeatIndex(PC->PlayerState)!=0||PC->MapOpen||Motion.Speed>10.f){
        ParkingActive=false;ShowParkingUntil=-100.;return;
    }
    if(Motion.Speed<-29.f||Motion.CrewBrake)ShowParkingUntil=Now+.82;
    const bool WasActive=ParkingActive;
    ParkingActive=Now<ShowParkingUntil;
    if(!ParkingActive||(WasActive&&Now-LastCaptureAt<.05))return;
    if(!TailCamera){
        ParkingView=NewObject<UTextureRenderTarget2D>(this);
        ParkingView->ClearColor=FLinearColor::Black;
        ParkingView->InitCustomFormat(Width,Height,PF_B8G8R8A8,false);
        ParkingView->UpdateResourceImmediate(true);
        TailCamera=NewObject<USceneCaptureComponent2D>(this);
        TailCamera->SetupAttachment(Hull);
        TailCamera->TextureTarget=ParkingView;
        TailCamera->CaptureSource=SCS_FinalColorLDR;
        TailCamera->FOVAngle=LensDegrees;
        TailCamera->HiddenActors.Add(this);
        TailCamera->bCaptureEveryFrame=false;
        TailCamera->bCaptureOnMovement=false;
        TailCamera->bAlwaysPersistRenderingState=true;
        TailCamera->ShowFlags.SetMotionBlur(false);
        TailCamera->ShowFlags.SetTemporalAA(false);
        TailCamera->ShowFlags.SetBloom(false);
        TailCamera->ShowFlags.SetScreenSpaceReflections(false);
        TailCamera->LODDistanceFactor=2.f;
        TailCamera->MaxViewDistanceOverride=10000.f;
        TailCamera->RegisterComponent();
    }
    const FRotator Road(RoadPitch,0,RoadRoll);
    TailCamera->SetRelativeLocationAndRotation(Road.RotateVector({-TailX,0.,LensZ-105.}),
        Road.Quaternion()*FRotator(-Tilt,180.,0.).Quaternion());
    TailCamera->bCameraCutThisFrame=!WasActive;
    TailCamera->CaptureSceneDeferred();
    LastCaptureAt=Now;
    ++ParkingFrames;
    ParkingCurvature=FMath::Tan(FMath::DegreesToRadians(AxleDegrees()))/232.2;
    // Short straight sweep measures current clearance directly behind the bumper.
    const FQuat Frame=GetActorQuat()*Road.Quaternion();
    const auto Start=GetActorLocation()+Frame.RotateVector({-173.,0.,-25.});
    FHitResult Contact;
    FCollisionQueryParams Q(SCENE_QUERY_STAT(CityParkDistance),false,this);
    const bool Hit=World->SweepSingleByChannel(Contact,Start,Start-Frame.GetForwardVector()*Scan,
        Frame,ECC_WorldDynamic,FCollisionShape::MakeBox(FVector(4.,96.,59.)),Q);
    RearGapCm=Hit?FMath::Max(0.f,Contact.Distance):Scan;
}
