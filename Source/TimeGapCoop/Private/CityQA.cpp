#include "Facility.h"
#include "ClockSurvey.h"
#include "TimeGallery.h"
#include "CityCar.h"
#include "CityRig.h"
#include "FrameStudy.h"
#include "BeltStudy.h"
#include "FootStudy.h"
#include "Components/StaticMeshComponent.h"
#include "CitySection.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "EngineUtils.h"
#include "UnrealClient.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"

int32 CitySeatSurvey(UWorld* World,const FString& Root);

void AFacilityState::CityQA(float Dt){
#if !UE_BUILD_SHIPPING
    using V=FVector;
    const bool Scene=FParse::Param(FCommandLine::Get(),TEXT("CityScene"));
    const bool Smoke=FParse::Param(FCommandLine::Get(),TEXT("CitySmoke"));
    if(!Scene&&!Smoke)return;
    if(!HasAuthority()||!Library||Library->Bays.Num()!=46||D.Marks.Num()<96)return;
    auto* PC=Cast<AFacilityController>(GetWorld()->GetFirstPlayerController());
    if(!PC||!PC->PlayerState||!PC->GetPawn())return;
    const FString Proof=FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()/TEXT("Proof"));
    auto Exit=[](){FPlatformMisc::RequestExit(false);};
    Clock+=Dt;
    if(Frame==0&&Clock<1.5)return;
    if(Frame==0){
        int N=0,I=0;
        for(TActorIterator<ACitySection> A(GetWorld());A;++A){++N;I+=A->Instances;}
        UE_LOG(LogTemp,Display,TEXT("CITY_SMOKE layers=%d instances=%d cars=%d start=%s"),N,I,Fleet.Num(),*PC->GetPawn()->GetActorLocation().ToCompactString());
        int Fail=0;
        if(Smoke){
            Fail+=CitySeatSurvey(GetWorld(),Proof);
            int Invalid=0;
            for(auto& Site:Library->Bays){
                const int J=Site.Number-1;
                const FVector2D Address(881.+(J/23)*251+131.,125.+(J%23)*24.8);
                const FVector2D Door(68.+(Site.Entry.X+75600.)*789./156800.,126.+(Site.Entry.Y+39450.)*451./100800.);
                if(PC->MapChoice(Address)!=Site.Number||PC->MapChoice(Door)!=Site.Number){
                    UE_LOG(LogTemp,Error,TEXT("CITY_MAP_WRONG_ADDRESS %02d"),Site.Number);++Invalid;
                }
            }
            UE_LOG(LogTemp,Display,TEXT("CITY_MAP_CHECK pins=46 names=46 faults=%d"),Invalid);
            Fail+=Invalid;
            if(FParse::Param(FCommandLine::Get(),TEXT("CityRoutingTest"))){
                // Record routes returned by the same Unreal catalog method the steering HUD calls.
                FString Grid=TEXT("from\tto\tnodes\tmetres\tentry_error_cm\tparking_error_cm\n");
                int Pairs=0,Errors=0;
                for(const auto& From:Library->Bays)for(const auto& To:Library->Bays){
                    if(To.Number==From.Number)continue;
                    const auto Path=Library->Route(From.Parking,To.Number);
                    ++Pairs;
                    if(Path.Num()<2){++Errors;continue;}
                    const double Entry=V::Dist2D(Path.Last(),To.Entry);
                    const double Park=V::Dist2D(Path.Last(1),To.Parking);
                    V LastPointOnStreet=From.Parking;double Distance=0.;FString Chain;
                    for(int i=0;i<Path.Num()-1;++i){
                        Distance+=V::Dist2D(LastPointOnStreet,Path[i]);LastPointOnStreet=Path[i];
                        if(i==Path.Num()-2&&To.Number!=1)continue;
                        const int Node=Library->Streets.IndexOfByPredicate([&](const V& Point){return Point.Equals(Path[i],.1);});
                        if(Node<0)++Errors;
                        if(i>0)Chain+=TEXT(",");
                        Chain+=FString::FromInt(Node);
                    }
                    if(Entry>.2||Park>.2)++Errors;
                    Grid+=FString::Printf(TEXT("%d\t%d\t%s\t%.5f\t%.5f\t%.5f\n"),From.Number,To.Number,*Chain,Distance/100.,Entry,Park);
                }
                if(!FFileHelper::SaveStringToFile(Grid,*(Proof/TEXT("RoadPairs.tsv")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))++Errors;
                UE_LOG(LogTemp,Display,TEXT("CITY_ROAD_PAIRS pairs=%d errors=%d"),Pairs,Errors);
                Fail+=Errors;
                FString CounterGrid=TEXT("from\tto\troad_m\tfoot_m\tturns\tend_error_cm\n");
                int Orders=0,Problems=0;
                for(const auto& From:Library->Counters)for(const auto& To:Library->Counters){
                    if(From.Number==To.Number)continue;
                    const auto Itinerary=Library->Route(From.Road,-To.Number);
                    ++Orders;
                    if(Itinerary.Num()<1){++Problems;continue;}
                    const double EndError=V::Dist2D(Itinerary.Last(),To.Stand);
                    const int Driving=FMath::Max(0,Itinerary.Num()-To.Trail.Num());
                    V Loc=From.Road;double Driven=0.,Paced=0.;
                    for(int j=0;j<Itinerary.Num();++j){
                        const double Step=V::Dist2D(Loc,Itinerary[j]);
                        if(j<Driving)Driven+=Step;else Paced+=Step;
                        Loc=Itinerary[j];
                    }
                    if(EndError>.2||Paced<.1||!FMath::IsFinite(Driven+Paced))++Problems;
                    CounterGrid+=FString::Printf(TEXT("%d\t%d\t%.5f\t%.5f\t%d\t%.5f\n"),From.Number,To.Number,Driven/100.,Paced/100.,Driving,EndError);
                }
                if(!FFileHelper::SaveStringToFile(CounterGrid,*(Proof/TEXT("CounterPairs.tsv")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))++Problems;
                UE_LOG(LogTemp,Display,TEXT("CITY_COUNTER_PAIRS orders=%d errors=%d"),Orders,Problems);
                Fail+=Problems;
            }
        }
        FCollisionQueryParams Ray(SCENE_QUERY_STAT(TestSurface),false,this);
        Ray.AddIgnoredActor(PC->GetPawn());
        for(ACityCar* Car:Fleet)if(Car)Ray.AddIgnoredActor(Car);
        int RoadFaults=0,FootFaults=0,RoadCount=0,ParkingFaults=0,FootCount=0,GroundChecks=0;
        auto Traverse=[&](int Key,V A,V B,bool Car,bool Park=false){
            if(V::DistSquared2D(A,B)<1.)return;
            const V Rise(0,0,Car?105.:94.);
            const auto Sweep=Car?FCollisionShape::MakeBox(V(177,96,85)):FCollisionShape::MakeCapsule(34,88);
            FHitResult H;
            bool Blocked=false;
            V Last=A;
            const bool Graded=Car&&!Park&&FMath::Max(A.X,B.X)<-54300.&&FMath::Min(A.Y,B.Y)>31000.;
            const int Count=FMath::CeilToInt(V::Dist(A,B)/(Graded?24.:90.));
            const auto Rotation=(B-A).Rotation().Quaternion();
            for(int j=0;j<=Count&&!Blocked;++j){
                FHitResult Floor;
                V P=FMath::Lerp(A,B,j/double(Count));
                if(Graded)P.Z=Last.Z;
                const bool Good=GetWorld()->LineTraceSingleByChannel(Floor,P+Rise,P-V(0,0,80),ECC_WorldStatic,Ray)
                   &&Floor.ImpactNormal.Z>(Graded?.976:.74)
                   &&FMath::Abs(Floor.Location.Z-P.Z)<(Graded?9.:(Car?20.:36.));
                ++GroundChecks;
                if(!Good){Blocked=true;H=Floor;H.Location=P;H.Location.Z=Floor.Location.Z;break;}
                if(Graded)P.Z=Floor.ImpactPoint.Z;
                if(j>0)Blocked=GetWorld()->SweepSingleByChannel(H,Last+Rise,P+Rise,Rotation,Car?ECC_WorldDynamic:ECC_Pawn,Sweep,Ray);
                Last=P;
            }
            if(Car){if(Park)ParkingFaults+=Blocked;else {RoadFaults+=Blocked;++RoadCount;}}
            else{FootFaults+=Blocked;++FootCount;}
            if(Blocked){
                UE_LOG(LogTemp,Warning,TEXT("CITY_BLOCKED kind=%s key=%d at=%s item=%s comp=%s"),Car?(Park?TEXT("park"):TEXT("road")):TEXT("foot"),Key,*H.Location.ToCompactString(),*GetNameSafe(H.GetActor()),*GetNameSafe(H.GetComponent()));
            }
        };
        const auto& Streets=Library->Streets;const auto& Roads=Library->Roads;
        if(Smoke)for(int j=0;j+1<Roads.Num();j+=2){
            int A=Roads[j],B=Roads[j+1];
            if(!Streets.IsValidIndex(A)||!Streets.IsValidIndex(B)){++RoadFaults;continue;}
            Traverse(j/2,Streets[A],Streets[B],true);
        }
        for(const auto& B:Library->Bays){
            if(Smoke&&B.Number>1&&Streets.IsValidIndex(B.Stop)){
                Traverse(B.Number,Streets[B.Stop],B.Parking,true,true);
                Traverse(B.Number,B.Parking,B.World(V(220,0,0)),false);
            }
            auto Path=Library->Route(Library->Bays[0].Parking,B.Number);
            bool Ok=!Path.IsEmpty();
            for(int J=0;J<4;J++){
                V S=B.Spawn(J);
                FHitResult Hit;
                bool Solid=GetWorld()->LineTraceSingleByChannel(Hit,S,S-V(0,0,220),ECC_Visibility,Ray)&&Hit.ImpactNormal.Z>.8&&FMath::Abs(Hit.Location.Z)<15;
                bool Clear=!GetWorld()->OverlapBlockingTestByChannel(S,FQuat::Identity,ECC_Pawn,FCollisionShape::MakeCapsule(34,88),Ray);
                if(!Solid||!Clear){
                    UE_LOG(LogTemp,Warning,TEXT("CITY_BAD_SPAWN %02d %d floor=%d clear=%d z=%.2f"),B.Number,J,Solid,Clear,Hit.Location.Z);Ok=false;
                }
            }
            if(!Ok)++Fail;
            UE_LOG(LogTemp,Display,TEXT("CITY_GATE %02d path=%d ready=%d"),B.Number,Path.Num(),Ok);
        }
        UE_LOG(LogTemp,Display,TEXT("CITY_SURFACE gates=46 bad=%d"),Fail);
        if(Smoke){
            int AccessBad=0,Segments=0,PavingSamples=0;
            double MaxRise=0.;
            int CasesBad=0;
            int SegmentsBad=0;
            const auto Collection=TimeGallery::Address();
            auto Survey=[&](V From,V To){
                return GetWorld()->SweepTestByChannel(From,To,FQuat::Identity,ECC_Pawn,FCollisionShape::MakeCapsule(36.,86.),Ray);
            };
            for(int Index=1;Index<=46;Index++){
                const double A=TimeGallery::Heading(Index);
                const V Sample=TimeGallery::At(A,1260.,145.8);
                const V OnFloor=TimeGallery::At(A,1139.,145.8);
                FHitResult F;
                bool Good=TimeGallery::Sample(Sample)==Index&&GetWorld()->LineTraceSingleByChannel(F,Sample,Sample-V(0,0,200),ECC_WorldStatic,Ray)
                    &&F.ImpactNormal.Z>.95&&FMath::Abs(F.ImpactPoint.Z-55.)<2.;
                if(!Good||Survey(OnFloor,Sample)||Survey(Sample,TimeGallery::At(A+6.9,1260.,145.8)))CasesBad++;
            }
            for(int Side:{-1,1}){
                V Prev=TimeGallery::Center()+V(0,Side*2890.,98.);
                for(int Riser=1;Riser<=40;Riser++){
                    const double Y=2890.-Riser*41.;
                    V P=TimeGallery::Center()+V(0,Side*Y,198.);
                    FHitResult F;
                    if(!GetWorld()->LineTraceSingleByChannel(F,P,P-V(0,0,211.),ECC_WorldStatic,Ray)||F.ImpactNormal.Z<.8){++SegmentsBad;continue;}
                    P.Z=F.ImpactPoint.Z+100.;
                    if(FMath::Abs(Prev.Z-P.Z)>41.||Survey(Prev+V(0.,0.,11.),P+V(0.,0.,11.)))++SegmentsBad;
                    Prev=P;
                }
            }
            const auto GalleryRoute=Library->Route(Library->Bays[0].Parking,TimeGallery::RouteID);
            UE_LOG(LogTemp,Display,TEXT("CITY_GALLERY cases=46 faults=%d steps=80 blocked=%d route=%d"),CasesBad,SegmentsBad,GalleryRoute.Num());
            if(CasesBad||SegmentsBad||GalleryRoute.Num()<=Collection.Trail.Num())++Fail;
            for(const auto& Stop:Library->Counters){
                V Last=Stop.Road;
                bool Fault=Library->Route(Library->Bays[0].Parking,-Stop.Number).IsEmpty();
                for(const auto& P:Stop.Trail){
                    const int Count=FMath::Max(1,FMath::CeilToInt(V::Dist2D(Last,P)/27.));
                    V LastPaver=Last;
                    for(int j=0;j<=Count;++j){
                        V Here=FMath::Lerp(Last,P,j/double(Count));
                        FHitResult Floor;
                        ++PavingSamples;
                        const bool Solid=GetWorld()->LineTraceSingleByChannel(Floor,Here+V(0,0,97),Here-V(0,0,65),ECC_WorldStatic,Ray);
                        if(!Solid||Floor.ImpactNormal.Z<.82||FMath::Abs(Floor.Location.Z-Here.Z)>22.){
                            UE_LOG(LogTemp,Warning,TEXT("CITY_STOP_FLOOR address=%d pos=%s z=%.1f"),Stop.Number,*Here.ToCompactString(),Floor.Location.Z);
                            Fault=true;break;
                        }
                        Here.Z=Floor.ImpactPoint.Z;
                        if(j){
                            const double Rise=FMath::Abs(Here.Z-LastPaver.Z);
                            MaxRise=FMath::Max(MaxRise,Rise);
                            // Walk the top of a kerb with a full robot capsule at each step.
                            V Start=LastPaver,End=Here;
                            Start.Z=End.Z=FMath::Max(LastPaver.Z,Here.Z)+91.;
                            FHitResult H;
                            const auto RobotCapsule=FCollisionShape::MakeCapsule(34,88);
                            bool Blocked=GetWorld()->SweepSingleByChannel(H,Start,End,FQuat::Identity,ECC_Pawn,RobotCapsule,Ray);
                            // A rounded toe touches the kerb before the centre reaches the next tile.
                            // Allow a small step only if the contact is low and the entire capsule clears it.
                            if(Blocked&&H.ImpactPoint.Z<=FMath::Max(LastPaver.Z,Here.Z)+12.){
                                const V Lift(0.,0.,12.);
                                Blocked=GetWorld()->SweepSingleByChannel(H,Start+Lift,End+Lift,FQuat::Identity,ECC_Pawn,RobotCapsule,Ray);
                            }
                            if(Rise>18.||Blocked){
                                UE_LOG(LogTemp,Warning,TEXT("CITY_STOP_HIT address=%d pos=%s comp=%s rise=%.2f"),Stop.Number,*H.Location.ToCompactString(),*GetNameSafe(H.GetComponent()),Rise);
                                Fault=true;break;
                            }
                        }
                        LastPaver=Here;
                    }
                    ++Segments;Last=P;
                }
                if(Fault)++AccessBad;
            }
            UE_LOG(LogTemp,Display,TEXT("CITY_POST_PATHS desks=%d faults=%d segments=%d floor=%d rise_cm=%.2f"),Library->Counters.Num(),AccessBad,Segments,PavingSamples,MaxRise);
            Fail+=ClockSurvey::Park(GetWorld(),Ray,Proof);
            const int32 Hits=ClockSurvey::Walks(GetWorld(),Library->Promenades,Ray);
            UE_LOG(LogTemp,Display,TEXT("CITY_CLEARANCE roads=%d blocked=%d parkingBlocked=%d walks=%d footBlocked=%d groundSamples=%d"),RoadCount,RoadFaults,ParkingFaults,FootCount,FootFaults,GroundChecks);
            Fail+=AccessBad+Hits+RoadFaults+ParkingFaults+FootFaults;
            UE_LOG(LogTemp,Display,TEXT("CITY_SMOKE_RESULT failures=%d"),Fail);
            if(Fail)FPlatformMisc::RequestExitWithStatus(false,2);
            else Exit();
            return;
        }
        ++Frame;Clock=0;
    }
    if(!Scene)return;
#if WITH_EDITOR
    static TArray<FString> Rows;
    static TWeakObjectPtr<ACameraActor> Lens;
    static bool Set=false;
    static FCityFrameStudy Study;
    if(Rows.IsEmpty()){
        FString File=TEXT("Sample");
        FParse::Value(FCommandLine::Get(),TEXT("CameraSheet="),File);
        File=FPaths::GetBaseFilename(File);
        if(!FFileHelper::LoadFileToStringArray(Rows,*(FPaths::ProjectDir()/TEXT("QA")/(File+TEXT(".tsv"))))||Rows.IsEmpty()){Exit();return;}
        Lens=GetWorld()->SpawnActor<ACameraActor>();
        IFileManager::Get().MakeDirectory(*(Proof/TEXT("Views")),true);
    }
    if(!Rows.IsValidIndex(Frame-1)){if(Clock>.85){UE_LOG(LogTemp,Display,TEXT("CITY_CAMERA_COMPLETE %d"),Frame-1);Exit();}return;}
    TArray<FString> Col;Rows[Frame-1].ParseIntoArray(Col,TEXT("\t"),false);
    if(Col.Num()<10||Col[0].StartsWith(TEXT("#"))){Frame++;return;}
    auto F=[&](int i){return FCString::Atod(*Col[i]);};
    if(Set)Study.Record(Col[0]);
    if(!Set){
        int ID=F(1);
        if(auto* R=Cast<ACoopCharacter>(PC->GetPawn())){
            if(Col[0].StartsWith(TEXT("Crouch")))R->Crouch();
            else R->UnCrouch();
        }
        auto* PS=PC->GetPlayerState<ACoopPlayerState>();
        if(PS&&Col.Num()>=16&&(Col[0].Contains(TEXT("BootTest"))||Col[0].StartsWith(TEXT("Enamel")))){
            PS->Preset=FMath::Clamp(int(F(15)),0,9);
            PS->CityHelmet=Col.Num()<17||int(F(16))==1;
        }
        if(ID>0&&D.Id!=ID){Phase=ID==1?0:1;PS->Participates=ID>1;ResetBay(ID);}
        if(ID<0&&!InTown()){ResetBay(1);PS->Ready=true;GetWorld()->GetAuthGameMode<AFacilityMode>()->StartArc(PC);}
        PC->MapOpen=Col[0].StartsWith(TEXT("Atlas"));if(PC->MapOpen)PC->Cursor=7;
        auto To=[&](int i){V P=V(F(i),F(i+1),F(i+2))*100.;return ID>0?Bay().World(P):P;};
        if(Fleet.IsValidIndex(1)&&Fleet[1]){
            auto* Car=Fleet[1].Get();
            Showcase=ID==-2&&Col.Num()>=23?FMath::Clamp(int(F(22)),0,3):0;
            if(ID==-2&&Col.Num()>=17){
                if(Col.Num()>=21)Car->Dock(To(17),F(20));
                else if(!Car->SpawnPoint.Equals(Car->GetActorLocation(),1.))Car->Dock(Car->SpawnPoint,Car->SpawnAngle);
                Car->SeatPreview(int(F(15)),F(16),Col.Num()>=24&&F(23)>0.);
                if(Col.Num()>=22)Car->UpdateLights(F(21)==1,F(21)==2,F(16),0.);
            }else if(Car->ShowingCrew){
                Car->SeatPreview(-1,0);Car->Dock(Car->SpawnPoint,Car->SpawnAngle);
            }
        }
        if(Col.Num()>=14){
            V Stand=To(10);
            if(ID==39){
                FHitResult Ground;
                if(GetWorld()->LineTraceSingleByChannel(Ground,Stand+V(0,0,147),Stand-V(0,0,143),ECC_WorldStatic,
                        FCollisionQueryParams(SCENE_QUERY_STAT(ExhibitTerrain),false,PC->GetPawn()))&&Ground.GetComponent()->ComponentHasTag("DigSurface"))
                    Stand.Z=Ground.ImpactPoint.Z+104.;
            }
            PC->GetPawn()->SetActorLocationAndRotation(Stand,FRotator(0,(ID>0?Bay().Heading:0)+F(13),0),false,nullptr,ETeleportType::TeleportPhysics);
            PC->SetControlRotation(FRotator(-11,(ID>0?Bay().Heading:0)+F(13),0));
        }
        if(auto* Hud=PC->GetHUD())Hud->bShowHUD=Col.Num()>14&&F(14)>0;
        if(F(8)>0){
            auto EyePoint=[&](int i){
                if(ID==-2&&Fleet.IsValidIndex(1)&&Fleet[1])return Fleet[1]->Carriage->GetComponentTransform().TransformPosition(To(i));
                return To(i);
            };
            Lens->SetActorLocationAndRotation(EyePoint(2),(EyePoint(5)-EyePoint(2)).Rotation());
            auto* Glass=Lens->GetCameraComponent();
            if(Col[0].StartsWith(TEXT("CitySurvey"))){
                Lens->SetActorLocationAndRotation({2800.,10950.,F(4)*100},FRotator(-90,-90,0));
                Glass->SetProjectionMode(ECameraProjectionMode::Orthographic);
                Glass->SetOrthoWidth(100800.f);
                Glass->SetAutoCalculateOrthoPlanes(false);
                Glass->SetUpdateOrthoPlanes(false);
                Glass->SetOrthoNearClipPlane(-177000.f);
                Glass->SetOrthoFarClipPlane(217000.f);
            }else Glass->SetProjectionMode(ECameraProjectionMode::Perspective);
            Lens->GetCameraComponent()->SetFieldOfView(F(8));
            Lens->GetCameraComponent()->bConstrainAspectRatio=false;
            PC->SetViewTarget(Lens.Get());
        }else PC->SetViewTarget(PC->GetPawn());
        Clock=0;Set=true;
        Study.Begin();
    }else if(Clock>F(9)&&!FScreenshotRequest::IsScreenshotRequested()){
        Study.End(Col[0]);
        bool UI=Col.Num()>14&&F(14)>0;
        FString File=Proof/TEXT("Views")/(FPaths::GetBaseFilename(Col[0])+TEXT(".png"));
        if(Col.Num()>=16&&Col[0].Contains(TEXT("BootTest")))FootStudy::Observe(Cast<ACoopCharacter>(PC->GetPawn()),int(F(15)),Proof,Col[0]);
        if(int(F(1))==-2&&Fleet.IsValidIndex(1)&&Fleet[1]&&Col.Num()>=17){
            auto* Coach=Fleet[1].Get();
            for(int i=0;i<4;i++)if(auto* Body=Coach->Uniforms[i].Get()){
                const auto SeatSpace=Coach->GetActorTransform();
                const auto* Sash=Coach->Harness[i].Get();
                UE_LOG(LogTemp,Display,TEXT("CITY_RESTRAINT chair=%d model=%d fitted=%d mesh=%s"),i,(int(F(15))+i)%10+1,Sash&&Sash->IsVisible()&&Sash->GetStaticMesh(),*GetNameSafe(Sash?Sash->GetStaticMesh():nullptr));
                if(Col[0].StartsWith(TEXT("Fixture"))&&i<2){
                    BeltStudy::Sample(Body,Coach,i,(int(F(15))+i)%10+1,Proof);
                }
                const double LL=V::Distance(SeatSpace.TransformPosition(Body->LeftGoal),Body->GetSocketLocation("hand_l"));
                const double RR=V::Distance(SeatSpace.TransformPosition(Body->RightGoal),Body->GetSocketLocation("hand_r"));
                if(i==0){
                    double Closest=1.e6,Farthest=0;
                    for(const TCHAR* Key:{TEXT("middle_03_l"),TEXT("ring_03_l"),TEXT("pinky_03_l"),TEXT("middle_03_r"),TEXT("ring_03_r"),TEXT("pinky_03_r")}){
                        const V T=Coach->Helm->GetComponentTransform().InverseTransformPosition(Body->GetSocketLocation(Key));
                        const double Gap=FMath::Sqrt(T.X*T.X+FMath::Square(FMath::Sqrt(T.Y*T.Y+T.Z*T.Z)-16.3))-2.2;
                        Closest=FMath::Min(Closest,Gap);Farthest=FMath::Max(Farthest,Gap);
                    }
                    UE_LOG(LogTemp,Display,TEXT("CITY_RIM preset=%d nearest=%.2f farthest=%.2f"),int(F(15))+1,Closest,Farthest);
                }
                UE_LOG(LogTemp,Display,TEXT("CITY_SEAT model=%d chair=%d steering=%.1f left=%.2f right=%.2f pedal=%.2f roof=%.2f"),(int(F(15))+i)%10+1,i,F(16),LL,RR,Body->PedalError,Body->RoofMargin);
            }
        }
        FScreenshotRequest::RequestScreenshot(File,UI,false);
        UE_LOG(LogTemp,Display,TEXT("CITY_CAMERA %s bay=%d citizens=%d pawn=%s"),*Col[0],D.Id,Strollers.Num(),*PC->GetPawn()->GetActorLocation().ToCompactString());
        ++Frame;Set=false;Clock=0;
    }
#endif
#endif
}
