#pragma once
#include "CoreMinimal.h"

#if WITH_EDITOR && !UE_BUILD_SHIPPING
namespace CityFrames {
    void Capture(const FString& Name,bool IncludeHUD,bool Still=false);
    void Flush();
}
#endif
