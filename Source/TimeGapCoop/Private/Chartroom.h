#pragma once
#include "CoreMinimal.h"

namespace Chartroom {
inline bool Close(FVector P) {
    return P.Z>=0.&&P.Z<210.&&FMath::Abs(P.X+615.)<328.&&FMath::Abs(P.Y-945.)<328.;
}
inline FVector Mark(FVector Address) {
    return FVector(-615.+(2800.-Address.X)*.00333,945.+(10950.-Address.Y)*.00333,92.6);
}
}
