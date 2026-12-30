#pragma once
#if WITH_EDITOR && !UE_BUILD_SHIPPING
#include "Rendering/SkeletalMeshRenderData.h"
#include "Rendering/SkeletalMeshLODRenderData.h"
#include "Rendering/SkinWeightVertexBuffer.h"
#include "SkeletalRenderPublic.h"
#include "Engine/SkeletalMesh.h"
#include "CityRig.h"
#include "CityCar.h"

namespace BeltStudy {
inline void Sample(UCityRig* Body,ACityCar* Coach,int Seat,int Model,const FString& Proof){
    const auto Chair=Coach->Carriage->GetComponentTransform();
    const auto Origin=Coach->RiderPoint(Seat);
    auto OnSeat=[&](FVector Vtx){return Chair.InverseTransformPosition(Vtx)-Origin;};
    TArray<FFinalSkinVertex> Skin;
    Body->GetCPUSkinnedVertices(Skin,0);
    auto* Data=Body->GetSkeletalMeshRenderData();
    if(!Data||Data->LODRenderData.IsEmpty())return;
    const auto& LOD=Data->LODRenderData[0];
    const auto* Weights=LOD.GetSkinWeightVertexBuffer();
    if(!Weights||Skin.Num()!=int(Weights->GetNumVertices()))return;
    TArray<uint32> Indices;
    LOD.MultiSizeIndexContainer.GetIndexBuffer(Indices);
    const auto* Asset=Cast<USkeletalMesh>(Body->GetSkinnedAsset());
    if(!Asset)return;
    const auto& Ref=Asset->GetRefSkeleton();
    TArray<FVector> P;
    P.Reserve(Skin.Num());
    for(const auto& Vtx:Skin)P.Add(OnSeat(Body->GetComponentTransform().TransformPosition(FVector(Vtx.Position))));
    TBitArray<> Torso(false,Skin.Num());
    for(const auto& Section:LOD.RenderSections){
        TArray<bool> Mask;
        for(auto Id:Section.BoneMap){
            const auto Key=Ref.GetBoneName(Id).ToString();
            Mask.Add(Key==TEXT("pelvis")||Key.StartsWith(TEXT("spine"))||Key.StartsWith(TEXT("clavicle")));
        }
        for(uint32 I=Section.BaseVertexIndex;I<Section.BaseVertexIndex+Section.NumVertices&&I<Weights->GetNumVertices();I++){
            uint32 Sum=0,Keep=0;
            for(uint32 J=0;J<Weights->GetMaxBoneInfluences();J++){
                const auto Weight=Weights->GetBoneWeight(I,J);
                if(!Weight)continue;
                const int Local=Weights->GetBoneIndex(I,J);
                Sum+=Weight;
                if(Mask.IsValidIndex(Local)&&Mask[Local])Keep+=Weight;
            }
            Torso[I]=Sum>0&&Keep*2>=Sum;
        }
    }
    double Depth[70][65];
    for(auto& Row:Depth)for(auto& T:Row)T=-99.;
    int Triangles=0;
    for(int I=0;I+2<Indices.Num();I+=3){
        const int A=Indices[I],B=Indices[I+1],C=Indices[I+2];
        if(!P.IsValidIndex(A)||!P.IsValidIndex(B)||!P.IsValidIndex(C)||!Torso[A]||!Torso[B]||!Torso[C])continue;
        const auto Base=P[A],U=P[B]-Base,V=P[C]-Base;
        const double D=U.Y*V.Z-U.Z*V.Y;
        if(FMath::Abs(D)<1.e-7)continue;
        ++Triangles;
        const int FirstY=FMath::Max(-32,FMath::CeilToInt(FMath::Min3(P[A].Y,P[B].Y,P[C].Y)));
        const int EndY=FMath::Min(32,FMath::FloorToInt(FMath::Max3(P[A].Y,P[B].Y,P[C].Y)));
        const int FirstZ=FMath::Max(10,FMath::CeilToInt(FMath::Min3(P[A].Z,P[B].Z,P[C].Z)));
        const int EndZ=FMath::Min(79,FMath::FloorToInt(FMath::Max3(P[A].Z,P[B].Z,P[C].Z)));
        for(int Z=FirstZ;Z<=EndZ;Z++){
            for(int Y=FirstY;Y<=EndY;Y++){
                const double DY=Y-Base.Y,DZ=Z-Base.Z;
                const double S=(DY*V.Z-DZ*V.Y)/D,T=(U.Y*DZ-U.Z*DY)/D;
                if(S<0.||T<0.||S+T>1.)continue;
                const double X=Base.X+S*U.X+T*V.X;
                auto& Front=Depth[Z-10][Y+32];
                Front=FMath::Max(Front,X);
            }
        }
    }
    FString Lines;
    for(auto& Row:Depth){
        for(double X:Row)Lines+=FString::Printf(TEXT("%.2f "),X);
        Lines+=TEXT("\n");
    }
    UE_LOG(LogTemp,Display,TEXT("CITY_TRACE_BELT chair=%d model=%d vertices=%d triangles=%d"),Seat,Model,Skin.Num(),Triangles);
    if(Triangles>0)FFileHelper::SaveStringToFile(Lines,*(Proof/FString::Printf(TEXT("Belt%02d_%d.txt"),Model,Seat)),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
}
}
#endif
