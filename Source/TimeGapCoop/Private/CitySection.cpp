#include "CitySection.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "PhysicsEngine/BodySetup.h"
FVector ACitySection::InspectMesh(UStaticMesh* Mesh){
 if(!Mesh||Mesh->GetNumLODs()<1)return FVector::ZeroVector;
 auto* Shape=Mesh->GetBodySetup();return FVector(Mesh->GetNumTriangles(0), Mesh->GetNumVertices(0),Shape?Shape->AggGeom.GetElementCount():0);
}
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

bool ACitySection::SurfaceMesh(UStaticMesh* Mesh){
#if WITH_EDITOR
    if(Mesh&&Mesh->GetBodySetup()){
        Mesh->GetBodySetup()->CollisionTraceFlag=CTF_UseComplexAsSimple;
        Mesh->GetBodySetup()->InvalidatePhysicsData();Mesh->GetBodySetup()->CreatePhysicsMeshes();
        Mesh->MarkPackageDirty();return true;
    }
#endif
    return false;
}
ACitySection::ACitySection(){
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Anchor")));
    RootComponent->SetMobility(EComponentMobility::Static);
}
int32 ACitySection::Assemble(){
#if WITH_EDITOR
    TArray<FString> Lines;
    if(Section.IsEmpty()||Section.Contains("/")||Section.Contains("\\")||!FFileHelper::LoadFileToStringArray(Lines,*(FPaths::ProjectDir()/TEXT("Authoring/Maps")/(Section+TEXT(".tsv")))))return -1;
    TArray<UActorComponent*> Owned=GetInstanceComponents();
    for(auto* C:Owned)if(C&&C->ComponentHasTag(TEXT("CityBake")))C->DestroyComponent();
    TMap<FString,UInstancedStaticMeshComponent*> Parts;
    TMap<FString,UStaticMesh*> Sources;
    auto Prepare=[&](USceneComponent* C){
        C->SetMobility(EComponentMobility::Static);
        C->SetupAttachment(RootComponent);
        C->ComponentTags.Add(TEXT("CityBake"));AddInstanceComponent(C);
    };
    Instances=0;
    for(const auto& Row:Lines){
        if(Row.IsEmpty()||Row.StartsWith(TEXT("#")))continue;
        TArray<FString> P;Row.ParseIntoArray(P,TEXT("\t"),false);
        if(P.Num()<12){UE_LOG(LogTemp,Error,TEXT("CITY_BAD_ROW %s"),*Row);return -2;}
        const FString& Name=P[0];const FString& Kind=P[1];
        auto N=[&](int j){return FCString::Atod(*P[j]);};
        const FVector Pt(N(2),N(3),N(4)), Scale(N(8),N(9),N(10));
        const FRotator Rot(N(6),N(5),N(7));
        const FTransform Xf(Rot,Pt,Scale);
        if(Xf.ContainsNaN()||Scale.GetMin()<=0)return -3;
        ++Instances;
        if(Kind==TEXT("sign")){
            auto* C=NewObject<UTextRenderComponent>(this);Prepare(C);
            C->SetRelativeLocationAndRotation(Pt,Rot);C->SetWorldSize(Scale.X);
            C->SetHorizontalAlignment(EHTA_Center);C->SetVerticalAlignment(EVRTA_TextCenter);
            C->SetText(FText::FromString(Name));C->SetTextRenderColor(FColor::FromHex(P[11]));
            C->SetCollisionEnabled(ECollisionEnabled::NoCollision);C->SetCastShadow(false);C->SetCullDistance(20000.f);
            C->RegisterComponent();continue;
        }
        if(Kind==TEXT("glow")){
            auto* C=NewObject<UPointLightComponent>(this);C->ComponentTags.Add(TEXT("CityBake"));AddInstanceComponent(C);
            C->SetMobility(EComponentMobility::Movable);C->SetupAttachment(RootComponent);C->SetRelativeLocation(Pt);
            C->SetCastShadows(false);C->SetAttenuationRadius(Scale.Y);C->SetIntensityUnits(ELightUnits::Lumens);
            C->SetIntensity(Scale.X);C->SetLightColor(FLinearColor::FromSRGBColor(FColor::FromHex(P[11])));
            C->SetMaxDrawDistance(7400);C->RegisterComponent();continue;
        }
        FString Key=Name+TEXT(":")+Kind+TEXT(":")+P[11];
        auto*& C=Parts.FindOrAdd(Key);
        if(!C){
            auto*& M=Sources.FindOrAdd(Name);
            if(!M){
                FString Path=Name==TEXT("Block")?TEXT("/Engine/BasicShapes/Cube.Cube"):FString::Printf(TEXT("/Game/TimeGap/City/Models/SM_%s.SM_%s"),*Name,*Name);
                M=LoadObject<UStaticMesh>(nullptr,*Path);
                if(!M){UE_LOG(LogTemp,Error,TEXT("CITY_MISSING_MESH %s"),*Name);return -4;}
            }
            C=NewObject<UInstancedStaticMeshComponent>(this);Prepare(C);C->SetStaticMesh(M);
            C->SetCanEverAffectNavigation(false);
            bool Solid=Kind==TEXT("wall")||Kind==TEXT("floor")||Kind==TEXT("block")||Kind==TEXT("barrier");
            C->SetCollisionProfileName(Solid?TEXT("BlockAll"):TEXT("NoCollision"));
            C->SetGenerateOverlapEvents(false);
            if(Kind==TEXT("barrier"))C->SetCollisionResponseToChannel(ECC_Camera,ECR_Ignore);
            if(Kind==TEXT("block")||Kind==TEXT("barrier")){C->SetVisibility(false);C->SetHiddenInGame(true);C->SetCastShadow(false);}
            if(Kind==TEXT("detail")||Kind==TEXT("trim")||Kind==TEXT("small")){
                C->SetCullDistances(0,Kind==TEXT("detail")?13500:Kind==TEXT("small")?6500:29500);
            }
            if(Kind==TEXT("small")||Kind==TEXT("decal")||Kind==TEXT("sea"))C->SetCastShadow(false);
            if(P[11]!=TEXT("-")){
                auto* Mat=LoadObject<UMaterialInterface>(nullptr,*FString::Printf(TEXT("/Game/TimeGap/City/Materials/M_%s.M_%s"),*P[11],*P[11]));
                if(Mat)C->SetMaterial(0,Mat);
            }
        }
        C->AddInstance(Xf,false);
    }
    for(auto& Pair:Parts)Pair.Value->RegisterComponent();
    MarkPackageDirty();
    UE_LOG(LogTemp,Display,TEXT("CITY_ASSEMBLED %s groups=%d instances=%d"),*Section,Parts.Num(),Instances);
#endif
    return Instances;
}
