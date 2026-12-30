#pragma once
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
namespace ArcAssets {
inline UStaticMesh* Mesh(FString Name){
    if(!Name.Contains(TEXT("/"))) return LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"),*Name,*Name));
    FString Folder,Label;
    Name.Split(TEXT("/"),&Folder,&Label);
    return LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Game/TimeGap/Environment/ComplexKit/%s/SM_TG_%s.SM_TG_%s"),*Folder,*Label,*Label));
}
inline UMaterialInterface* Mat(FString Name){
    if(Name.IsEmpty())return nullptr;
    if(Name.StartsWith(TEXT("Arc"))) return LoadObject<UMaterialInterface>(nullptr,*FString::Printf(TEXT("/Game/TimeGap/Facility/%s.%s"),*Name,*Name));
    return LoadObject<UMaterialInterface>(nullptr,*FString::Printf(TEXT("/Game/TimeGap/Coop/WorkshopEnvironment/Hangar/M_Hangar%s.M_Hangar%s"),*Name,*Name));
}
}
