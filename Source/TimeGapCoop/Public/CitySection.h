#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CitySection.generated.h"

UCLASS()
class TIMEGAPCOOP_API ACitySection : public AActor {
    GENERATED_BODY()
public:
    ACitySection();
    UFUNCTION(BlueprintPure,Category="City") static FVector InspectMesh(class UStaticMesh* Mesh);
    UFUNCTION(BlueprintCallable,Category="City") static bool SurfaceMesh(UStaticMesh* Mesh);
    UPROPERTY(EditAnywhere,BlueprintReadOnly,Category="City") FString Section;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="City") int32 Instances=0;
    UFUNCTION(BlueprintCallable,CallInEditor,Category="City") int32 Assemble();
};
