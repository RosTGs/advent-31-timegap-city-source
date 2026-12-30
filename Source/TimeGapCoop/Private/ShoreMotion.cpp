#include "RoomView.h"
#include "ToolGeometry.h"
#include "Pier.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"

namespace CoastFX
{
using V=FVector;
inline FName Slot(const TCHAR* Base,int I){return FName(Base,I+1);}
inline double Ease(double T){T=FMath::Clamp(T,0.,1.);return T*T*(3.-2.*T);}
inline V Centre(int Key){return V(1644.15,181.*((Key-1)%3-1),144.2+360.*((Key-1)/3+1));}
inline V Drift(int j){return V(1513.+184*j,689.*FMath::Sin(2.112*j+.29),12.);}
inline FLinearColor Vec(const V& P){return FLinearColor(float(P.X),float(P.Y),float(P.Z),1.f);}
}

void FRoomView::Mirror(){
    using CoastFX::Vec;
    const bool Glass=D.Id==45;
    auto* World=S.GetWorld();
    auto* PC=World->GetFirstPlayerController();
    if(!PC||!PC->IsLocalController())return;
    const double T=World->GetTimeSeconds();
    if(!S.QuayView){
        const TCHAR* Path=Glass?TEXT("/Game/TimeGap/City/Models/SM_CleanSheet.SM_CleanSheet"):TEXT("/Game/TimeGap/City/Models/SM_TwilightPool.SM_TwilightPool");
        auto* Shape=LoadObject<UStaticMesh>(nullptr,Path);
        if(!Shape)return;
        auto* Target=NewObject<UTextureRenderTarget2D>(&S);S.QuayTarget=Target;
        Target->ClearColor=FLinearColor(.071f,.168f,.299f);
        Target->RenderTargetFormat=RTF_RGBA16f;
        Target->InitAutoFormat(Glass?1024:1280,Glass?1024:720);
        Target->UpdateResourceImmediate();
        auto* Mesh=NewObject<UStaticMeshComponent>(&S);S.QuayPane=Mesh;
        Mesh->SetMobility(EComponentMobility::Movable);
        Mesh->SetStaticMesh(Shape);Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->SetCanEverAffectNavigation(false);Mesh->SetCastShadow(false);
        Mesh->SetWorldTransform(FTransform(FRotator(0,Heading,0),B.World({Glass?1648.7:0.,0.,0.})));
        Mesh->RegisterComponent();
        if(auto* Paint=Mesh->CreateDynamicMaterialInstance(0))Paint->SetTextureParameterValue(TEXT("Panel"),Target);
        auto* Lens=NewObject<USceneCaptureComponent2D>(&S);S.QuayView=Lens;
        Lens->TextureTarget=Target;
        Lens->CaptureSource=SCS_SceneColorHDR;
        Lens->bCaptureEveryFrame=false;Lens->bCaptureOnMovement=false;
        Lens->ShowFlags.SetMotionBlur(false);Lens->ShowFlags.SetDynamicShadows(false);
        Lens->ShowFlags.SetScreenSpaceReflections(false);
        Lens->HideComponent(Mesh);
        Lens->bOverride_CustomNearClippingPlane=true;
        Lens->RegisterComponent();
    }
    auto* Mirror=S.QuayPane.Get();
    auto* Lens=S.QuayView.Get();
    const double Pause=Glass?.038:.072;
    if(T<S.QuayTime||!Mirror||!Lens)return;
    if(S.QuayTime>=0&&!Mirror->WasRecentlyRendered(.37f))return;
    V Eye;FRotator Gaze;PC->GetPlayerViewPoint(Eye,Gaze);
    const V Local=B.Local(Eye);
    if(Local.Size2D()>10800.)return;
    V Virtual,Origin;
    FRotator View;
    if(Glass){
        // Perpendicular capture. Its near clip coincides with the far side of the pane.
        // This keeps the tower shell behind the camera plane and the riders in front.
        const double Dist=FMath::Max(111.,1648.7-Local.X);
        Virtual=V(1648.7+Dist,Local.Y,Local.Z);
        Origin=Virtual;
        View=FRotator(0,Heading+180.,0.);
        Lens->CustomNearClippingPlane=Dist+9.;
        Lens->FOVAngle=121.f;
    }else{
        // The surface camera looks along the reflection of the local view. Its reference
        // origin is raised to the water line so quay foundations stay below the horizon.
        Virtual=V(Local.X,Local.Y,-FMath::Max(122.,Local.Z)+20.2);
        Origin=V(Local.X,Local.Y,24.);
        const V Aim=V(2882.,0.,117.)-Local;
        const double Yaw=Heading+Aim.Rotation().Yaw;
        View=FRotator(13.491,Yaw,0.);
        Lens->CustomNearClippingPlane=33.f;
        Lens->FOVAngle=104.77f;
    }
    auto* Paint=Cast<UMaterialInstanceDynamic>(Mirror->GetMaterial(0));
    if(Paint){
        const double K=.5/FMath::Tan(FMath::DegreesToRadians(Lens->FOVAngle*.5));
        const auto Axes=FRotationMatrix(View);
        Paint->SetVectorParameterValue(TEXT("PlaneEye"),Vec(B.World(Virtual)));
        Paint->SetVectorParameterValue(TEXT("Fw"),Vec(Axes.GetUnitAxis(EAxis::X)));
        Paint->SetVectorParameterValue(TEXT("Tx"),Vec(Axes.GetUnitAxis(EAxis::Y)*K));
        Paint->SetVectorParameterValue(TEXT("Ty"),Vec(Axes.GetUnitAxis(EAxis::Z)*(-K*(Glass?1.:16./9.))));
    }
    Lens->SetWorldLocationAndRotation(B.World(Origin),View);
    Lens->CaptureScene();
    S.QuayTime=T+Pause;
}

void FRoomView::Shoreside(){
    using CoastFX::Slot;
    auto Save=[&](FName K,UStaticMeshComponent* C){if(C)S.Fixtures.Add(K,C);return C;};
    if(D.Id==45){
        const auto Across=FRotator(0.,Heading,0.).RotateVector(V::RightVector);
        for(int K=1;K<=12;++K){
            if(D.Marks[K]==1)continue;
            const V P=CoastFX::Centre(K)+V(2.65,0.,0.);
            auto* Cover=Save(Slot(TEXT("Dull"),K),At("WindowSilt",P));
            if(Cover){
                Cover->SetCastShadow(false);
                if(auto* Mud=Cover->CreateDynamicMaterialInstance(0))Mud->SetVectorParameterValue(TEXT("Across"),CoastFX::Vec(Across));
            }
        }
        for(const auto& Gear:S.Implements){
            if(!Gear.Key||!Gear.Key->GetAttachParent())continue;
            const auto* R=Cast<APawn>(Gear.Key->GetAttachParent()->GetOwner());
            if(!R||!R->GetPlayerState())continue;
            const int UID=R->GetPlayerState()->GetPlayerId();
            auto* Shaft=Save(Slot(TEXT("Pole"),UID),At("WindowTine",V::ZeroVector));
            auto* Blade=Save(Slot(TEXT("Tine"),UID),At("Squeegee",V::ZeroVector));
            auto* Foam=Save(Slot(TEXT("BladeFoam"),UID),At("WipeFoam",V::ZeroVector));
            if(Shaft)Shaft->SetLightingChannels(true,true,false);
            if(Blade)Blade->SetLightingChannels(true,true,false);
            if(Foam){Foam->SetVisibility(false);Foam->SetCastShadow(false);}
        }
        for(int j=0;j<5;++j){
            const double H=S.DeckHeight();
            auto* Dial=At(j<=D.Stage?"WeightDot":"Finder",{1467.,-356.+j*11.7,H+138.},0,V(.417));
            if(Dial&&S.LiftDeck){
                Dial->AttachToComponent(S.LiftDeck,FAttachmentTransformRules::KeepWorldTransform);
            }
        }
        if(D.Stage>0)Mark({953.,-371.,9.},D.Speed==0,D.Marks[20]>0,1.09f);
        return;
    }
    for(int j=0;j<14;++j){
        const V Q=CoastFX::Drift(j);
        Save(Slot(TEXT("Ripple"),j),At("TideHalo",Q,j*37.,V(.942)));
        Save(Slot(TEXT("Gem"),j),At("Catch",Q,0.,V(.597)));
    }
    for(int j=0;j<D.Stock;++j)At("CatchLight",{757.2,-655.4+24.8*(j-2.5),78.6});
    if(D.Owner>=0||Tide::Scooping(D,S.GetServerWorldTimeSeconds())){
        Save("Shoal",At("Swirl",{1810.,-116.,12.}));
        Save("Drip",At("Drops",{1810.,-116.,19.}));
    }
}

void FRoomView::ShoreStep(float Delta){
    using CoastFX::Slot;
    using CoastFX::Ease;
    const double Now=S.GetServerWorldTimeSeconds();
    auto Mesh=[&](const TCHAR* n,int j){return S.Fixtures.FindRef(Slot(n,j));};
    if(D.Id==45){
        for(auto& Gear:S.Implements){
            auto* Tool=Gear.Key;
            if(!Tool||!Tool->GetAttachParent())continue;
            auto* R=Cast<APawn>(Tool->GetAttachParent()->GetOwner());
            if(!R||!R->GetPlayerState())continue;
            const int User=R->GetPlayerState()->GetPlayerId();
            auto* Blade=Mesh(TEXT("Tine"),User);
            auto* Foam=Mesh(TEXT("BladeFoam"),User);
            auto* Pole=Mesh(TEXT("Pole"),User);
            if(!Blade||!Foam||!Pole)continue;
            const auto* Job=D.Pickups.FindByPredicate([User](const FMaterialPickup& Stroke){return Stroke.User==User;});
            FRotator Rot=R->GetActorRotation();
            const auto Rest=Tool->GetComponentTransform();
            V End=Rest.TransformPosition({50.1,0.,30.7});
            Foam->SetVisibility(Job!=nullptr);
            if(Job){
                const int K=Job->Key;
                const double T=FMath::Clamp(1.-(Job->End-Now)/.861,0.,1.);
                const double A=Ease((T-.015)/.407);
                const double B1=Ease((T-.563)/.41);
                const double Across=Ease((T-.414)/.156);
                const double Y0=-40.05+80.1*Across;
                const double Height=140.7-281.4*(A-B1);
                V Tip=CoastFX::Centre(K)+V(0.,Y0,Height);
                End=B.World(Tip);
                Rot=FRotator(0.,Heading,0.);
                Foam->SetWorldTransform(FTransform(Rot,B.World(Tip+V(-.621,-Y0*.92,-4.)),V(.89,1.046,.941)));
                const V Palm(19.85+5.91*FMath::Sin(T*UE_PI),23.76+Y0*.067,28.26+Height*.077);
                const V Local=R->GetActorTransform().InverseTransformPosition(End);
                FRotator Aim=(Local-Palm).Rotation();
                Aim.Pitch-=53.42;
                const V O=Palm-Aim.RotateVector(V(-1.,0.,-23.)*Gear.Value.GetScale3D());
                Tool->SetRelativeLocationAndRotation(O,Aim);
                if(auto* Cover=Mesh(TEXT("Dull"),K)){
                    if(auto* Mud=Cast<UMaterialInstanceDynamic>(Cover->GetMaterial(0)))Mud->SetScalarParameterValue(TEXT("Progress"),T);
                }
            }
            Blade->SetWorldLocationAndRotation(End,Rot);
            const V A=Tool->GetComponentTransform().TransformPosition({19.9,0.,3.4});
            const V Z=Blade->GetComponentTransform().TransformPosition({-12.6,0.,-1.1});
            const V Direction=Z-A;
            Pole->SetWorldTransform(FTransform(Direction.Rotation(),A,V(FMath::Max(Direction.Size()*.01,.001),1.,1.)));
        }
        return;
    }
    for(int j=0;j<14;++j){
        const double Time=Now*(.936+.137*(j%6))+j*2.38;
        const V Q=CoastFX::Drift(j)+V(18.*FMath::Cos(Time),26.*FMath::Sin(Time*.877),0.);
        const double Scale=.43+.208*(.5+.5*FMath::Cos(j*17.467));
        if(auto* Glow=Mesh(TEXT("Gem"),j)){
            const V P=Q+V(0.,0.,Scale*53.+8.81*FMath::Cos(Time*1.9));
            Glow->SetWorldTransform(FTransform(FRotator(0.,Heading+Time*39.,0.),B.World(P),V(Scale)));
        }
        if(auto* Wake=Mesh(TEXT("Ripple"),j)){
            const double Size=1.33+.247*FMath::Sin(Time*1.312);
            Wake->SetWorldTransform(FTransform(FRotator(0.,Heading-Time*37.,0.),B.World(Q),V(Size)));
        }
    }
    if(S.TideDisplay.Prism){
        const V Goal=B.Local(S.TideDisplay.Prism->GetComponentLocation());
        const bool Haul=Tide::Scooping(D,Now);
        const double P=Haul?1.-(D.Next-Now)/Tide::Haul:FMath::SmoothStep(D.Next,D.DoorTime,Now);
        if(auto* Wave=S.Fixtures.FindRef("Shoal")){
            Wave->SetVisibility(Goal.X>1204.);
            Wave->SetWorldTransform(FTransform(FRotator(0.,Heading+35.*Now,0.),B.World({Goal.X,Goal.Y,13.}),V(.224+.551*P)));
        }
        if(auto* Dew=S.Fixtures.FindRef("Drip")){
            Dew->SetVisibility(P<.85&&Goal.X>1204.);
            Dew->SetWorldTransform(FTransform(FRotator(0.,Heading+347.*P,0.),B.World({Goal.X,Goal.Y,22.+344.*P*(1.-P)}),V(1.14+.86*P)));
        }
    }
}
