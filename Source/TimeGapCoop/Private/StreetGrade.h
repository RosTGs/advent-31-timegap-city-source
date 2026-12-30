#pragma once
#include "Engine/World.h"

namespace StreetGrade
{
// The footpaths are stored as horizontal centre lines. Sample the built surface,
// including changes in section height at the clock garden and the arcade.
inline bool Ground(UWorld* W,const FVector& P,FVector& Contact)
{
    FHitResult Result;
    if(!W->LineTraceSingleByObjectType(Result,P+FVector(0,0,39.),P-FVector(0,0,37.),
       FCollisionObjectQueryParams(ECC_WorldStatic),FCollisionQueryParams(SCENE_QUERY_STAT(StreetFoot),false))||
       Result.ImpactNormal.Z<.79)return false;
    Contact=Result.ImpactPoint;
    return true;
}
}
