#pragma once
#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "CityFinish.generated.h"

// Per-vertex unit paint masks baked from the bind pose. The source robots and animation graphs stay shared.
USTRUCT()
struct FCityPanelMask {
    GENERATED_BODY()
    UPROPERTY() TArray<FColor> Mask;
};

UCLASS()
class TIMEGAPCOOP_API UCityFinish : public UDataAsset {
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere,Category="Fleet") TObjectPtr<class UTexture2D> Face;
    UPROPERTY(EditAnywhere,Category="Fleet") TObjectPtr<class UMaterialInterface> Surface;
    UPROPERTY(EditAnywhere,Category="Fleet") TObjectPtr<class USkeletalMesh> Unit;
    UPROPERTY(EditAnywhere,Category="Fleet") FLinearColor Tint;
    UPROPERTY(EditAnywhere,Category="Fleet") FLinearColor Edge;
    UPROPERTY(EditAnywhere,Category="Fleet") int32 Index=0;
    UPROPERTY() TArray<FCityPanelMask> Levels;
    UFUNCTION(BlueprintCallable,Category="Fleet") int32 Paint();
    bool Dress(class USkinnedMeshComponent& Skin)const;
};
