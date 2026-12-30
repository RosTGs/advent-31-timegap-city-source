#pragma once
#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "CrewBook.generated.h"

// Host-owned session-independent records. Codes belong to DA_City, identities and live actors stay in the round.
UCLASS()
class TIMEGAPCOOP_API UCrewBook : public USaveGame {
    GENERATED_BODY()
public:
    UPROPERTY(SaveGame) int32 Version=0;
    UPROPERTY(SaveGame) int64 Revision=0;
    UPROPERTY(SaveGame) TArray<FString> Addresses;
    UPROPERTY(SaveGame) int32 Tokens=0;
    UPROPERTY(SaveGame) int32 BestLoad=0;
    UPROPERTY(SaveGame) int32 Upgrades=0;
    UPROPERTY(SaveGame) int32 Deliveries=0;
    UPROPERTY(SaveGame) bool Lighthouse=false;
    UPROPERTY(SaveGame) int32 Showcase=0;
};
