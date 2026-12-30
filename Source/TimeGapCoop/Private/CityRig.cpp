#include "CityRig.h"
#if WITH_EDITOR
#include "StaticMeshResources.h"
#include "Engine/StaticMesh.h"
#endif
#include "CityFinish.h"
#include "Materials/MaterialInterface.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "ToolGeometry.h"
#include "RoomView.h"
#include "Loft.h"
#include "Pier.h"
#include "Facility.h"
#include "CityCar.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Animation/AnimBlueprintGeneratedClass.h"
#include "Animation/AnimNode_SequencePlayer.h"
#include "AnimNodes/AnimNode_BlendListByInt.h"
#include "Animation/AnimInstance.h"
#include "Components/CapsuleComponent.h"

namespace {
UStaticMesh* KitPart(const FString& Key){
    FString Path=FString::Printf(TEXT("/Game/TimeGap/City/Models/SM_%s.SM_%s"),*Key,*Key);
    return LoadObject<UStaticMesh>(nullptr,*Path);
}
}
UCityRig::UCityRig(){
    PrimaryComponentTick.bCanEverTick=true;
    PrimaryComponentTick.bStartWithTickEnabled=true;
    PrimaryComponentTick.TickGroup=TG_PostUpdateWork;
    SetCollisionEnabled(ECollisionEnabled::NoCollision);
    SetLightingChannels(true,true,false);
    SetGenerateOverlapEvents(false);SetCanEverAffectNavigation(false);
}
UStaticMeshComponent* UCityRig::Piece(USceneComponent* Anchor){
    auto* Part=NewObject<UStaticMeshComponent>(GetOwner());
    Part->SetMobility(EComponentMobility::Movable);
    Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Part->SetGenerateOverlapEvents(false);Part->SetCanEverAffectNavigation(false);
    Part->SetLightingChannels(true,true,false);
    Part->SetupAttachment(Anchor);
    Part->RegisterComponent();return Part;
}
UCityRig* UCityRig::Fit(USkeletalMeshComponent* Base,int32 Model){
    if(!Base||!Base->GetSkeletalMeshAsset()||!Base->GetOwner())return nullptr;
    UCityRig* Rig=nullptr;
    for(USceneComponent* Child:Base->GetAttachChildren())if(auto* Existing=Cast<UCityRig>(Child)){Rig=Existing;break;}
    if(!Rig){
        Rig=NewObject<UCityRig>(Base->GetOwner());Rig->Source=Base;Rig->SetupAttachment(Base);
        Rig->SetSkinnedAssetAndUpdate(Base->GetSkeletalMeshAsset(),true);
        Rig->RegisterComponent();Rig->AddTickPrerequisiteComponent(Base);
        Rig->Mask=Rig->Piece(Rig);Rig->Eyes=Rig->Piece(Rig->Mask);
        Rig->LeftBand=Rig->Piece(Rig);Rig->RightBand=Rig->Piece(Rig);
        for(const auto* Name:{TEXT("Pulse"),TEXT("Smile"),TEXT("Watch"),TEXT("Wink"),TEXT("Sleep")})Rig->Glyphs.Add(KitPart(FString(TEXT("Eyes"))+Name));
    }
    Rig->Wardrobe(Model);Base->SetVisibility(false);
    Base->VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
    return Rig;
}
void UCityRig::BlendNextClip(){
    LastClip=BoneSpaceTransforms;
    FadeSeconds=.18f;
}
void UCityRig::Wardrobe(int32 Model){
    if(Model==Preset&&GetSkinnedAsset()==Source->GetSkinnedAsset())return;
    if(Enamel&&Suit){
        SetMaterial(0,nullptr);
        for(int32 i=0;i<Suit->Levels.Num();++i)ClearVertexColorOverride(i);
        Enamel=nullptr;
    }
    Preset=FMath::Clamp(Model,0,9);
    if(GetSkinnedAsset()!=Source->GetSkinnedAsset())SetSkinnedAssetAndUpdate(Source->GetSkinnedAsset(),true);
    const auto FinishPath=FString::Printf(TEXT("/Game/TimeGap/City/Finishes/DA_TG%02d.DA_TG%02d"),Preset+1,Preset+1);
    Suit=LoadObject<UCityFinish>(nullptr,*FinishPath);
    if(Suit&&Suit->Dress(*this))Enamel=GetMaterial(0);
    else UE_LOG(LogTemp,Warning,TEXT("CITY_CERAMIC_FALLBACK preset=%d"),Preset+1);
    StreetShell=KitPart(FString::Printf(TEXT("Visor%02d"),Preset));
    WorkshopShell=KitPart(FString::Printf(TEXT("OrbitShell%02d"),Preset));
    Mask->SetStaticMesh(StreetShell);
    auto* Band=KitPart(FString::Printf(TEXT("Band%02d"),Preset));
    LeftBand->SetStaticMesh(Band);RightBand->SetStaticMesh(Band);
    CurrentEye=-1;LeftMix=RightMix=0;
    for(auto& Patch:Support)Patch=FFooting{};
}
void UCityRig::OnComponentDestroyed(bool DestroyingHierarchy){
    for(auto* Item:{Eyes.Get(),LeftBand.Get(),RightBand.Get(),Mask.Get()})if(IsValid(Item)&&!DestroyingHierarchy)Item->DestroyComponent();
    if(IsValid(Source)&&!DestroyingHierarchy)Source->SetVisibility(true);
    Super::OnComponentDestroyed(DestroyingHierarchy);
}
void UCityRig::Solve(FVector Goal,float Alpha,bool Right){
    using V=FVector;
    if(Alpha<.001f)return;
    // Pedestrians express a wave in their own walking frame. A mower rider shares
    // the facility owner, but Sit supplied goals in the owner's frame like any driver.
    const bool Citizen=Seat==INDEX_NONE&&GetOwner()->IsA<AFacilityState>();
    FTransform ActorBasis=GetOwner()->GetActorTransform();
    if(Citizen){
        const auto Origin=Source->GetComponentTransform();
        ActorBasis=FTransform(Origin.GetRotation()*FRotator(0.,90.,0.).Quaternion(),
            Origin.TransformPosition({0.,0.,88.}),Origin.GetScale3D());
    }
    const FQuat Basis=(Seat==4&&Source->GetAttachParent())?Source->GetAttachParent()->GetComponentQuat():ActorBasis.GetRotation();
    const int Top=GetBoneIndex(Right?"upperarm_r":"upperarm_l");
    const int Mid=GetBoneIndex(Right?"lowerarm_r":"lowerarm_l");
    const int End=GetBoneIndex(Right?"hand_r":"hand_l");
    const int Finger=GetBoneIndex(Right?"middle_01_r":"middle_01_l");
    const auto& Model=LowPose.IsEmpty()?Source->GetComponentSpaceTransforms():LowPose;
    if(!Model.IsValidIndex(Top)||!Model.IsValidIndex(Mid)||!Model.IsValidIndex(End)||!Model.IsValidIndex(Finger))return;
    const auto Parent=Source->GetSkeletalMeshAsset()->GetRefSkeleton().GetParentIndex(Top);
    if(!Model.IsValidIndex(Parent))return;
    const V StartShoulder=Model[Top].GetLocation(),Elbow=Model[Mid].GetLocation(),Wrist=Model[End].GetLocation();
    V Shoulder=StartShoulder;
    FQuat ShoulderFrame=Model[Parent].GetRotation();
    const auto Frame=GetComponentTransform();
    const V Target=Frame.InverseTransformPosition(ActorBasis.TransformPosition(Goal));
    const double A=V::Dist(Shoulder,Elbow),B=V::Dist(Elbow,Wrist);
    const double Reach=A+B-.22;
    int32 SpineIndex=INDEX_NONE;
    // A fixed humerus and forearm follow the shoulder girdle at the edge of reach.
    // Rotate the existing clavicle by the smallest required angle, preserving bone length.
    if(Seat==INDEX_NONE&&!PropName.IsEmpty()&&V::DistSquared(Target,Shoulder)>FMath::Square(Reach)
        &&Parent==GetBoneIndex(Right?"clavicle_r":"clavicle_l")){
        const auto Spine=Source->GetSkeletalMeshAsset()->GetRefSkeleton().GetParentIndex(Parent);
        const V Pivot=Model[Parent].GetLocation();
        const V RestArm=Shoulder-Pivot;
        const V ToGoal=Target-Pivot;
        const double Radius=RestArm.Length(),Span=ToGoal.Length();
        const V Axis=V::CrossProduct(RestArm,ToGoal).GetSafeNormal();
        if(Model.IsValidIndex(Spine)&&Span>1.&&Radius>1.&&!Axis.IsNearlyZero()){
            const double Limit=(Span*Span+Radius*Radius-Reach*Reach)/(2.*Span*Radius);
            const double Current=FMath::Acos(FMath::Clamp((RestArm|ToGoal)/(Span*Radius),-1.,1.));
            const double Required=FMath::Acos(FMath::Clamp(Limit,-1.,1.));
            const FQuat Roll(Axis,FMath::Clamp(Current-Required,0.,FMath::DegreesToRadians(24.)));
            Shoulder=Pivot+Roll.RotateVector(RestArm);
            ShoulderFrame=Roll*ShoulderFrame;
            SpineIndex=Spine;
        }
    }
    const double Distance=V::Dist(Target,Shoulder);
    if(FMath::Min(A,B)<.1||Distance<.2)return;
    const V Ray=(Target-Shoulder)/Distance;
    const double L=FMath::Clamp(Distance,FMath::Abs(A-B)+.11,A+B-.22);
    V Bend=Frame.InverseTransformVectorNoScale(Basis.RotateVector(V(-.4,Right?.74:-.74,-.92)));
    Bend=(Bend-Ray*(Bend|Ray)).GetSafeNormal();
    if(Bend.IsNearlyZero())return;
    const double X=(A*A-B*B+L*L)/(2*L);
    const V Arm=Ray*X+Bend*FMath::Sqrt(FMath::Max(0.,A*A-X*X));
    const V Forearm=Ray*L-Arm;
    const FQuat Upper=FQuat::FindBetweenVectors(Elbow-StartShoulder,Arm)*Model[Top].GetRotation();
    const FQuat Lower=FQuat::FindBetweenVectors(Wrist-Elbow,Forearm)*Model[Mid].GetRotation();
    const V Direction=Frame.InverseTransformVectorNoScale(Basis.RotateVector(PropName=="Wave"?V(.071,(Goal.Y-(Right?39.:-39.))*.036,1.):V(1.,Right?-.276:.276,-.224)));
    FQuat Hand=FQuat::FindBetweenVectors(Model[Finger].GetLocation()-Wrist,Direction)*Model[End].GetRotation();
    // Orient the knuckles along the rim. The TG hand has three fingers plus a thumb.
    const int Ring=GetBoneIndex(Right?"ring_01_r":"ring_01_l");
    const int Pinky=GetBoneIndex(Right?"pinky_01_r":"pinky_01_l");
    const int Thumb=GetBoneIndex(Right?"thumb_01_r":"thumb_01_l");
    const bool Held=Seat==0||Seat==4||(Seat<0&&!PropName.IsEmpty()&&PropName!="Wave"&&PropName!="Lifting");
    if(Held&&Model.IsValidIndex(Ring)&&Model.IsValidIndex(Pinky)&&Model.IsValidIndex(Thumb)){
        V Forward=Frame.InverseTransformVectorNoScale(Basis.RotateVector(V(1,0,0)));
        V Across=Frame.InverseTransformVectorNoScale(Basis.RotateVector(V(0,Right?-1.:1.,0)));
        V Up=Frame.InverseTransformVectorNoScale(Basis.RotateVector(V(0,0,1)));
        if(Seat==0){
            if(auto* Car=Cast<ACityCar>(GetOwner())){
                const FQuat W=Frame.GetRotation().Inverse()*Car->Helm->GetComponentQuat();
                Across=W.RotateVector({0,Right?-1.:1.,0});Forward=W.GetForwardVector();Up=W.GetUpVector();
            }
        }
        if(PropName=="Wheel"){
            auto* Stage=GetWorld()->GetGameState<AFacilityState>();
            if(Stage&&IsValid(Stage->DeckGear[0])){
                const FQuat W=Frame.GetRotation().Inverse()*Stage->DeckGear[0]->GetComponentQuat();
                Across=W.RotateVector({0,Right?-1.:1.,0});Forward=W.GetForwardVector();Up=W.GetUpVector();
            }
        }else if(PropName=="Sync"){
            const V View=Forward;Forward=Up;Up=Across;Across=View;
        }else if(PropName=="Handle"||PropName=="Tandem"||(PropName=="Flux"&&Right)){
            const V Along=Across;Across=-Up;Up=Along;
        }
        const bool Soft=PropName=="Flux"||PropName=="Post"||PropName=="MassCase"||PropName=="Tandem"||PropName=="Play"||PropName=="Pan"||PropName=="Parcel"||PropName=="BrownBox"||PropName=="CatchBlock"||PropName=="CatchPost"||PropName=="Beanie"||PropName=="Push";
        V Palm=(Model[Finger].GetLocation()+Model[Ring].GetLocation()+Model[Pinky].GetLocation())/3.-Wrist;
        V Spread=Model[Finger].GetLocation()-Model[Pinky].GetLocation();
        const FQuat OldBasis=FRotationMatrix::MakeFromXY(Palm,Spread).ToQuat();
        const FQuat GoalBasis=FRotationMatrix::MakeFromXY(Forward+Across*(Seat==0?.041:Soft?.079:.149),Up).ToQuat();
        const FQuat Change=GoalBasis*OldBasis.Inverse();
        Hand=Change*Model[End].GetRotation();
        const auto& Ref=Source->GetSkeletalMeshAsset()->GetRefSkeleton();
        for(int First:{Finger,Ring,Pinky,Thumb}){
            FQuat ParentQ=Hand;
            for(int j=0;j<3;++j){
                int Joint=First+j,Next=Joint+1;
                if(!Model.IsValidIndex(Next)||Ref.GetParentIndex(Next)!=Joint)break;
                V Vector=Model[Next].GetLocation()-Model[Joint].GetLocation();
                if(Vector.SizeSquared()<.01)break;
                const bool Opposing=First==Thumb;
                const double Degrees=PropName=="Sync"?(Opposing?-34.:3.):Opposing?76.-j*27.:Soft?24.+j*18.:58.+j*39.;
                const double Turn=FMath::DegreesToRadians(Degrees);
                const V Along=Forward*FMath::Cos(Turn)+Across*FMath::Sin(Turn)+(Opposing?Up*(j==0?.09:-.24):V::ZeroVector);
                const FQuat Twist=FQuat::FindBetweenVectors(Change.RotateVector(Vector),Along);
                const FQuat JointQ=Twist*Change*Model[Joint].GetRotation();
                auto& Pose=BoneSpaceTransforms[Joint];
                Pose.SetRotation(FQuat::Slerp(Pose.GetRotation(),(ParentQ.Inverse()*JointQ).GetNormalized(),double(Alpha)).GetNormalized());
                ParentQ=JointQ;
            }
        }
    }
    auto Blend=[&](int32 I,FQuat Q){
        auto& Pose=BoneSpaceTransforms[I];
        Pose.SetRotation(FQuat::Slerp(Pose.GetRotation(),Q.GetNormalized(),double(Alpha)).GetNormalized());
    };
    if(SpineIndex!=INDEX_NONE)Blend(Parent,Model[SpineIndex].GetRotation().Inverse()*ShoulderFrame);
    Blend(Top,ShoulderFrame.Inverse()*Upper);
    Blend(Mid,Upper.Inverse()*Lower);Blend(End,Lower.Inverse()*Hand);
    HandError=FMath::Max(HandError,float(FMath::Abs(Distance-L)));
}

void UCityRig::Grips(ACoopCharacter* R,AFacilityState* S,double Now,float Dt){
    using V=FVector;
    V Left,Right;bool L=false,H=false;
    FQuat ContactFrame=FQuat::Identity;
    PropName.Reset();
    auto Palm=[&](V Point,bool RightHand){
        auto& On=RightHand?H:L;
        auto& Target=RightHand?Right:Left;
        On=true;
        Target=Point-ContactFrame.RotateVector(V(6.,RightHand?-2.:2.,-2.));
    };
    auto Pair=[&](double X,double Y,double Z){Palm({X,-Y,Z},false);Palm({X,Y,Z},true);};
    int User=R->GetPlayerState()?R->GetPlayerState()->GetPlayerId():-3;
    if(User>=0&&S){
        const auto& D=S->D;
        if(const int Slot=S->PortRole(User);Slot>=0){
            for(int Side:{-1,1}){
                const V Knob=S->Lift(Slot/2).Grip(Slot,Side);
                Palm(R->GetActorTransform().InverseTransformPosition(Knob),Side>0);
            }
            PropName=TEXT("Quay");
        }
        for(USceneComponent* Thing:S->Props){
            if(!IsValid(Thing)||Thing->GetAttachParent()!=R->GetRootComponent()||!Thing->ComponentTags.Contains("CityProp")||Thing->ComponentTags.Num()<2)continue;
            const FName K=Thing->ComponentTags[1];
            ContactFrame=FQuat::Identity;
            // The facility may tick before the remote capsule and its smoothed mesh.
            // Recompute from the immutable rest transform at the instant of contact.
            // The spade already uses GardenStep's fitted pitch for the uneven dig bed.
            if(K!="Spade"&&(!R->IsLocallyControlled()||K=="MoonBroom")){
                auto* Tool=Cast<UStaticMeshComponent>(Thing);
                if(const auto* Rest=S->Implements.Find(Tool))FRoomView(*S).PositionTool(R,Tool,*Rest,Now);
            }
            if(const auto* Rest=S->FixedHolds.Find(Cast<UStaticMeshComponent>(Thing))){
                const auto Mount=CityTool::BodyFrame(R);
                ContactFrame=Mount.GetRotation();
                const auto Next=*Rest*Mount;
                if(!Next.Equals(Thing->GetRelativeTransform(),.0001))
                    Thing->SetRelativeTransform(Next);
            }
            const auto T=Thing->GetRelativeTransform();
            auto Pos=[&](V P){return T.TransformPosition(P);};
            if(K=="Backpack"||K=="DosePack"||K=="SpudFlesh"||K=="Curl"||K=="Approve"||K=="Geode"||K=="Soil"||K=="RibbonPeel")continue;
            PropName=K.ToString();
            if(CityTool::FloorTool(K)||K=="Parer"||K=="Hose"||K=="GrabCoil"||K=="Roller"){
                const auto* Tool=S->Implements.Find(Cast<UStaticMeshComponent>(Thing));
                if(K=="MoonBroom")ContactFrame=CityTool::BodyFrame(R).GetRotation();
                Palm(Pos(CityTool::Grip(K,R)),!Tool||Tool->GetLocation().Y>=0.);
            }
            else if(K=="WritingDesk"){for(int s:{-1,1})Palm(Pos({-54.7,s*37.8,62.7}),s>0);}
            else if(K=="Lounge"){for(int s:{-1,1})Palm(Pos({-65.6,s*34.1,65.}),s>0);}
            else if(K=="BrownBox"){for(int s:{-1,1})Palm(Pos({-25.3,s*40.7,6.}),s>0);}
            else if(K=="TramInsert")for(int s:{-1,1})Palm(Pos({-8.8,s*36.3,0}),s>0);
            else if(K=="QuotaCase"||K.ToString().StartsWith(TEXT("Weight"))){
                const double Bar=K=="QuotaCase"?-40.4:-47.5;
                const double Width=K=="QuotaCase"?27.4:32.3;
                for(int s:{-1,1})Palm(Pos({Bar,s*Width,K=="QuotaCase"?3.9:6.8}),s>0);
            }
            else if(K=="BonusCan"){
                if(T.GetLocation().X>0)Palm(Pos({0.,0.,52.1}),true);
            }
            else if(K=="Talkie")Palm(Pos({0,0,7.4}),true);
            else if(K=="Rod"||K=="Net"){
                const bool Rod=K=="Rod";
                ContactFrame=CityTool::BodyFrame(R).GetRotation();
                Palm(Pos(Tide::Control(Rod,false)),false);
                Palm(Pos(Tide::Control(Rod,true)),true);
            }
            else if(K=="Wheelbarrow"){for(int s:{-1,1})Palm(Pos({-136,s*38.8,100.2}),s>0);}
            else if(K=="Flux"){
                const auto Mount=CityTool::BodyFrame(R);
                ContactFrame=Mount.GetRotation();
                Palm(Mount.TransformPosition({39.,-15.,28.}),false);
                Palm(Mount.TransformPosition({39.,4.,61.}),true);
            }
            else if(K=="MassCase")Pair(35.2,23.22,22.);
            else if(K.ToString().StartsWith("PowerPack"))Pair(32.,16.5,27.);
            else if(K=="Salvage0"||K=="Salvage1")Palm(Pos({0,0,0}),false);
            else if(K=="Pan"){for(int i:{-1,1})Palm(Pos({-7.3,i*36.6,7.1}),i>0);}
            else if(K=="Beanie"){for(int i:{-1,1})Palm(Pos({-107.,i*142.,29.}),i>0);}
            else if(K=="Beach0"||K=="Beach1"){PropName="Play";for(int i:{-1,1})Palm(Pos({-23.,i*30.,-7.}),i>0);}
            else if(K=="Parcel"){for(int i:{-1,1})Palm(Pos({-19.,i*39.9,4.}),i>0);}
            else if(K=="RawSpud")Palm(Pos({-7.,-4.,-3.}),false);
            else if(K=="Pry")Palm(Pos(CityTool::Grip(K,R)),true);
            else if(K.ToString().StartsWith("Mini")){
                int PieceIndex=FMath::Clamp(FCString::Atoi(*K.ToString().Right(1)),0,5);
                const double Radius=PieceIndex<4?90.55-11.*PieceIndex:PieceIndex==4?74.6:61.1;
                const double Height=PieceIndex==4?31.:PieceIndex==5?18.:26.;
                for(int i:{-1,1})Palm(Pos({-.673*Radius,i*.739*Radius,Height}),i>0);
            }
            else if(K=="MemoryStar")Palm(Pos({0.,0.,-7.}),true);
            else if(K.ToString().StartsWith(TEXT("Node"))){for(int i:{-1,1})Palm(Pos({-18.9,i*33.,14.}),i>0);}
            else if(T.GetLocation().Z<72)Pair(38,23,22);
        }
        ContactFrame=FQuat::Identity;
        if(D.MailOrDrive()){
            const double Age=FMath::Max(0.,Now-D.DoorTime);
            const bool Toss=D.Marks[25]==2&&Age<.481;
            const bool To=D.Third==User||(Toss&&D.Owner==User);
            const bool From=Toss&&D.Partner==User;
            const bool Operate=D.Id==44&&D.Owner==User&&!D.Marks[25]&&
                ((D.Stage==4&&Age<1.227)||(D.Stage==2&&Age<1.141));
            if(To||From||Operate){
                PropName=D.Id==43?TEXT("CatchBlock"):TEXT("CatchPost");
                const double t=FMath::Clamp(Age/.477,0.,1.);
                const double Up=From?1.-t:To&&Toss?FMath::Sin(t*UE_PI):.14;
                const double Reach=Operate?FMath::Abs(FMath::Sin(Age*2.662)):Up;
                const double Width=D.Id==43?24.14:30.78;
                Pair(27.+4.21*Reach,Width+1.8*Reach,22.6+9.12*Up);
            }
        }
        if(D.Id==20&&D.Owner==User&&D.Item>=0&&D.Next-Now>.141){
            const auto* Dial=S->Fixtures.FindRef(FName("Grip",D.Item+1));
            const auto ReachPoint=R->GetActorTransform().TransformPosition(CityTool::BodyFrame(R).TransformPosition(CityTool::PhaseGrip()));
            // The handles return to the hinge after the palms let go. A player can walk
            // away while the node stays active and the switch finishes its travel.
            if(IsValid(Dial)&&V::DistSquared(ReachPoint,Dial->GetComponentLocation())<FMath::Square(68.))for(int s:{-1,1}){
                PropName=TEXT("Handle");
                const auto P=Dial->GetComponentTransform().TransformPosition({-20.1,s*28.4,0.});
                Palm(R->GetActorTransform().InverseTransformPosition(P),s>0);
            }
        }
        if(D.Id==21)for(const auto& Hit:D.Pickups)if(Hit.User==User&&Hit.End-Now>.557){
            PropName=TEXT("Pulse");Palm(CityTool::PulseOrigin(),true);
        }
        if(D.Id==1&&S->Mail.Keeper==User&&!S->InCar(R->GetPlayerState())){
            PropName=TEXT("Post");Pair(38.,22.,25.);
        }
        if(D.Id==9&&(D.Owner==User||D.Partner==User)&&!D.Won){
            PropName=TEXT("Tandem");Pair(36,17,27);
            if(IsValid(S->Chassis)&&D.Stage==2){
                const auto Beam=S->Chassis->GetComponentTransform();
                for(int Side:{-1,1}){
                    const V Grip=Beam.TransformPosition({-23.,(D.Owner==User?-215.:215.)+Side*16.,4.});
                    Palm(R->GetActorTransform().InverseTransformPosition(Grip),Side==1);
                }
            }
        }
        if(!D.Won&&((D.Id==10&&(D.Owner==User||D.Partner==User||D.Third==User))||(D.Id==11&&D.Third==User)||D.OnTug(User))){
            int j=D.OnTug(User)?1:(D.Id==11||D.Owner==User)?0:D.Partner==User?1:2;
            if(IsValid(S->DeckGear[j])){
                PropName=j==0?TEXT("Wheel"):TEXT("Handle");
                const auto Gear=S->DeckGear[j]->GetComponentTransform();
                for(int Side:{-1,1}){
                    if(j==0){
                        const V Wrist=Gear.TransformPosition({-6.43,Side*19.24,.86});
                        (Side<0?Left:Right)=R->GetActorTransform().InverseTransformPosition(Wrist);
                        L=H=true;
                    }else{
                        const V Grip=Gear.TransformPosition({0.,Side*17.8,54.1});
                        Palm(R->GetActorTransform().InverseTransformPosition(Grip),Side==1);
                    }
                }
            }
        }
        if((D.Id==6||D.Id==7)&&(D.Owner==User||D.Partner==User)){
            PropName=TEXT("Sync");
            Right={31.,17.,23.};H=true;
        }
        if(D.Id==17&&D.Owner==User&&!D.Won){
            PropName=TEXT("Rest");Pair(22.,24.,-59.);
        }
        if(D.Id==17&&D.Partner==User&&D.Stage==2&&!D.Won){
            PropName=TEXT("Revive");
            Pair(38.,14.,-6.+2.1*FMath::Sin(Now*8.));
        }
        if(D.Id==18&&D.Partner==User&&!D.Won){
            PropName=TEXT("Lifting");Pair(-1.,29.,21.);
        }
        if(D.Id==18&&D.Owner==User&&D.Partner>=0&&!D.Won){
            PropName=TEXT("Riding");Pair(41.,25.,-14.);
        }
        if(Loft::Active(D)&&D.Owner==User){
            const auto Climb=Loft::Sample(D,Now);
            if(Climb.Ink>.166){
                PropName=TEXT("Climb");
                Palm(Climb.Hands[0],false);Palm(Climb.Hands[1],true);
            }
        }
        if(S->InTown()&&!L&&!H&&R->GetVelocity().Size2D()<76.&&!R->bIsCrouched&&S->Mail.Keeper!=User){
            for(const auto& Wave:S->Greetings)if(Wave.Player==User&&Wave.Epoch==D.Epoch&&Now-Wave.Start<1.6){
                const double Beat=(Now-Wave.Start)*12.6;
                PropName=TEXT("Wave");
                Palm(V(22.,41.+12.31*FMath::Sin(Beat),78.+3.76*FMath::Cos(2.*Beat)),true);
            }
        }
        if(D.Id==29&&!D.Holders.Contains(User)){
            if(D.Partner==User&&D.Next>Now){
                PropName=TEXT("Wave");
                if(D.Marks[2]==1)Palm(V(13,36+sin(14*Now)*14,82+cos(14*Now)*5),true);
                if(D.Marks[2]==2){Pair(38,9+sin(15.*Now)*8.,33);PropName=TEXT("Play");}
                if(D.Marks[2]==0){Pair(8,51,63+sin(9.*Now)*17.);}
            }
            for(const auto& Hop:D.Pickups)if(Hop.User==User&&Hop.End-Now>.113){
                PropName=TEXT("Wave");
                Pair(6.,47.,66.+FMath::Sin((Hop.End-Now)*5.)*7.);
            }
        }
        if(D.Id==30)for(const auto& Move:D.Pickups)if(Move.User==User&&Move.End>Now){
            PropName=TEXT("Push");
            const double p=FMath::SmoothStep(.361,.556,Move.End-Now);
            Pair(35.-16.*p,22.,28.);
        }
        if(Winch::Active(D)&&D.Partner==User){
            const double t=Winch::Phase(D,Now);
            if(t>.205&&t<Winch::Return+.061){
                const auto Contact=Winch::Grip(t)-Winch::Stance();
                PropName=TEXT("Handle");Palm(Contact,true);
            }
        }
    }
    const float Smooth=1.f-FMath::Exp(-Dt*19.f);
    auto Adapt=[&](bool Enabled,V Point,V& Goal,float& Alpha,bool IsRight){
        if(Enabled)Goal=Alpha<.001f||Alpha>.97f?Point:FMath::Lerp(Goal,Point,Smooth);
        Alpha=FMath::Lerp(Alpha,Enabled?1.f:0.f,Smooth);
        // Hand travel slows smoothly on contact. The derivative is continuous
        // at .70 and reaches zero at the fully closed grip.
        const float Settle=FMath::Clamp((Alpha-.70f)/.30f,0.f,1.f);
        const float Weight=Alpha+(1.f-Alpha)*FMath::Square(Settle);
        Solve(Goal,Weight,IsRight);
    };
    HandError=0;
    Adapt(L,L?Left:V::ZeroVector,LeftGoal,LeftMix,false);
    Adapt(H,H?Right:V::ZeroVector,RightGoal,RightMix,true);
}

void UCityRig::TickComponent(float Dt,ELevelTick TickType,FActorComponentTickFunction* Tick){
    if(!IsValid(Source)||!Source->GetSkinnedAsset()||!Mask||!GetSkinnedAsset()||GetOwner()->IsHidden())return;
    auto* R=Cast<ACoopCharacter>(GetOwner());
    auto* PS=R?R->GetPlayerState<ACoopPlayerState>():nullptr;
    auto* S=GetWorld()->GetGameState<AFacilityState>();
    if(!S||!GetWorld()->IsGameWorld())return;
    double Now=S->GetServerWorldTimeSeconds();
    if(R){
        // A room change is a hard cut. Reset the previous role and the held prop.
        if(GraspEpoch!=S->D.Epoch){
            GraspEpoch=S->D.Epoch;
            LeftMix=RightMix=HandError=PedalError=0.f;
            PropName.Reset();LeftGoal=RightGoal=FVector::ZeroVector;
            RescuePose=0;RescueMix=0.f;
            for(auto& Patch:Support)Patch=FFooting{};
        }
        if(Seat==5&&!R->AtBench()){
            if(S->InTown())BlendNextClip();
            LeftMix=RightMix=0.f;PropName.Reset();
        }
        Seat=R->AtBench()?5:INDEX_NONE;
    }
    // AlignCrew already moves the capsule with the shared deck. During a ride
    // a second independent network offset would slide the arms past the wheel.
    if(R&&PS&&!S->D.Won&&(S->D.Id==10||S->D.Id==11)){
        const int User=PS->GetPlayerId();
        const auto& Data=S->D;
        const bool Latched=Data.Id==10?(Data.Owner==User||Data.Partner==User||Data.Third==User)
            :(Data.Third==User||Data.OnTug(User));
        if(Latched&&User>=0)Source->SetRelativeLocationAndRotation(
            R->GetBaseTranslationOffset(),R->GetBaseRotationOffset(),false,nullptr,ETeleportType::TeleportPhysics);
    }
    const bool Dressed=Seat!=INDEX_NONE&&Seat!=5?Helmet:(!PS||PS->CityHelmet);
    if(Enamel&&Dressed!=(GetMaterial(0)==Enamel))SetMaterial(0,Dressed?Enamel.Get():nullptr);
    // The wider display stays in the city and the car. Inside a bay both the pawn and
    // the mower seat use the worker's shell, keeping the arm colour and the robot number.
    const bool InWorkshop=S->D.Id>=2&&(R||Seat==4)&&WorkshopShell;
    UStaticMesh* Shell=InWorkshop?WorkshopShell.Get():StreetShell.Get();
    if(Mask->GetStaticMesh()!=Shell)Mask->SetStaticMesh(Shell);
    const int Head=GetBoneIndex(TEXT("head"));
    if(Head==INDEX_NONE)return;
    auto Bones=Source->GetBoneSpaceTransformsView();
    if(Bones.Num()!=BoneSpaceTransforms.Num()||!Bones.IsValidIndex(Head))return;
    if(FadeSeconds>0&&LastClip.Num()==Bones.Num()){
        FadeSeconds=FMath::Max(0.f,FadeSeconds-Dt);
        const double W=FMath::SmoothStep(0.,.18,double(FadeSeconds));
        for(int j=0;j<Bones.Num();++j)BoneSpaceTransforms[j].Blend(Bones[j],LastClip[j],W);
        if(FadeSeconds<=0)LastClip.Reset();
    }else for(int j=0;j<Bones.Num();++j)BoneSpaceTransforms[j]=Bones[j];
    static const FQuat Neutral=FQuat(.4556,.5701,.5324,-.4289).GetNormalized();
    const double Scale=Source->GetComponentTransform().GetScale3D().X;
    const double K=Scale*(Preset==3?1.033:Preset==2||Preset==5?.928:.981);
    LowPose.Reset();
    // Resolve the shoulder from the pose this mesh will render, including
    // the first frame of a new sequence and the last frame of a transition.
    if(R&&(FadeSeconds>0||LeftMix>.001f||RightMix>.001f)){
        const auto& Ref=Source->GetSkeletalMeshAsset()->GetRefSkeleton();
        LowPose.SetNumUninitialized(BoneSpaceTransforms.Num());
        for(int j=0;j<BoneSpaceTransforms.Num();++j){
            const int Parent=Ref.GetParentIndex(j);
            LowPose[j]=Parent<0?BoneSpaceTransforms[j]:BoneSpaceTransforms[j]*LowPose[Parent];
        }
    }
    if(R){
        DuckWeight=FMath::FInterpConstantTo(DuckWeight,R->bIsCrouched?1.f:0.f,Dt,7.25f);
        if(DuckWeight>.001f)Duck(R,Head,K,Neutral);
    }
    if(R&&PS){
        const int32 User=PS->GetPlayerId();
        const int Pose=S->D.Won?0:Loft::Active(S->D)&&S->D.Owner==User?4:S->D.Id==17&&S->D.Owner==User?1:S->D.Id==17&&S->D.Partner==User&&S->D.Stage==2?2:S->D.Id==18&&S->D.Partner>=0&&S->D.Owner==User?3:0;
        const bool Docked=S->D.Id==46&&User>=0&&!R->bIsCrouched&&R->GetVelocity().Size2D()<28.
            &&R->GetCharacterMovement()->IsMovingOnGround();
        const int Shore=Docked?(S->D.Owner==User?5:Tide::Hand(S->D,Now)==User?6:0):0;
        if(Pose||Shore||RescueMix>.001f)Assist(R,Shore?Shore:Pose,Now,Dt);
    }
    if(R&&PS&&S->D.Id==29)for(const auto& Hit:S->D.Pickups){
        if(Hit.User!=PS->GetPlayerId()||Hit.End<=Now)continue;
        const double U=FMath::Clamp((Hit.End-Now)/1.47,0.,1.);
        const double Spread=FMath::Square(FMath::Sin(UE_PI*U));
        const auto& Model=Source->GetComponentSpaceTransforms();
        for(int j=0;j<2;++j){
            const int Femur=GetBoneIndex(j?"thigh_r":"thigh_l");
            if(!Model.IsValidIndex(Femur))continue;
            const auto Base=Source->GetSkeletalMeshAsset()->GetRefSkeleton().GetParentIndex(Femur);
            if(!Model.IsValidIndex(Base))continue;
            const auto Axis=Model[Base].InverseTransformVectorNoScale(GetComponentTransform().InverseTransformVectorNoScale(R->GetActorForwardVector())).GetSafeNormal();
            const FQuat Kick(Axis,Spread*(j?.944:-.944));
            auto& Thigh=BoneSpaceTransforms[Femur];
            Thigh.SetRotation((Kick*Thigh.GetRotation()).GetNormalized());
        }
    }
    if(R&&Seat<0&&RescueMix<.001f)Stand(R,S,Dt);
    else if(R)for(auto& Patch:Support)Patch=FFooting{};
    if(Seat==5&&R){
        Sit(nullptr,Now);
        const double Blend=FMath::SmoothStep(0.,.431,Now-R->Rest.Began);
        if(Blend<1.){
            for(int j=0;j<Bones.Num();++j)BoneSpaceTransforms[j].BlendWith(Bones[j],1.-Blend);
            const auto Hip=GetBoneIndex("pelvis");
            if(Hip!=INDEX_NONE){
                const auto Root=Source->GetSkeletalMeshAsset()->GetRefSkeleton().GetParentIndex(Hip);
                const auto& Pose=Source->GetComponentSpaceTransforms();
                if(Pose.IsValidIndex(Root)){
                    const auto Approach=GetComponentTransform().InverseTransformVector(R->GetActorForwardVector()*((1.-Blend)*46.));
                    BoneSpaceTransforms[Hip].AddToTranslation(Pose[Root].InverseTransformVector(Approach));
                }
            }
        }
    }
    else if(Seat==4&&Source->GetAttachParent())Sit(nullptr,Now);
    else if(Seat!=INDEX_NONE)if(auto* Car=Cast<ACityCar>(GetOwner()))Sit(Car,Now);
    if(Dressed&&Mask->GetStaticMesh())BoneSpaceTransforms[Head].SetScale3D(FVector(.0005));
    if(R&&Seat!=5)Grips(R,S,Now,Dt);
    else if(Seat==INDEX_NONE&&GetOwner()==S&&(Now<WaveBackUntil||RightMix>.001f)){
        const double Beat=(Now-WaveBackUntil)*12.6;
        const bool Waving=Now<WaveBackUntil;
        PropName=TEXT("Wave");
        const float Blend=1.f-FMath::Exp(-Dt*16.f);
        RightMix=FMath::Lerp(RightMix,Waving?1.f:0.f,Blend);
        if(Waving)RightGoal={16.,42.+13.*FMath::Sin(Beat),80.+4.*FMath::Cos(2.*Beat)};
        HandError=0;Solve(RightGoal,RightMix,true);
        if(RightMix<=.001f)PropName.Reset();
    }
    MarkRefreshTransformDirty();RefreshBoneTransforms();
    // Update the origin after the hand pose for this frame is final. The other
    // endpoint remains locked to the surface selected by the challenge.
    if(R&&PS&&(S->D.Id==21||S->D.Id==30)){
        const int User=PS->GetPlayerId();
        const bool Arch=S->D.Id==21;
        for(const auto& Hit:S->D.Pickups){
            if(Hit.User!=User||Hit.End<=Now||!Hit.AtSlot(Arch?5:2))continue;
            for(int k=Arch?1:0;k<2;++k){
                auto* Beam=S->Fixtures.FindRef(Arch?FName("Beam",Hit.Key+1):FName("Thrust",2*Hit.Key+k+1));
                if(!IsValid(Beam)||!Beam->IsVisible())continue;
                const auto Palm=GetSocketLocation(k?TEXT("hand_r"):TEXT("hand_l"))+
                    R->GetActorTransform().TransformVectorNoScale({6.,k?-2.:2.,-2.});
                const auto End=Arch?S->Bay().World(Hit.Point):Beam->GetComponentTransform().TransformPosition({100.,0.,0.});
                const FVector Span=End-Palm;
                auto Width=Beam->GetComponentScale();
                Width.X=FMath::Max(.01,Span.Size()/100.);
                Beam->SetWorldTransform(FTransform(Span.Rotation(),Palm,Width));
            }
        }
    }
#if WITH_EDITOR && !UE_BUILD_SHIPPING
    static const bool ContactStudy=FParse::Param(FCommandLine::Get(),TEXT("CitySuite")) &&
        FPlatformMisc::GetEnvironmentVariable(TEXT("CITY_HAND_PROBE"))==TEXT("1");
    if(ContactStudy&&S&&R&&PS&&Preset>=0&&S->D.Id==32&&S->D.Tool){
        UStaticMeshComponent* Heads[2]={nullptr,nullptr};
        for(auto& It:S->Implements){
            UStaticMeshComponent* Mesh=It.Key;
            if(IsValid(Mesh)&&Mesh->GetAttachParent()==R->GetRootComponent()&&Mesh->ComponentTags.Contains(TEXT("MoonBroom")))
                Heads[It.Value.GetLocation().Y<0?0:1]=Mesh;
        }
        if(Heads[0]&&Heads[1]){
            const auto& A=Heads[0]->GetComponentTransform();
            const auto& B=Heads[1]->GetComponentTransform();
            const double Gap=FVector::Dist2D(A.GetLocation(),B.GetLocation());
            const auto HandFrame=R->GetActorQuat()*CityTool::BodyFrame(R).GetRotation();
            auto GapToPalm=[&](int32 j){
                if((j?RightMix:LeftMix)<.98)return -1.;
                const auto Point=GetSocketLocation(j?"hand_r":"hand_l")+HandFrame.RotateVector(FVector(6.,j?-2.:2.,-2.));
                return FVector::Distance(Point,Heads[j]->GetComponentTransform().TransformPosition(CityTool::Grip("MoonBroom",R)));
            };
            auto Height=[&](int32 j){
                const auto Box=Heads[j]->GetStaticMesh()->GetBoundingBox().TransformBy(Heads[j]->GetComponentTransform());
                return Box.Min.Z-R->GetActorLocation().Z-CityTool::FloorZ(R);
            };
            UE_LOG(LogTemp,Display,TEXT("CITY_BRUSH epoch=%d model=%d local=%d gap=%.4f radius=%.4f floor=%.4f,%.4f palm=%.4f,%.4f crouch=%d yaw=%.2f speed=%.2f t=%.4f"),
                S->D.Epoch,Preset+1,int32(R->IsLocallyControlled()),Gap,41.6*FMath::Max(A.GetScale3D().X,B.GetScale3D().X),
                Height(0),Height(1),GapToPalm(0),GapToPalm(1),int32(R->bIsCrouched),R->GetActorRotation().Yaw,R->GetVelocity().Size2D(),Now);
        }
    }
    if(ContactStudy&&S&&R&&PS&&Preset>=0&&S->D.Id==46&&RescueMix>.999f&&
        (RescuePose==5||RescuePose==6)&&LeftMix>.98f&&RightMix>.98f){
        const bool Angler=RescuePose==5;
        const auto* Equipment=Angler?S->TideDisplay.Rod:S->TideDisplay.Net;
        if(IsValid(Equipment)&&Equipment->GetAttachParent()==R->GetRootComponent()){
            const double Deck=R->GetActorLocation().Z+CityTool::FloorZ(R)+.14;
            const auto SoleHeight=[&](bool Right){
                const auto Foot=GetSocketTransform(Right?"foot_r":"foot_l");
                const auto Ball=GetSocketTransform(Right?"ball_r":"ball_l");
                return FMath::Abs(Heel(int32(Right),Foot,Ball)-Deck);
            };
            // Compare the rendered wrist with the rubber grip on the rendered equipment.
            const auto GripGap=[&](bool Right){
                const auto Palm=GetSocketLocation(Right?"hand_r":"hand_l")+
                    (R->GetActorQuat()*CityTool::BodyFrame(R).GetRotation()).RotateVector(FVector(6.,Right?-2.:2.,-2.));
                const auto Touch=Equipment->GetComponentTransform().TransformPosition(Tide::Control(Angler,Right));
                return FVector::Distance(Palm,Touch);
            };
            UE_LOG(LogTemp,Display,TEXT("CITY_FISH_FEET epoch=%d model=%d local=%d prop=%s stage=%d load=%.4f haul=%d sole=%.4f,%.4f wrist=%.4f,%.4f t=%.4f"),
                S->D.Epoch,Preset+1,int32(R->IsLocallyControlled()),Angler?TEXT("Rod"):TEXT("Net"),S->D.Stage,
                Tide::Load(S->D,Now),int32(Tide::Scooping(S->D,Now)),SoleHeight(false),SoleHeight(true),GripGap(false),GripGap(true),Now);
        }
    }
    if(ContactStudy&&S&&(Seat==4||R)&&!PropName.IsEmpty()&&(LeftMix>.98f||RightMix>.98f)){
        const FTransform Reference=GetOwner()->GetActorTransform();
        const auto Chair=(Seat==4&&Source->GetAttachParent())?Source->GetAttachParent()->GetComponentTransform():Reference;
        // Use the grip locations on the mower itself, independently of the arm solver.
        auto Delta=[&](bool Right){
            if((Right?RightMix:LeftMix)<.98f)return -1.;
            const FVector Goal=Seat==4?Chair.TransformPosition({-25.3,Right?29.1:-29.1,133.4}):
                Reference.TransformPosition(Right?RightGoal:LeftGoal);
            return FVector::Distance(Goal,GetSocketLocation(Right?TEXT("hand_r"):TEXT("hand_l")));
        };
        double RestError=0.;
        if(Seat==4){
            const double LeftFoot=FVector::Distance(Chair.TransformPosition({-13.9,-27.2,76.1}),GetSocketLocation(TEXT("foot_l")));
            const double RightFoot=FVector::Distance(Chair.TransformPosition({-13.9,27.2,76.1}),GetSocketLocation(TEXT("foot_r")));
            RestError=FMath::Max(LeftFoot,RightFoot);
        }
        if(R&&FMath::Max(Delta(false),Delta(true))>.90){
            const FVector Lag=Source->GetRelativeLocation()-R->GetBaseTranslationOffset();
            const auto Rotate=CityTool::BodyFrame(R).Rotator();
            UE_LOG(LogTemp,Display,TEXT("CITY_GRIP_GAP room=%02d model=%d prop=%s l=%.4f r=%.4f alpha=%.4f/%.4f reach=%.4f stance=%d speed=%.3f lag=%.2f,%.2f,%.2f turn=%.2f t=%.4f"),
                S->D.Id,Preset+1,*PropName,Delta(false),Delta(true),LeftMix,RightMix,HandError,R->MotionState,R->GetVelocity().Size2D(),Lag.X,Lag.Y,Lag.Z,Rotate.Yaw,Now);
        }
        UE_LOG(LogTemp,Display,TEXT("CITY_HAND_SAMPLE room=%02d epoch=%d model=%d local=%d slot=%d prop=%s l=%.4f r=%.4f pedal=%.4f t=%.4f"),
            S->D.Id,S->D.Epoch,Preset+1,int32(R&&R->IsLocallyControlled()),Seat,*PropName,Delta(false),Delta(true),RestError,Now);
    }
    if(R&&PS&&Winch::Active(S->D)&&PS->GetPlayerId()==S->D.Partner&&FParse::Param(FCommandLine::Get(),TEXT("CitySuite"))){
        const double t=Winch::Phase(S->D,Now);
        if(t>=Winch::Contact&&t<=Winch::Return){
            const FVector Grip=R->GetActorTransform().InverseTransformPosition(GetSocketLocation("hand_r"))+FVector(6.,-2.,-2.);
            const FVector Plane=S->Bay().World(Winch::Grip(t));
            const double Delta=FVector::Distance(Plane,R->GetActorTransform().TransformPosition(Grip));
            UE_LOG(LogTemp,Display,TEXT("CITY_HANDLE_CONTACT t=%.3f angle=%.3f error=%.3f reach=%.3f"),t,Winch::Roll(t),Delta,HandError);
        }
    }
    if(R&&PS&&Loft::Active(S->D)&&PS->GetPlayerId()==S->D.Owner&&FParse::Param(FCommandLine::Get(),TEXT("CitySuite"))&&GFrameCounter%4==0){
        const auto Plan=Loft::Sample(S->D,Now);
        if(Plan.Ink>.999){
            const auto Actor=R->GetActorTransform();
            const FVector Left=Actor.InverseTransformPosition(GetSocketLocation("foot_l"));
            const FVector Right=Actor.InverseTransformPosition(GetSocketLocation("foot_r"));
            const double ErrorL=FVector::Distance(Left,Plan.Feet[0]),ErrorR=FVector::Distance(Right,Plan.Feet[1]);
            const FVector HandL=Actor.InverseTransformPosition(GetSocketLocation("hand_l"))+FVector(6.,2.,-2.);
            const FVector HandR=Actor.InverseTransformPosition(GetSocketLocation("hand_r"))+FVector(6.,-2.,-2.);
            const double ErrorH=FMath::Max(FVector::Distance(HandL,Plan.Hands[0]),FVector::Distance(HandR,Plan.Hands[1]));
            UE_LOG(LogTemp,Display,TEXT("CITY_LADDER time=%.3f rise=%.2f socket=%.2f foot_l=%.3f foot_r=%.3f wrist=%.3f limit=%.3f hand=%.3f"),Loft::Elapsed(S->D,Now),Plan.Height,Plan.Socket,ErrorL,ErrorR,ErrorH,PedalError,HandError);
        }
    }
#endif
    Mask->SetVisibility(Dressed);Eyes->SetVisibility(Dressed);
    LeftBand->SetVisibility(Dressed);RightBand->SetVisibility(Dressed);
    if(R&&PS&&S->D.Id==29&&S->D.Partner==PS->GetPlayerId())if(auto* Hat=S->Fixtures.FindRef("Rally")){
        const auto HeadPose=GetSocketTransform(TEXT("head"));
        const FQuat HatOrientation=HeadPose.GetRotation()*Neutral.Inverse();
        const double Height=Dressed&&Mask->GetStaticMesh()?Mask->GetStaticMesh()->GetBoundingBox().Max.Z*K:19.;
        Hat->SetWorldTransform(FTransform(HatOrientation,HeadPose.GetLocation()+HatOrientation.RotateVector({1.,0.,Height-2.7}),FVector(.846*K)));
    }
    if(!Dressed)return;
    const auto HeadTF=GetSocketTransform(TEXT("head"));
    FQuat Neck=HeadTF.GetRotation()*Neutral.Inverse();
    if(Seat>=0&&Seat<4){
        const FBox Box=Mask->GetStaticMesh()->GetBoundingBox().TransformBy(FTransform(Neck,HeadTF.GetLocation(),FVector(K)));
        RoofMargin=GetOwner()->GetActorLocation().Z+82.5f-Box.Max.Z;
    }
    if((R&&PropName.Len()>0)||PropName=="Wave"){
        double Nod=FMath::Min(1.f,LeftMix+RightMix)*(PropName=="Wave"?6.:-8.);
        Neck=Neck*FRotator(Nod,0,0).Quaternion();
    }
    Mask->SetWorldTransform(FTransform(Neck,HeadTF.GetLocation(),FVector(K)));
    const bool IsDown=R&&PS&&S->D.Id==17&&S->D.Owner==PS->GetPlayerId()&&!S->D.Won;
    int Expression=IsDown?4:S->D.Won?1:PropName=="Wave"?3:R&&R->MotionState==6?2:0;
    if(CurrentEye!=Expression){
        CurrentEye=Expression;Eyes->SetStaticMesh(Glyphs[CurrentEye]);
    }
    const double B=FMath::Fmod(Now+.492*Preset,4.75);
    double Blink=FMath::Clamp(FMath::Abs(B-.128)/.078,.075,1.);
    if(IsDown||S->D.Won)Blink=1.;
    const double Wide=InWorkshop?.862:1.;
    const double Tall=Blink*(InWorkshop?.894:1.);
    Eyes->SetRelativeLocation(FVector(InWorkshop?-.16:0.,0,(InWorkshop?7.04:7.46)-7.46*Tall));
    Eyes->SetRelativeScale3D(FVector(1,Wide,Tall));
    for(bool Right:{false,true}){
        FVector Shoulder=GetSocketLocation(Right?"upperarm_r":"upperarm_l");
        FVector Elbow=GetSocketLocation(Right?"lowerarm_r":"lowerarm_l");
        if(FVector::DistSquared(Shoulder,Elbow)<2.)continue;
        FQuat Axis=FQuat::FindBetweenNormals(FVector::UpVector,(Elbow-Shoulder).GetSafeNormal());
        static const double Widths[]={1.01,1.164,.84,1.35,1.04,.86,.99,1.04,.95,.974};
        double W=Widths[Preset]*Scale;
        (Right?RightBand:LeftBand)->SetWorldTransform(FTransform(Axis,FMath::Lerp(Shoulder,Elbow,.547),FVector(W,W,.88*Scale)));
    }
}

#if WITH_EDITOR
FVector UCityRig::ShellCeiling()const{
    if(!WearingWorkshopShell())return FVector::ZeroVector;
    const UStaticMesh* Shell=Mask->GetStaticMesh();
    const auto& TF=Mask->GetComponentTransform();
    const double BoxTop=Shell->GetBoundingBox().TransformBy(TF).Max.Z;
    const auto* Render=Shell->GetRenderData();
    if(Render&&Render->LODResources.Num()){
        const auto& Points=Render->LODResources[0].VertexBuffers.PositionVertexBuffer;
        if(Points.GetAllowCPUAccess()&&Points.GetVertexData()&&Points.GetNumVertices()){
            const auto Axis=TF.GetRotation().UnrotateVector(FVector::UpVector)*TF.GetScale3D();
            double Z=-1.e6;
            for(uint32 J=0;J<Points.GetNumVertices();++J)
                Z=FMath::Max(Z,FVector::DotProduct(Axis,FVector(Points.VertexPosition(J))));
            return FVector(Z+TF.GetTranslation().Z,BoxTop,Points.GetNumVertices());
        }
    }
    return FVector(BoxTop,BoxTop,0.);
}
#endif
bool UCityRig::WearingWorkshopShell()const{
    return Mask&&Mask->IsVisible()&&WorkshopShell&&Mask->GetStaticMesh()==WorkshopShell.Get();
}
float UCityRig::HelmetHeight()const{
    const auto* Player=Cast<ACoopCharacter>(GetOwner());
    if(!IsValid(Mask)||!Mask->GetStaticMesh()||!Player)return 0.f;
    const double Z=Player->GetActorLocation().Z-Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    const auto Box=Mask->GetStaticMesh()->GetBoundingBox().TransformBy(Mask->GetComponentTransform());
    return float(Box.Max.Z-Z);
}
FString UCityRig::AnimationTrace()const{
    FString Data;
#if WITH_EDITOR && !UE_BUILD_SHIPPING
    auto* Anim=Source?Source->GetAnimInstance():nullptr;
    auto* Graph=Anim?Cast<UAnimBlueprintGeneratedClass>(Anim->GetClass()):nullptr;
    if(!Graph)return Data;
    if(auto* Robot=Cast<ACoopCharacter>(GetOwner())){
        if(auto* S=GetWorld()->GetGameState<AFacilityState>()){
            for(auto& Slot:S->Implements){
                UStaticMeshComponent* Mesh=Slot.Key;
                if(!IsValid(Mesh)||Mesh->GetAttachParent()!=Robot->GetRootComponent()||Mesh->ComponentTags.Num()<2||!Mesh->GetStaticMesh())continue;
                const FName Kind=Mesh->ComponentTags[1];
                const bool R=Slot.Value.GetLocation().Y>=0;
                const FVector Grip=Mesh->GetComponentTransform().TransformPosition(CityTool::Grip(Kind,Robot));
                const FVector Palm=GetSocketLocation(R?"hand_r":"hand_l")+Robot->GetActorQuat().RotateVector({6.,R?-2.:2.,-2.});
                const FBox ImplementBounds=Mesh->GetStaticMesh()->GetBoundingBox().TransformBy(Mesh->GetComponentTransform());
                const double Height=ImplementBounds.Min.Z-Robot->GetActorLocation().Z-CityTool::FloorZ(Robot);
                Data+=FString::Printf(TEXT("Tool/%s/%d/%.4f/%.4f "),*Kind.ToString(),R?1:0,FVector::Dist(Grip,Palm),Height);
            }
        }
    }
    for(const auto* Field:Graph->GetAnimNodeProperties()){
        if(Field->Struct==FAnimNode_BlendListByInt::StaticStruct()){
            auto* Node=Field->ContainerPtrToValuePtr<FAnimNode_BlendListByInt>(Anim);
            const int I=Node->GetActiveChildIndex();
            auto& Times=Node->GetBlendTimes();
            Data=FString::Printf(TEXT("%d/%.3f "),I,Times.IsValidIndex(I)?Times[I]:-1.f)+Data;
        }
        if(Field->Struct->IsChildOf(FAnimNode_SequencePlayerBase::StaticStruct())){
            auto* Node=Field->ContainerPtrToValuePtr<FAnimNode_SequencePlayerBase>(Anim);
            const float W=Node->GetCachedBlendWeight();
            if(W>.001f&&Node->GetSequence())Data+=FString::Printf(TEXT("%s/%.3f/%.3f "),*Node->GetSequence()->GetName(),Node->GetAccumulatedTime(),W);
        }
    }
#endif
    return Data;
}

void UCityRig::Duck(ACoopCharacter* R,int Head,double Scale,const FQuat& Neutral){
    using V=FVector;
    const auto& M=Source->GetComponentSpaceTransforms();
    const auto& Ref=Source->GetSkeletalMeshAsset()->GetRefSkeleton();
    const int Pelvis=GetBoneIndex("pelvis"),Spine=GetBoneIndex("spine_01"),Neck=GetBoneIndex("neck_01");
    if(!M.IsValidIndex(Pelvis)||!M.IsValidIndex(Neck)||!M.IsValidIndex(Spine)||!M.IsValidIndex(Head)||!Mask->GetStaticMesh())return;
    const FTransform Space=GetComponentTransform();
    auto LocalDir=[&](V P){return Space.InverseTransformVectorNoScale(R->GetActorQuat().RotateVector(P));};
    const FQuat Tilt(LocalDir({0,1,0}),FMath::DegreesToRadians(17.*DuckWeight));
    const auto Pivot=M[Spine].GetLocation();
    V Skull=Pivot+Tilt.RotateVector(M[Neck].GetLocation()-Pivot)+(M[Head].GetLocation()-M[Neck].GetLocation());
    FTransform Hull(Space.GetRotation()*M[Head].GetRotation()*Neutral.Inverse(),Space.TransformPosition(Skull),V(Scale));
    const auto Z=Mask->GetStaticMesh()->GetBoundingBox().TransformBy(Hull).Max.Z;
    const double Floor=R->GetActorLocation().Z-R->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    const double Shorten=FMath::Clamp(Z-Floor-130.8,0.,48.)*DuckWeight;
    const V Drop=Space.InverseTransformVector(R->GetActorQuat().RotateVector(V(-6.4*DuckWeight,0,-Shorten)));
    const int Base=Ref.GetParentIndex(Pelvis);
    if(!M.IsValidIndex(Base))return;
    BoneSpaceTransforms[Pelvis].AddToTranslation(M[Base].InverseTransformVector(Drop));
    auto Twist=[&](int Joint,const FQuat& Q){
        const FQuat Parent=M[Ref.GetParentIndex(Joint)].GetRotation();
        BoneSpaceTransforms[Joint].SetRotation((Parent.Inverse()*Q*M[Joint].GetRotation()).GetNormalized());
    };
    Twist(Spine,Tilt);Twist(Neck,Tilt.Inverse());
    // Preserve the animated ankle positions and rotations as the hips sink towards the floor.
    for(bool Right:{false,true}){
        const int A=GetBoneIndex(Right?"thigh_r":"thigh_l"),B=GetBoneIndex(Right?"calf_r":"calf_l"),C=GetBoneIndex(Right?"foot_r":"foot_l");
        if(!M.IsValidIndex(A)||!M.IsValidIndex(B)||!M.IsValidIndex(C))continue;
        V H=M[A].GetLocation(),K=M[B].GetLocation(),P=M[C].GetLocation();
        const double Thigh=V::Dist(H,K),Shin=V::Dist(K,P);
        if(FMath::Min(Thigh,Shin)<1.)continue;
        V To=P-(H+Drop);
        V Ray=To.GetSafeNormal();
        const double L=FMath::Clamp(To.Size(),FMath::Abs(Thigh-Shin)+.001,Thigh+Shin-.001);
        const V Rest=V::VectorPlaneProject(K-H,Ray).GetSafeNormal();
        const V Aim=V::VectorPlaneProject(LocalDir(V(1,Right?.23:-.23,0)),Ray).GetSafeNormal();
        V Normal=FMath::Lerp(Rest,Aim,double(DuckWeight)).GetSafeNormal();
        const double F=(L*L+Thigh*Thigh-Shin*Shin)/(2*L);
        V UpperLeg=Ray*F+Normal*FMath::Sqrt(FMath::Max(0.,Thigh*Thigh-F*F));
        FQuat Up=FQuat::FindBetweenVectors(K-H,UpperLeg)*M[A].GetRotation();
        FQuat Low=FQuat::FindBetweenVectors(P-K,Ray*L-UpperLeg)*M[B].GetRotation();
        BoneSpaceTransforms[A].SetRotation((M[Ref.GetParentIndex(A)].GetRotation().Inverse()*Up).GetNormalized());
        BoneSpaceTransforms[B].SetRotation((Up.Inverse()*Low).GetNormalized());
        BoneSpaceTransforms[C].SetRotation((Low.Inverse()*M[C].GetRotation()).GetNormalized());
    }
    LowPose.SetNumUninitialized(BoneSpaceTransforms.Num());
    for(int j=0;j<BoneSpaceTransforms.Num();++j){
        const int Parent=Ref.GetParentIndex(j);
        LowPose[j]=Parent<0?BoneSpaceTransforms[j]:BoneSpaceTransforms[j]*LowPose[Parent];
    }
}

void UCityRig::Assist(ACoopCharacter* R,int32 Pose,double Now,float Dt){
    using V=FVector;
    if(Pose>0)RescuePose=Pose;
    RescueMix=FMath::FInterpConstantTo(RescueMix,Pose>0?1.f:0.f,Dt,Pose==3?5.5f:3.8f);
    double T=FMath::SmoothStep(0.,1.,double(RescueMix));
    const bool Rest=RescuePose==1, Medic=RescuePose==2;
    const bool Climbing=RescuePose==4;
    const bool Casting=RescuePose==5,Landing=RescuePose==6;
    const bool Shore=Casting||Landing;
    const auto& Trial=GetWorld()->GetGameState<AFacilityState>()->D;
    const double Pull=Shore&&Trial.Id==46?Tide::Load(Trial,Now):0.;
    const Loft::FPose Climb=Pose==4?Loft::Sample(GetWorld()->GetGameState<AFacilityState>()->D,Now):Loft::FPose{};
    if(Climbing){T*=Climb.Ink;if(T<.002)return;}
    const auto& Ref=Source->GetSkeletalMeshAsset()->GetRefSkeleton();
    auto Build=[&](){
        LowPose.SetNumUninitialized(BoneSpaceTransforms.Num());
        for(int j=0;j<BoneSpaceTransforms.Num();++j){
            const int Parent=Ref.GetParentIndex(j);
            LowPose[j]=Parent<0?BoneSpaceTransforms[j]:BoneSpaceTransforms[j]*LowPose[Parent];
        }
    };
    Build();
    const auto& M=LowPose;
    const auto Space=GetComponentTransform();
    auto Local=[&](V P){return Space.InverseTransformPosition(R->GetActorTransform().TransformPosition(P));};
    auto Vector=[&](V W){return Space.InverseTransformVectorNoScale(R->GetActorQuat().RotateVector(W));};
    const int Pelvis=GetBoneIndex("pelvis"),Spine=GetBoneIndex("spine_01"),Skull=GetBoneIndex("head");
    if(!M.IsValidIndex(Pelvis)||!M.IsValidIndex(Spine)||!M.IsValidIndex(Skull))return;
    const int Base=Ref.GetParentIndex(Pelvis);
    if(!M.IsValidIndex(Base))return;
    const double Wave=FMath::Sin(Now*4.2+Preset*1.8);
    const double LadderHip=FMath::Min(Climb.Feet[0].Z,Climb.Feet[1].Z)+72.55;
    const V Hip=Casting?V(-1.9-2.7*Pull,0.,-8.4-1.9*Pull):
        Landing?V(-3.6+2.9*Pull,0.,-9.8-11.7*Pull):
        Climbing?V(4.,0,LadderHip):Rest?V(-5.,0,-70.6):Medic?V(-3.8,0,-33.+.83*Wave):V(12.,0,-23.5+1.32*Wave);
    const V Shift=T*(Local(Hip)-M[Pelvis].GetLocation());
    BoneSpaceTransforms[Pelvis].AddToTranslation(M[Base].InverseTransformVector(Shift));
    auto Tilt=[&](int Bone,double Degrees){
        const auto Parent=M[Ref.GetParentIndex(Bone)].GetRotation();
        FQuat Turn(Vector({0.,1.,0.}),FMath::DegreesToRadians(T*Degrees));
        if(Shore&&Bone==Skull)Turn=FQuat(Vector(V::UpVector),FMath::DegreesToRadians(T*(Landing?-6.:8.+16.*Pull)))*Turn;
        BoneSpaceTransforms[Bone].SetRotation((Parent.Inverse()*Turn*M[Bone].GetRotation()).GetNormalized());
    };
    Tilt(Spine,Casting?-2.6-5.5*Pull:Landing?5.2+6.5*Pull:Climbing?8.:Rest?-13.:Medic?12.2:5.);
    Tilt(Skull,Casting?4.+4.3*Pull:Landing?2.7-8.8*Pull:Climbing?-7.:Rest?23.:Medic?3.7:-6.);
    PedalError=0;
    for(bool Right:{false,true}){
        const int A=GetBoneIndex(Right?"thigh_r":"thigh_l"),B=GetBoneIndex(Right?"calf_r":"calf_l"),C=GetBoneIndex(Right?"foot_r":"foot_l");
        if(!M.IsValidIndex(A)||!M.IsValidIndex(B)||!M.IsValidIndex(C))continue;
        const double Side=Right?1.:-1.;
        const V H=M[A].GetLocation(),K=M[B].GetLocation(),P=M[C].GetLocation();
        const double Thigh=V::Dist(H,K),Calf=V::Dist(K,P);
        if(FMath::Min(Thigh,Calf)<1.)continue;
        V Goal=Climbing?Climb.Feet[Right?1:0]:Rest?V(65.,Side*21.,-77.):Medic?V(Right?-30.:31.,Side*19.,-76.):V(29.,Side*33.,-65.+Wave*2.);
        FQuat FootHeading=M[C].GetRotation();
        if(Shore){
            const int ToeBone=GetBoneIndex(Right?"ball_r":"ball_l");
            if(!M.IsValidIndex(ToeBone)||Ref.GetParentIndex(ToeBone)!=C||Preset<0)continue;
            // No mesh-specific contact frames in this source edition.
            const auto& ToePose=BoneSpaceTransforms[ToeBone];
            auto Fitted=M[C];Fitted.SetRotation(FootHeading);
            const FTransform Foot=Fitted*Space;
            const double Rise=Foot.GetLocation().Z-Heel(int(Right),Foot,ToePose*Foot);
            const double Deck=CityTool::FloorZ(R)+.14;
            Goal=V(Right?-12.6:Landing?20.4:14.2,Side*(Landing?18.8:16.1),Deck+Rise);
        }
        const V Point=FMath::Lerp(P,Local(Goal),T);
        const V To=Point-H-Shift;
        const double Travel=FMath::Clamp(To.Size(),FMath::Abs(Thigh-Calf)+.001,Thigh+Calf-.02);
        const auto Ray=To.GetSafeNormal();
        const double Along=(Travel*Travel+Thigh*Thigh-Calf*Calf)/(2*Travel);
        const V Knee=Rest?V(1.,Side*.21,1.):Medic&&Right?V(1.,.24,-1.):V(1.,Side*.212,.51);
        V Axis=FMath::Lerp(V::VectorPlaneProject(K-H,Ray).GetSafeNormal(),V::VectorPlaneProject(Vector(Knee),Ray).GetSafeNormal(),T).GetSafeNormal();
        const V Upper=Ray*Along+Axis*FMath::Sqrt(FMath::Max(0.,Thigh*Thigh-Along*Along));
        FQuat Up=FQuat::FindBetweenVectors(K-H,Upper)*M[A].GetRotation();
        FQuat Down=FQuat::FindBetweenVectors(P-K,Ray*Travel-Upper)*M[B].GetRotation();
        FQuat Toe(Vector(V::RightVector),FMath::DegreesToRadians(T*(Climbing||Shore?0.:Rest?-56.:Medic?(Right?39.:0.):24.)));
        BoneSpaceTransforms[A].SetRotation((M[Ref.GetParentIndex(A)].GetRotation().Inverse()*Up).GetNormalized());
        BoneSpaceTransforms[B].SetRotation((Up.Inverse()*Down).GetNormalized());
        BoneSpaceTransforms[C].SetRotation((Down.Inverse()*Toe*FootHeading).GetNormalized());
        PedalError=FMath::Max(PedalError,float(FMath::Abs(To.Size()-Travel)));
    }
    Build();
}

void UCityRig::Sit(ACityCar* Car,double Now){
    using V=FVector;
    const auto& M=Source->GetComponentSpaceTransforms();
    const auto& Ref=Source->GetSkeletalMeshAsset()->GetRefSkeleton();
    const int Pelvis=GetBoneIndex("pelvis"),Head=GetBoneIndex("head");
    const bool Cutter=Seat==4;
    const auto* Guest=Seat==5?Cast<ACoopCharacter>(GetOwner()):nullptr;
    if(!M.IsValidIndex(Pelvis)||!M.IsValidIndex(Head)||Seat<0||Seat>5||(!Guest&&!Cutter&&!Car))return;
    const int Base=Ref.GetParentIndex(Pelvis);
    if(!M.IsValidIndex(Base))return;
    const FTransform& Space=GetComponentTransform();
    const auto Chair=Guest?Guest->GetActorTransform():Cutter?Source->GetAttachParent()->GetComponentTransform():Car->Carriage->GetComponentTransform();
    const V Origin=Guest?V(0.,0.,-40.35):Cutter?V(-42.,0.,88.4):Car->RiderPoint(Seat);
    auto Local=[&](V P){return Space.InverseTransformPosition(Chair.TransformPosition(Origin+P));};
    auto Vector=[&](V P){return Space.InverseTransformVectorNoScale(Chair.TransformVectorNoScale(P));};
    double Pulse=FMath::Sin(Now*2.85+Preset*3.2);
    double Centre=Preset==2?18.5:Preset==9?22.:21.;
    if(Guest&&Preset==3)Centre=17.8;
    const V Shift=Local({Guest&&Preset==3?2.3:Preset==7?-7.:-3.2,0,Centre+.31*Pulse})-M[Pelvis].GetLocation();
    BoneSpaceTransforms[Pelvis].AddToTranslation(M[Base].InverseTransformVector(Shift));
    const auto Steer=(Guest||Cutter)?0.:Car->Helm->GetRelativeRotation().Roll/36.;
    const double Look=Seat==0?Steer*15.:11.*FMath::Sin(Now*.89+2.62*Seat)+Steer*8.;
    const double Pitch=(Seat==0?1.9:0.)+Pulse*1.91;
    FQuat Aim=FQuat(Vector(V::UpVector),FMath::DegreesToRadians(Look))*FQuat(Vector(V::RightVector),FMath::DegreesToRadians(Pitch));
    const auto SkullParent=M[Ref.GetParentIndex(Head)].GetRotation();
    BoneSpaceTransforms[Head].SetRotation((SkullParent.Inverse()*Aim*M[Head].GetRotation()).GetNormalized());
    PedalError=0;
    for(bool Right:{false,true}){
        const int A=GetBoneIndex(Right?"thigh_r":"thigh_l"),B=GetBoneIndex(Right?"calf_r":"calf_l"),C=GetBoneIndex(Right?"foot_r":"foot_l");
        if(!M.IsValidIndex(A)||!M.IsValidIndex(B)||!M.IsValidIndex(C))continue;
        const double Side=Right?1.:-1.;
        const V H=M[A].GetLocation(),K=M[B].GetLocation(),P=M[C].GetLocation();
        const double Thigh=V::Dist(H,K),Shin=V::Dist(K,P);
        if(FMath::Min(Thigh,Shin)<1.)continue;
        const double Press=Seat==0&&Right?FMath::Clamp(FMath::Abs(Car->Motion.Speed)/1550.,0.,1.):0.;
        double AnkleHeight=12.6;
        if(Guest&&Preset>=0){
            const int ToeIndex=GetBoneIndex(Right?"ball_r":"ball_l");
            if(M.IsValidIndex(ToeIndex)){
                const FTransform FootWorld=M[C]*Space;
                AnkleHeight=FootWorld.GetLocation().Z-Heel(int(Right),FootWorld,M[ToeIndex]*Space);
            }
        }
        const V Point=Guest?Local({36.,Side*15.,AnkleHeight-Guest->Rest.Drop}):Cutter?Local({28.1,Side*27.2,-12.3}):Local({34.+Press*2.,Side*(13.+(Seat>=2?.82:0.)),-17.7-Press*1.1});
        V To=Point-(H+Shift);
        if(Guest){
            // On high benches the ankles slide back until both soles reach the pavement.
            const V Forward=Vector(V::ForwardVector).GetSafeNormal();
            const double AlongSeat=V::DotProduct(Forward,To);
            const double SpanSq=FMath::Square(Thigh+Shin-1.2)-(To-Forward*AlongSeat).SizeSquared();
            if(SpanSq>=0.)To-=Forward*FMath::Max(0.,AlongSeat-FMath::Sqrt(SpanSq));
        }
        V Ray=To.GetSafeNormal();
        const double Dist=FMath::Clamp(To.Size(),FMath::Abs(Thigh-Shin)+.001,Thigh+Shin-.001);
        const V Pole=V::VectorPlaneProject(Vector(V(1,Side*.055,.58)),Ray).GetSafeNormal();
        const double Along=(Dist*Dist+Thigh*Thigh-Shin*Shin)/(2*Dist);
        const V Upper=Ray*Along+Pole*FMath::Sqrt(FMath::Max(0.,Thigh*Thigh-Along*Along));
        FQuat Up=FQuat::FindBetweenVectors(K-H,Upper)*M[A].GetRotation();
        FQuat Low=FQuat::FindBetweenVectors(P-K,Ray*Dist-Upper)*M[B].GetRotation();
        FQuat Toe=FQuat(Vector(V::RightVector),FMath::DegreesToRadians(Guest?0.:-13.+Press*8.));
        BoneSpaceTransforms[A].SetRotation((M[Ref.GetParentIndex(A)].GetRotation().Inverse()*Up).GetNormalized());
        BoneSpaceTransforms[B].SetRotation((Up.Inverse()*Low).GetNormalized());
        BoneSpaceTransforms[C].SetRotation((Low.Inverse()*Toe*M[C].GetRotation()).GetNormalized());
        PedalError=FMath::Max(PedalError,float(FMath::Abs(To.Size()-Dist)));
    }
    LowPose.SetNumUninitialized(BoneSpaceTransforms.Num());
    for(int j=0;j<BoneSpaceTransforms.Num();++j){
        const int Parent=Ref.GetParentIndex(j);
        LowPose[j]=Parent<0?BoneSpaceTransforms[j]:BoneSpaceTransforms[j]*LowPose[Parent];
    }
    HandError=0;
    double WaveAge=3.;
    if(Guest&&Guest->GetPlayerState()){
        if(auto* S=GetWorld()->GetGameState<AFacilityState>())for(const auto& Hello:S->Greetings)
            if(Hello.Epoch==S->D.Epoch&&Hello.Player==Guest->GetPlayerState()->GetPlayerId())
                WaveAge=FMath::Min(WaveAge,Now-Hello.Start);
    }
    const double WaveGain=FMath::SmoothStep(0.,.207,WaveAge)*(1.-FMath::SmoothStep(1.31,1.58,WaveAge));
    for(bool Right:{false,true}){
        const double Side=Right?1.:-1.;
        const V Point=Cutter?Chair.TransformPosition({-25.3,Side*29.1,133.4}):Seat==0?Car->Helm->GetComponentTransform().TransformPosition(V(-8.48+(.974-Space.GetScale3D().X)*11.28,Side*19.83,.91)):
            Chair.TransformPosition(Origin+V(18.7,Side*14.,32.8+Pulse*.27));
        V Goal=GetOwner()->GetActorTransform().InverseTransformPosition(Point);
        if(Guest){
            PropName=TEXT("Bench");
            if(Right&&WaveGain>.001){
                const double Beat=WaveAge*12.6;
                PropName=TEXT("Wave");
                Goal=FMath::Lerp(Goal,V(13.4,34.+8.*FMath::Sin(Beat),41.9+3.08*FMath::Cos(2.*Beat)),WaveGain);
            }
        }
        (Right?RightGoal:LeftGoal)=Goal;
        Solve(Goal,1.,Right);
    }
    LeftMix=RightMix=1.;if(!Guest)PropName=Cutter?TEXT("Cutter"):Seat==0?TEXT("Helm"):TEXT("Seat");
}

double UCityRig::Heel(int Side,const FTransform& Ankle,const FTransform& Toe)const{
    // Bone-height estimate only. Supply your own per-mesh calibration for accurate contacts.
    return FMath::Min(Ankle.GetLocation().Z,Toe.GetLocation().Z);

}
FVector UCityRig::SoleReport(bool Right)const{
    const auto& Patch=Support[Right?1:0];
    if(Seat==5&&Preset>=0)if(auto* R=Cast<ACoopCharacter>(GetOwner())){
        const double Deck=R->Rest.World.Z-40.35-R->Rest.Drop;
        return {1.,Heel(Right?1:0,GetSocketTransform(Right?"foot_r":"foot_l"),GetSocketTransform(Right?"ball_r":"ball_l"))-Deck,0.};
    }
    if(!Patch.Known||Preset<0)return {-1.,0.,0.};
    const double Visible=Heel(Right?1:0,GetSocketTransform(Right?"foot_r":"foot_l"),GetSocketTransform(Right?"ball_r":"ball_l"));
    return {Patch.Fixed?1.:0.,Visible-Patch.Reference,Patch.Clearance};
}
FVector UCityRig::SoleSource(bool Right)const{return Support[Right?1:0].LastBall;}

void UCityRig::Stand(ACoopCharacter* Robot,AFacilityState* S,float Dt){
    using V=FVector;
    auto* Movement=Robot->GetCharacterMovement();
    if(Preset<0||Preset>=10||!Movement||!Movement->IsMovingOnGround()||!Movement->CurrentFloor.IsWalkableFloor()||Dt<=0.f||Dt>.16f){
        for(auto& Patch:Support)Patch=FFooting{};
        return;
    }
    const auto& Trace=Movement->CurrentFloor.HitResult;
    const V Origin=Trace.ImpactPoint;
    const V Up=Trace.ImpactNormal;
    const auto Body=GetComponentTransform();
    const auto R=Robot->GetActorTransform();
    const auto& M=LowPose.IsEmpty()?Source->GetComponentSpaceTransforms():LowPose;
    const auto& Ref=Source->GetSkeletalMeshAsset()->GetRefSkeleton();
    const double Speed=Robot->GetVelocity().Size2D();
    const bool Squat=Robot->bIsCrouched;
    const bool Run=Robot->MotionState==int(ECoopMotion::Run);
    const bool Step=Robot->MotionState==int(ECoopMotion::Walk)||Robot->MotionState==int(ECoopMotion::CrouchWalk)||Run;
    const bool Forward=(Robot->GetActorForwardVector()|Robot->GetVelocity().GetSafeNormal2D())>.92;
    // The island collision plane is shared. Each venue has its own replaceable surface course.
    auto Finish=[&](V P){
        if(FMath::Abs(Origin.Z)>.82||Up.Z<.993)return .14;
        const double R2=P.SizeSquared2D();
        if(R2<4040.*4040.)return 7.91;
        if(FMath::Abs(P.X)<1120.&&P.Y>4850.&&P.Y<6890.)return 7.22;
        if(S->D.Id==1||!S->Library)return 1.79;
        const auto& Bay=S->Bay();
        auto Q=Bay.Local(P);
        if(Q.X<0||Q.X>Bay.Size.X*100||FMath::Abs(Q.Y)>Bay.Size.Y*50)return 1.72;
        switch(S->D.Id){
            case 46:return 7.16;
            case 2:case 10:case 21:case 32:case 36:case 37:case 39:return 4.63;
            default:return 5.44;
        }
    };
    for(int Side=0;Side<2;Side++){
        auto& Patch=Support[Side];
        const int A=GetBoneIndex(Side?"thigh_r":"thigh_l"),B=GetBoneIndex(Side?"calf_r":"calf_l");
        const int C=GetBoneIndex(Side?"foot_r":"foot_l"),D=GetBoneIndex(Side?"ball_r":"ball_l");
        if(!M.IsValidIndex(A)||!M.IsValidIndex(B)||!M.IsValidIndex(C)||!M.IsValidIndex(D))continue;
        const auto Ankle=M[C]*Body,Ball=M[D]*Body;
        const V Contact=Ball.GetLocation();
        V Pad=FMath::Lerp(Ankle.GetLocation(),Contact,.459);
        const double Z=Origin.Z-((Pad.X-Origin.X)*Up.X+(Pad.Y-Origin.Y)*Up.Y)/FMath::Max(.55,Up.Z);
        const double Height=Heel(Side,Ankle,Ball);
        const double Ground=FMath::Clamp(Z,Origin.Z-12.,Origin.Z+12.)+Finish(Pad);
        const double Gap=Height-Ground;
        const double BallSpeed=V::Dist2D(Contact,Patch.LastBall)/Dt;
        const bool Settled=Patch.Known&&V::Dist(Contact,Patch.LastBall)<FMath::Max(12.,Dt*1480.);
        const bool OnFlat=Up.Z>.94;
        const double Rate=(Height-Patch.LastHeight)/Dt;
        const double Along=R.InverseTransformPosition(Contact).X;
        const bool Allow=Settled&&Step&&Forward&&OnFlat&&Speed>53.;
        const bool Touch=Allow&&Gap<(Run?1.81:Squat?.68:Preset==8?3.86:Preset==6?1.86:1.24)
            &&BallSpeed<(Run?154.:Squat?48.:94.)&&Along>(Run?-58.:Squat?-23.:-38.)&&Rate<(Run?125.:74.);
        const bool Hold=Allow&&Gap<(Run?6.1:Squat?2.63:4.4)
            &&BallSpeed<(Run?306.:Squat?94.:189.)&&V::Dist2D(Patch.Plant,Contact)<(Run?8.4:6.67)&&Rate<(Run?168.:95.);
        if(Patch.Fixed&&!Hold)Patch.Fixed=false;
        else if(!Patch.Fixed&&Touch&&Patch.Offset.SizeSquared2D()<.53){
            Patch.Plant=Contact+Patch.Offset;
            Patch.Fixed=true;
        }
        Patch.LastBall=Contact;Patch.Known=true;Patch.LastHeight=Height;Patch.Reference=Ground;Patch.Clearance=Gap;
        if(Patch.Fixed)Patch.Offset=Patch.Plant-Contact;
        else if(Settled){
            Patch.Offset.Z=0;
            const double Ease=FMath::SmoothStep(-1.8,4.2,Gap);
            Patch.Offset=FMath::VInterpConstantTo(Patch.Offset,V::ZeroVector,Dt,Forward&&Step?22.+99.*Ease:65.);
        }
        else Patch.Offset=V::ZeroVector;
        // Keep authored foot roll and flight height when the toe releases. Resolve penetration even before plant.
        const bool AtRest=Speed<24.&&(Robot->MotionState==0||Robot->MotionState==int(ECoopMotion::CrouchIdle));
        const double Lower=Patch.Fixed||AtRest?1.:1.-FMath::SmoothStep(.36,3.19,Gap);
        Patch.Offset.Z=FMath::Clamp(-Gap*Lower,-6.91,19.28);
        if(Patch.Offset.SizeSquared()<1.e-6)continue;
        const V Hip=M[A].GetLocation(),Knee=M[B].GetLocation(),Foot=M[C].GetLocation();
        const double Thigh=V::Distance(Hip,Knee),Calf=V::Distance(Knee,Foot);
        if(FMath::Min(Thigh,Calf)<1.)continue;
        V Goal=Foot+Body.InverseTransformVector(Patch.Offset);
        // Keep the horizontal pivot at the end of a stride, allowing the heel to roll up as the leg extends.
        const V Vertical=Body.InverseTransformVectorNoScale(V::UpVector);
        const V Flat=V::VectorPlaneProject(Goal-Hip,Vertical);
        const double Span=FMath::Square(Thigh+Calf-.003)-Flat.SizeSquared();
        if(Span>0.&&((Goal-Hip)|Vertical)<-FMath::Sqrt(Span))Goal=Hip+Flat-Vertical*FMath::Sqrt(Span);
        const V Ray=(Goal-Hip).GetSafeNormal();
        const double Reach=FMath::Clamp(V::Dist(Goal,Hip),FMath::Abs(Calf-Thigh)+.001,Thigh+Calf-.001);
        const auto Natural=V::VectorPlaneProject(Knee-Hip,(Foot-Hip).GetSafeNormal());
        const V Aim=Body.InverseTransformVectorNoScale(R.TransformVectorNoScale({1.,Side?.18:-.18,.0}));
        V Bend=V::VectorPlaneProject(Natural,Ray).GetSafeNormal();
        if(Bend.IsNearlyZero())Bend=V::VectorPlaneProject(Aim,Ray).GetSafeNormal();
        if(Bend.IsNearlyZero())continue;
        const double Length=(Reach*Reach+Thigh*Thigh-Calf*Calf)/(2.*Reach);
        const V Femur=Ray*Length+Bend*FMath::Sqrt(FMath::Max(0.,Thigh*Thigh-Length*Length));
        const FQuat Top=FQuat::FindBetweenVectors(Knee-Hip,Femur)*M[A].GetRotation();
        const FQuat Bottom=FQuat::FindBetweenVectors(Foot-Knee,Ray*Reach-Femur)*M[B].GetRotation();
        BoneSpaceTransforms[A].SetRotation((M[Ref.GetParentIndex(A)].GetRotation().Inverse()*Top).GetNormalized());
        BoneSpaceTransforms[B].SetRotation((Top.Inverse()*Bottom).GetNormalized());
        BoneSpaceTransforms[C].SetRotation((Bottom.Inverse()*M[C].GetRotation()).GetNormalized());
    }
}
