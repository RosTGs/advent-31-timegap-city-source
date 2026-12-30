#include "CityFinish.h"
#include "CityRig.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "Rendering/SkeletalMeshLODRenderData.h"
#include "Rendering/SkinWeightVertexBuffer.h"

#if WITH_EDITOR
namespace {
struct FBindPanel {
    double Body=0.,Lining=0.;
    FVector Base=FVector::ZeroVector,Ray=FVector::ZeroVector;
};
}
#endif

int32 UCityFinish::Paint(){
#if WITH_EDITOR
    if(!Unit||!Face||!Surface||Index<0||Index>=10)return -1;
    auto* R=Unit->GetResourceForRendering();
    if(!R||!R->LODRenderData.Num())return -2;
    const auto& Ref=Unit->GetRefSkeleton();
    const auto& Bind=Ref.GetRefBonePose();
    TArray<FTransform> Pose;
    TArray<FBindPanel> Zones;
    for(int j=0;j<Bind.Num();j++){
        const int Ancestor=Ref.GetParentIndex(j);
        Pose.Add(Ancestor==INDEX_NONE?Bind[j]:Bind[j]*Pose[Ancestor]);
    }
    auto Map=[&](const FString& Joint,double PaintStrength,double Stripe,const FString& Next=TEXT("")){
        const int Id=Ref.FindBoneIndex(*Joint),Tip=Ref.FindBoneIndex(*Next);
        if(!Zones.IsValidIndex(Id))return;
        auto& Part=Zones[Id];
        Part.Body=PaintStrength;Part.Lining=Stripe;Part.Base=Pose[Id].GetLocation();
        if(Pose.IsValidIndex(Tip)){
            const auto Axis=Pose[Tip].GetLocation()-Part.Base;
            Part.Ray=Axis/FMath::Max(1.,Axis.SizeSquared());
        }
    };
    Zones.SetNum(Pose.Num());
    for(auto suffix:{FString("_l"),FString("_r")}){
        Map(TEXT("clavicle")+suffix,.78,0);
        Map(TEXT("upperarm")+suffix,Index==0?.09:.66,.94,TEXT("lowerarm")+suffix);
        Map(TEXT("lowerarm")+suffix,Index==0?.06:.91,.82,TEXT("hand")+suffix);
        Map(TEXT("hand")+suffix,.164,0);
        Map(TEXT("thigh")+suffix,Index==0?.036:.44,.34,TEXT("calf")+suffix);
        Map(TEXT("calf")+suffix,Index==0?.10:.91,.97,TEXT("foot")+suffix);
        Map(TEXT("foot")+suffix,.40,0.);
        Map(TEXT("ball")+suffix,.33,0.);
    }
    Map(TEXT("pelvis"),.194,0);
    for(auto* k:{TEXT("spine_01"),TEXT("spine_02"),TEXT("spine_03"),TEXT("spine_04"),TEXT("spine_05")})
        Map(k,Index==0?.018:Index%3==2?.64:.923,0);
    Modify();Levels.Reset();
    int32 Count=0;
    for(int lod=0;lod<R->LODRenderData.Num();lod++){
        const auto& LOD=R->LODRenderData[lod];
        const auto& POS=LOD.StaticVertexBuffers.PositionVertexBuffer;
        const auto* W=LOD.GetSkinWeightVertexBuffer();
        if(!W||!W->GetNumVertices()||W->GetNumVertices()!=POS.GetNumVertices())return -3;
        auto& Output=Levels.AddDefaulted_GetRef().Mask;
        Output.Init(FColor::Black,W->GetNumVertices());
        int32 Coated=0;
        for(const auto& Section:LOD.RenderSections){
            TArray<FBindPanel> Part;
            for(int Id:Section.BoneMap)Part.Add(Zones.IsValidIndex(Id)?Zones[Id]:FBindPanel{});
            for(uint32 i=Section.BaseVertexIndex;i<Section.BaseVertexIndex+Section.NumVertices&&i<W->GetNumVertices();i++){
                double All=0.,Colour=0.,EdgeWeight=0.,Along=0.;
                const FVector P(POS.VertexPosition(i));
                for(uint32 j=0;j<W->GetMaxBoneInfluences();j++){
                    const double Weight=W->GetBoneWeight(i,j);
                    if(Weight==0)continue;
                    const int n=W->GetBoneIndex(i,j);
                    if(!Part.IsValidIndex(n))continue;
                    const auto& Bit=Part[n];
                    All+=Weight;Colour+=Bit.Body*Weight;
                    EdgeWeight+=Bit.Lining*Weight;
                    Along+=Bit.Lining*Weight*FMath::Clamp(FVector::DotProduct(P-Bit.Base,Bit.Ray),0.,1.);
                }
                if(All<1)continue;
                auto Byte=[](double v){return uint8(FMath::Clamp(FMath::RoundToInt(v*255.),0,255));};
                Output[i]=FColor(Byte(Colour/All),Byte(EdgeWeight/All),Byte(Along/FMath::Max(1.,EdgeWeight)),255);
                if(Output[i].R>4)Coated++;
            }
        }
        if(Coated<Output.Num()*.12)return -4;
        UE_LOG(LogTemp,Display,TEXT("CITY_CERAMIC unit=%d lod=%d vertices=%d coloured=%d"),Index+1,lod,Output.Num(),Coated);
        Count+=Output.Num();
    }
    MarkPackageDirty();return Count;
#else
    return 0;
#endif
}
bool UCityFinish::Dress(USkinnedMeshComponent& Skin)const{
    if(!Face||!Surface||!Unit||Unit!=Skin.GetSkinnedAsset())return false;
    const auto* R=Skin.GetSkeletalMeshRenderData();
    if(!R||R->LODRenderData.Num()!=Levels.Num())return false;
    for(int j=0;j<Levels.Num();j++)
        if(int32(R->LODRenderData[j].GetNumVertices())!=Levels[j].Mask.Num())return false;
    auto* PaintJob=UMaterialInstanceDynamic::Create(Surface,&Skin);
    if(!PaintJob)return false;
    PaintJob->SetTextureParameterValue(TEXT("BaseInk"),Face);
    PaintJob->SetVectorParameterValue(TEXT("ShellHue"),Tint);
    PaintJob->SetVectorParameterValue(TEXT("AccentHue"),Edge);
    for(int j=0;j<Levels.Num();j++)Skin.SetVertexColorOverride(j,Levels[j].Mask);
    Skin.SetMaterial(0,PaintJob);
    return true;
}
