#pragma once
#include "Facility.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"

struct FRoomView {
    using V=FVector;
    AFacilityState& S;
    FRunData& D;
    const FFacilityBay& B;
    const double L,Y,Heading;
    explicit FRoomView(AFacilityState& Scene) : S(Scene),D(S.D),B(S.Bay()),L(B.Size.X*100),Y(B.Size.Y*50),Heading(B.Heading){}
    APawn* Player(int32 Id);
    UStaticMeshComponent* At(const FString& Name,V Point,double Yaw=0,V Scale=V(1),bool Solid=false,double Pitch=0,double Roll=0);
    UStaticMeshComponent* Box(V Point,V Dim,double Yaw=0,bool IgnoreCamera=false);
    UStaticMeshComponent* Hand(int32 Owner,const FString& Key,V Offset={60,0,8},double Yaw=0,double Scale=1,double Pitch=0);
    UTextRenderComponent* Print(V Point,const FString& Text,float H=34.,double Yaw=180,FColor Color=FColor(255,218,122));
    UPointLightComponent* Lamp(V Point,FColor Color,float Lumens=24,float Radius=340);
    void Spin(UStaticMeshComponent* C,FRotator Speed);
    void Mark(V Point,bool Live=true,bool Done=false,float Scale=1.f);
    void Equip(const FString& Key,V Location,double Pitch=0,double Scale=1,bool Backpack=false);
    void PositionTool(ACoopCharacter* Robot,UStaticMeshComponent* Tool,const FTransform& Rest,double Now);
    void IndexTable();
    void UpdateTable();
    void Campus();
    void Physics();
    void Support();
    void Contracts();
    void Workshop();
    void Collection();
    void Botanic();
    void Nature();
    void GardenSet();
    void GardenStep(float Delta);
    void Restoration();
    void RestoreStep(float Delta);
    void Harbour();
    void Mirror();
    void Shoreside();
    void ShoreStep(float Delta);
};
