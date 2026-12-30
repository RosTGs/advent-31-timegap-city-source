#pragma once
#if WITH_EDITOR && !UE_BUILD_SHIPPING
#include "BeltStudy.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace FootStudy {
inline void Observe(ACoopCharacter* Robot,int Model,const FString& Path,const FString& Note){
    auto* Body=Robot?Robot->FindComponentByClass<UCityRig>():nullptr;
    if(!Body||!Body->GetSkinnedAsset())return;
    TArray<FFinalSkinVertex> Skin;
    Body->GetCPUSkinnedVertices(Skin,0);
    const auto* Data=Body->GetSkeletalMeshRenderData();
    if(!Data||Data->LODRenderData.IsEmpty())return;
    const auto& LOD=Data->LODRenderData[0];
    const auto* Weights=LOD.GetSkinWeightVertexBuffer();
    if(!Weights||Skin.Num()!=int(Weights->GetNumVertices()))return;
    const auto* Asset=Cast<USkeletalMesh>(Body->GetSkinnedAsset());
    const auto& Ref=Asset->GetRefSkeleton();
    const auto Actor=Robot->GetActorTransform();
    const auto Space=Body->GetComponentTransform();
    const double Ground=Robot->GetCharacterMovement()->CurrentFloor.HitResult.ImpactPoint.Z;
    const double BaseZ=Ground-Actor.GetLocation().Z;
    FString Out;
    for(int Side=0;Side<=1;Side++){
        const auto Foot=Body->GetBoneIndex(Side?"foot_r":"foot_l"),Toe=Body->GetBoneIndex(Side?"ball_r":"ball_l");
        const auto Ankle=Body->GetBoneTransform(Foot),Ball=Body->GetBoneTransform(Toe);
        int Count=0;
        double Low=1000.;
        for(const auto& Section:LOD.RenderSections){
            for(uint32 I=Section.BaseVertexIndex;I<Section.BaseVertexIndex+Section.NumVertices&&I<Weights->GetNumVertices();I++){
                const auto World=Space.TransformPosition(FVector(Skin[I].Position));
                const auto Local=Actor.InverseTransformPosition(World);
                if(Local.Z>BaseZ+19.34)continue;
                uint32 Total=0,Plate=0,Tip=0;
                for(uint32 J=0;J<Weights->GetMaxBoneInfluences();++J){
                    const auto W=Weights->GetBoneWeight(I,J);
                    if(!W)continue;
                    const int Map=Weights->GetBoneIndex(I,J);
                    if(!Section.BoneMap.IsValidIndex(Map))continue;
                    const auto Index=Section.BoneMap[Map];
                    Total+=W;
                    if(Foot==Index)Plate+=W;
                    else if(Toe==Index||Ref.GetParentIndex(Index)==Toe)Tip+=W;
                }
                if(Total==0||(Plate+Tip)*2<Total)continue;
                const auto A=Ankle.InverseTransformPosition(World),B=Ball.InverseTransformPosition(World);
                Low=FMath::Min(Low,World.Z-Ground);
                Out+=FString::Printf(TEXT("%d\t%.5f\t%.4f\t%.4f\t%.4f\t%.4f\t%.4f\t%.4f\t%.4f\t%.4f\t%.4f\n"),
                    Side,double(Tip)/(Plate+Tip),Local.X,Local.Y,World.Z-Ground,A.X,A.Y,A.Z,B.X,B.Y,B.Z);
                Count++;
            }
        }
        UE_LOG(LogTemp,Display,TEXT("CITY_SOLE mesh=%s k=%d side=%d vertices=%d ball=%.4f ankle=%.4f low=%.4f plane=%.3f"),
            *Asset->GetName(),Model,Side,Count,Ball.GetLocation().Z-Ground,Ankle.GetLocation().Z-Ground,Low,Ground);
    }
    if(Out.Len())FFileHelper::SaveStringToFile(Out,*(Path/(Note+TEXT(".tsv"))),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
}
}
#endif
