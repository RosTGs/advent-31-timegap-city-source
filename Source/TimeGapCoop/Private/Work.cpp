#include "Facility.h"
#include "Pier.h"
#include "Loft.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"

void AFacilityState::AlignCrew(){
    if(D.Won||(D.Id!=10&&D.Id!=11))return;
    const double Slope=(D.Id==11&&D.Rig.X>=3400.&&D.Rig.X<7300.)?9.33:0.;
    const FRotator Chair(Slope,Bay().Heading,0);
    const FVector Origin=Bay().World(D.Rig+FVector(0,0,6));
    for(APlayerState* PS:PlayerArray){
        auto* Robot=PS?Cast<ACoopCharacter>(PS->GetPawn()):nullptr;
        if(!Robot)continue;
        const auto Id=PS->GetPlayerId();
        const bool Tow=D.Id==11;
        if(Tow?(D.Third!=Id&&!D.OnTug(Id)):(Id!=D.Owner&&Id!=D.Partner&&Id!=D.Third))continue;
        const double Side=Tow?(D.OnTug(Id)?89.:0.):Id==D.Partner?0.:Id==D.Owner?-244.:244.;
        auto* MovePart=Robot->GetCharacterMovement();
        if(HasAuthority()){
            Robot->SetBase(static_cast<FMovementBaseInterfaceData*>(nullptr));
            MovePart->StopMovementImmediately();
            Robot->ShowInteraction(ECoopMotion::PanelHold,GetServerWorldTimeSeconds()+.32);
        }
        const double SeatX=Tow?(D.OnTug(Id)?-88.:-99.):Id==D.Owner?-95.:-88.;
        const FVector Foot=Origin+Chair.RotateVector({SeatX,Side,68.1});
        Robot->SetActorLocationAndRotation(Foot+FVector(0,0,88.),FRotator(0,Bay().Heading,0),false,nullptr,ETeleportType::TeleportPhysics);
    }
}

void AFacilityState::Work(AFacilityController* C,int K,int Cmd){
    using V=FVector;
    const int I=D.Id;
    const double Now=GetServerWorldTimeSeconds(),L=Bay().Size.X*100;
    auto Pawn=[&](int U)->ACoopCharacter*{
        for(APlayerState* A:PlayerArray)if(A&&A->GetPlayerId()==U)return Cast<ACoopCharacter>(A->GetPawn());
        return nullptr;
    };
    auto Loc=[&](APawn* R){return Bay().Local(R->GetActorLocation());};
    auto Move=[&](ACoopCharacter* R,V New){if(R){R->SetBase(static_cast<FMovementBaseInterfaceData*>(nullptr));R->GetCharacterMovement()->StopMovementImmediately();R->SetActorLocation(Bay().World(New),false,nullptr,ETeleportType::TeleportPhysics);}};
    auto Release=[&](int User){if(auto* R=Pawn(User)){R->SetActorEnableCollision(true);R->GetCharacterMovement()->SetMovementMode(MOVE_Walking);}};
    auto freeze=[&](ACoopCharacter* R){if(R)R->GetCharacterMovement()->DisableMovement();};
    auto Done=[&](int N){if(D.Score>=N)Win();};
    auto& M=D.Marks;
    auto& S=D.Stage;
    auto* A=Pawn(D.Owner);
    auto* B=Pawn(D.Partner);
    double Dt=FMath::Clamp(double(GetWorld()->GetDeltaSeconds()),0.,.12);
    auto Balls=[&](){
        D.Item=D.Holders[0]>=0?0:D.Holders[1]>=0?1:-1;
        D.Owner=D.Item<0?-1:D.Holders[D.Item];
    };
    auto Haul=[&](){
        D.Item=D.Owner=-1;
        for(int k=0;k<6;++k)if(D.Holders[k]>=0){D.Item=k;D.Owner=D.Holders[k];break;}
    };
    auto Cabinet=[&](){
        D.Item=D.Holders[4]>=0?4:D.Holders[5]>=0?5:-1;
        D.Owner=D.Item<0?-1:D.Holders[D.Item];
    };
    auto CancelOffer=[&](){D.Third=-1;D.Until=0.;};
    if(!C){
        if(D.MailOrDrive()&&D.Third>=0&&(Now>D.Until||!ExchangePeer(D.Third))){
            CancelOffer();D.Notice=TEXT("Предмет остаётся у курьера");ForceNetUpdate();
        }
        if(I==39&&S==1&&D.Stock>0&&Now>=D.Next){
            S=2;D.Notice=TEXT("Проба готова   •   загляните в анализатор");ForceNetUpdate();
        }
        if(Winch::Active(D)){
            const double t=Winch::Phase(D,Now);
            if(B){
                Move(B,Winch::Position(D,t));B->SetActorRotation(FRotator(0,Bay().Heading,0));
                if(t>=Winch::Duration){Release(D.Partner);M[9]=0;B->ForceNetUpdate();}
            }else M[9]=0;
        }
        if(I==31&&S==1&&Now>=D.Next){
            S=2;Win(D.Tool?TEXT("Двойная подача   •   башня в шапке!"):TEXT("Башня в шапке!"));
            return;
        }
        if(Loft::Active(D)){
            if(!A){S=0;D.Owner=-1;return;}
            const double Progress=Loft::Elapsed(D,Now);
            if(S==1&&Progress>=Loft::Fit&&!M[1]&&D.Stock>0){
                --D.Stock;M[1]=1;D.Notice=TEXT("Лампы зажглись   •   спуск");
                ForceNetUpdate();
            }
            if(Now>=D.Next){
                Move(A,D.Rig);Release(D.Owner);A->ShowInteraction(ECoopMotion::Idle,0);
                S=0;D.Owner=-1;D.Next=0.;A->ForceNetUpdate();
                if(M[0]&&M[1])Win(TEXT("Дом обустроен   •   добыча в 26 усилена"));
                else D.Notice=M[1]?TEXT("Свет в доме   •   осталось собрать резак"):TEXT("Снова на полу   •   E подойти к стремянке");
                ForceNetUpdate();
            }else{
                const auto Pose=Loft::Sample(D,Now);
                Move(A,Pose.Origin);
                A->SetActorRotation(FRotator(0,Bay().Heading,0));
            }
        }
        if(I==45){
            if(D.Speed!=0)UpdateLift(Now>=D.Next);
            for(int i=D.Pickups.Num()-1;i>=0;--i){
                const auto& Stroke=D.Pickups[i];
                auto* Worker=Pawn(Stroke.User);
                const int Pane=Stroke.Key;
                const bool Working=Worker&&Aboard(Loc(Worker))&&FVector::Dist(Loc(Worker),Stroke.Point)<279.;
                if(Working&&Stroke.End>Now)continue;
                M[Pane]=Working?1:0;
                if(Working)++D.Score;
                D.Pickups.RemoveAtSwap(i);
                D.Notice=Working?TEXT("Стекло чистое   •   Q на ярус ниже"):TEXT("Щётка отведена   •   подойдите к стеклу");
                if(D.Score==12&&D.Speed==0&&S>0)StartLift(-S);
                ForceNetUpdate();
            }
        }
        if(I==46&&D.Owner>=0&&(!A||V::Dist(Loc(A),V(Tide::RodX,Tide::RodY,111.))>318.)){
            if(A)A->ShowInteraction(ECoopMotion::Idle,0);
            D.Owner=D.Partner=D.Third=-1;D.Item=-1;S=0;D.Until=0.;D.Next=Now+.592;
            D.Notice=TEXT("Снасть вернулась на стойку   •   коснитесь удочки");ForceNetUpdate();
        }
        if(I==46&&D.Owner>=0){
            int Reach=INDEX_NONE;
            double Best=217.;
            for(APlayerState* Base:PlayerArray){
                const auto* PS=Cast<ACoopPlayerState>(Base);
                auto* Friend=PS?PS->GetPawn():nullptr;
                if(!PS||!PS->Participates||!Friend||PS->GetPlayerId()==D.Owner)continue;
                const double Dist=V::Dist(Loc(Friend),Tide::NetStation());
                if(Dist<Best){Best=Dist;Reach=PS->GetPlayerId();}
            }
            if(D.Third!=Reach){D.Third=Reach;ForceNetUpdate();}
        }
        if(I==46&&S==1&&D.Owner>=0&&Now>=D.DoorTime){
            S=2;D.Notice=FString::Printf(TEXT("На луче %d кг   •   второй робот подхватывает сачком   •   Q отпустить"),D.Item);ForceNetUpdate();
        }
        if(D.Until>0&&Now>=D.Until){
            D.Until=0;
            if(I==22||I==23){D.Expired=true;D.Score=0;D.Holders.Init(-1,24);M.Init(0,96);D.Notice=TEXT("Окно вывоза закрыто   •   R новый рейс");}
            if(I==15){S=0;D.Notice=TEXT("Свет погас");}
            if(I==16){S=0;M[0]=M[1]=0;D.Owner=-1;D.Notice=TEXT("Разрядка   •   попробуйте вместе");ForceNetUpdate();}
            if(I==17||I==18||I==46){
                Release(D.Owner);if(A)A->ShowInteraction(ECoopMotion::Idle,0);D.Owner=D.Partner=-1;S=0;D.Next=Now+1.4;
                if(I==46){D.Item=D.Third=-1;D.Seed=FMath::RandRange(0,999);}
                D.Notice=I==46?TEXT("Призма ушла на глубину"):TEXT("Страховочный возврат");
            }
        }
        if(I==8||I==29){
            for(int j=0;j<Bodies.Num();j++)if(auto* Body=Bodies[j].Get();IsValid(Body)&&!M[j]){
                if(I==29){
                    if(auto* Friend=Pawn(D.Holders[j])){
                        Body->SetActorLocation(Friend->GetActorLocation()+Friend->GetActorForwardVector()*94+V(0,0,34),false,nullptr,ETeleportType::TeleportPhysics);
                        continue;
                    }
                    const auto Here=Bay().Local(Body->GetActorLocation());
                    if(Here.Z<-26.||Here.X<74.||Here.X>L-65.||FMath::Abs(Here.Y)>1038.){
                        Body->SetActorLocation(Bay().World({800,j?450.:-450.,132.}),false,nullptr,ETeleportType::TeleportPhysics);
                        Body->Drop(V(0,0,126));
                    }else if(V::Dist2D(Here,V(2050.,350.,0.))<189.&&Here.Z<98.&&Body->Body->GetPhysicsLinearVelocity().Z<-51.){
                        auto Velocity=Body->Body->GetPhysicsLinearVelocity();
                        Body->Drop(V(.82*Velocity.X,.82*Velocity.Y,471.));
                    }
                    continue;
                }
                if(D.Item==j&&A){Body->SetActorLocation(A->GetActorLocation()+A->GetActorForwardVector()*105+V(0,0,48),false,nullptr,ETeleportType::TeleportPhysics);continue;}
                double Fall=-Body->Body->GetPhysicsLinearVelocity().Z;
                if(I==8&&j==1&&Body->Thrown&&Body->Peak>270&&Fall<Body->Peak*.25){
                    D.Rig=Bay().Local(Body->Body->Bounds.Origin);
                    D.Rig.Z=FMath::Abs(D.Rig.X-1088.)<163.&&FMath::Abs(D.Rig.Y-450.)<154.?24.:6.;
                    D.Next=Now+.97;M[j]=1;Body->Destroy();++D.Score;
                    D.Notice=TEXT("Колба разделилась   •   поместите балласт на весы");Done(2);
                }else Body->Peak=FMath::Max(Body->Peak,Fall);
            }
        }
        if(I==9&&((A&&!B)||(!A&&B))){
            auto* Waiting=A?A:B;
            if((Loc(Waiting)-V(820,A?-215.:215.,90.)).Size2D()>194.){
                D.Owner=D.Partner=-1;S=0;D.Notice=TEXT("Ручка свободна   •   возьмитесь с обеих сторон");
            }
        }
        if(I==9&&A&&B){
            V P=Loc(A),Q=Loc(B);
            if((P-Q).Size()>610||FMath::Abs(P.Z-Q.Z)>130||Q.Y-P.Y<252||FMath::Abs(P.X-Q.X)>320){
                D.Owner=D.Partner=-1;D.Rig={820,0,88};D.Turn=0;S=0;D.Notice=TEXT("Разрыв пары   •   балка на исходной опоре");
            }else{
                D.Turn=FMath::Clamp(float((Q-P).Rotation().Yaw-90),-36.f,36.f);
                D.Rig=(P+Q)*.5+FRotator(0,D.Turn,0).RotateVector({59,0,0});D.Rig.Z=111;
                A->ShowInteraction(ECoopMotion::PanelHold,Now+.33);B->ShowInteraction(ECoopMotion::PanelHold,Now+.33);
                if((D.Rig-V(L-500,0,0)).Size2D()<147&&FMath::Abs(D.Turn)<25){
                    D.Rig={L-500,0,88};D.Turn=0;Win(TEXT("Балка установлена на обе опоры"));
                }
            }
        }
        if(I==10||I==11){
            if(I==10){
                if(!A||!B)D.Speed=0;
                if(D.Speed>0)D.Rig.Y=FMath::Clamp(D.Rig.Y+D.Turn*Dt,-750.,750.);
                D.Turn*=FMath::Exp(-Dt*6.);
                if(D.Score<3&&D.Rig.X>2400+D.Score*2650){
                    double GateY=D.Score%2?420.:-420.;
                    if(FMath::Abs(D.Rig.Y-GateY)<310)++D.Score;
                    else{D.Rig.X-=980;D.Speed=0;D.Notice=TEXT("Выровняйте платформу по створу и включите тягу");}
                }
            }else if(Pawn(D.Third)){
                if(D.Until<=Now){D.Speed=0;D.Notice=TEXT("Оператор   •   E у пульта для подпитки луча");}
                else D.Speed=FMath::FInterpConstantTo(D.Speed,Now-DrivePulse<.33?785.f:0.f,float(Dt),1640.f);
            }
            D.Rig.X=FMath::Min(L-750,D.Rig.X+Dt*D.Speed);
            if(I==11)D.Rig.Z=FMath::Clamp((D.Rig.X-3400.)/3900.,0.,1.)*641.;
            AlignCrew();
            if(D.Rig.X>=L-800&&(I==11||(D.Score==3&&D.Speed==0))){
                D.Speed=0;Release(D.Owner);Release(D.Partner);Release(D.Third);Win();
            }
        }
        if(I==17&&A&&B&&S==2){
            const auto Offset=D.Rig-Loc(B);
            if(Offset.Size()>214.||(Loc(B)-Anchors.FindRef(D.Partner)).Size()>21.||!Line(B,D.Rig)){
                S=1;D.Partner=-1;D.Next=0;D.Notice=TEXT("Связь прервалась   •   снова подойдите к напарнику");
            }else if(Now>=D.Next){
                Release(D.Owner);A->ShowInteraction(ECoopMotion::Exit,Now+.81);D.Until=0;S=3;
                B->ShowInteraction(ECoopMotion::Deposit,Now+.47);
                Win(TEXT("Оба робота в строю"));
            }else{
                B->ShowInteraction(ECoopMotion::PanelHold,Now+.3);
                A->ShowInteraction(ECoopMotion::CrouchIdle,Now+.38);
            }
        }
        if(I==18&&A){
            if(B){
                D.Rig=Loc(B);
                V Forward=FRotator(0,-Bay().Heading,0).RotateVector(B->GetActorForwardVector());
                Move(A,D.Rig-Forward*43+V(0,0,82));A->SetActorRotation(B->GetActorRotation());
                A->ShowInteraction(ECoopMotion::CrouchIdle,Now+.46);
            }else D.Rig=Loc(A);
        }
        if((I==29&&Now>D.Next)||(I==31&&!S&&Now>D.Until))D.Partner=-1;
        if(I==30)for(int i=0;i<Bodies.Num();++i)if(IsValid(Bodies[i])&&!M[i]){
            auto P=Bay().Local(Bodies[i]->GetActorLocation());
            const double Track=i?450.:-450.;
            const double Offset=FMath::Abs(P.Y-Track);
            if(P.X>2300&&P.X<2400&&Offset<(i?63.:41.)&&P.Z<(i?199:92))M[16+i]=1;
            if(M[16+i]&&P.X>3170&&P.X<3665&&Offset<217&&P.Z<(i?195:98)){
                M[i]=1;Bodies[i]->Body->SetPhysicsLinearVelocity(V::ZeroVector);
                Bodies[i]->Body->SetPhysicsAngularVelocityInDegrees(V::ZeroVector);
                ++D.Score;Done(2);
            }
        }
        if(I==33&&!D.Tool){
            for(int j=D.Pickups.Num()-1;j>=0;--j){
                auto& Peel=D.Pickups[j];
                if(Peel.End>Now)continue;
                if(Peel.Key>=0&&Peel.Key<24&&M[Peel.Key]==2){
                    M[Peel.Key]=1;++D.Stock;
                    D.Notice=TEXT("Лоток очищен   •   сдайте кожуру в бочку");
                }
                D.Pickups.RemoveAtSwap(j);ForceNetUpdate();
            }
        }
        if(I==33&&D.Tool&&Now>D.Next){
            D.Next=Now+.32;
            for(int i=0;i<24;i++)if(!M[i]){M[i]=1;++D.Score;break;}
            if(D.Score+D.Stock>=24&&D.Stock==0)Win(TEXT("Партия обработана   •   24 лотка"));
        }
        if(I==37&&A&&B){
            for(int i=0;i<2;i++){
                auto* Rider=i?B:A;
                auto& Count=M[86+i];
                if(Count>=21||M[90+i])continue;
                if((i?D.Until:D.Next)<Now)M[94+i]=0;
                if(M[94+i]==2)continue;
                double& X=i?D.Rig.Y:D.Rig.X;
                const double Lat=i?D.Turn:D.Rig.Z;
                auto& Switch=M[88+i];
                const double Island=X<3300.?2785.:5745.;
                const double Away=Island-X;
                const bool Fork=Away<361.&&Away>=-222.;
                const double Desired=Fork?double(int8(Switch))*248.:0.;
                const double Offset=FMath::FInterpConstantTo(Lat,Desired,Dt,385.);
                if(i)D.Turn=Offset;else D.Rig.Z=Offset;
                const bool Blocked=Away>=220.&&Away<235.&&FMath::Abs(Offset)<239.;
                if(!M[92+i]&&Blocked)D.Notice=TEXT("Клумба впереди   •   выберите левый или правый объезд");
                M[92+i]=Blocked?1:0;
                if(!Blocked){
                    const bool Entering=Away>221.&&Away<=377.;
                    const bool Merging=Away< -221.&&Away>=-394.;
                    const double SpeedCm=Entering||Merging?163.:M[94+i]==1?697.:536.;
                    double Forward=FMath::Min(8520.,X+Dt*SpeedCm);
                    if(Away>=226.&&FMath::Abs(Offset)<239.)Forward=FMath::Min(Forward,Island-226.);
                    if(Away< -221.&&FMath::Abs(Offset)>32.)Forward=FMath::Min(Forward,Island+349.);
                    X=Forward;
                    if(Away< -229.)Switch=0;
                }
                const bool Curve=Count==5||Count==13;
                const bool Touches=Curve?FMath::Abs(Offset)>=238.:FMath::Abs(Offset)<=36.;
                const double Sample=Count==20?8520.:935.+Count*370.;
                if(X>=Sample&&Touches){
                    int j=i*21+Count;M[j]=1;M[42+j]=uint8(int8(FMath::RoundToInt(Offset/4)));
                    ++Count;++D.Score;
                    if(Count==21){
                        Rider->SetInVehicle(false);Move(Rider,{8673,i?612.:-612.,101});
                        if(D.Score>=42)Win(TEXT("Две полосы готовы   •   42 участка"));
                    }
                }
                if(Count<21){
                    Rider->SetActorLocation(Bay().World({X-35,(i?572.:-572.)+Offset,137}),false,nullptr,ETeleportType::TeleportPhysics);
                }
            }
        }
        if(I==44&&S==6&&Now>=D.Next){
            D.Next=Now+4.24;
            if(++D.Score==3)Win(TEXT("Доставлено вручную и на линии   •   три отправления"));
        }
        return;
    }
    auto* R=Cast<ACoopCharacter>(C->GetPawn());
    int U=C->PlayerState->GetPlayerId();
    V P=Loc(R);
    auto Say=[&](const FString& Msg){D.Notice=Msg;};
    auto Take=[&](){if(D.Item>=0)return false;D.Owner=U;D.Item=K;R->ShowInteraction(ECoopMotion::Pickup,Now+.63);return true;};
    auto Place=[&](){if(U!=D.Owner||D.Item<0)return false;D.Item=-1;D.Owner=-1;R->ShowInteraction(ECoopMotion::Deposit,Now+.60);return true;};
    if(D.MailOrDrive()){
        auto* Person=C->GetPlayerState<ACoopPlayerState>();
        if(Cmd==3&&U==D.Owner&&Carrier==Person){
            if(D.Third>=0){CancelOffer();Say(TEXT("Передача отозвана"));}
            else if(auto* Peer=ExchangePeer()){
                D.Third=Peer->GetPlayerId();D.Until=Now+5.;
                Say(TEXT("Передача   •   напарник подтверждает клавишей E"));
            }else Say(TEXT("Подойдите друг к другу на 2,3 м"));
            return;
        }
        if(Cmd==0&&K==15){
            if(D.Third==U&&Now<=D.Until&&ExchangePeer(U)==Person&&A){
                D.Rig=Bay().Local(A->GetActorTransform().TransformPosition(I==43?V(39.2,0.,24.):V(43.7,0.,20.)));
                D.Partner=D.Owner;D.Owner=U;Carrier=Person;CancelOffer();D.DoorTime=Now;M[25]=2;
                A->ShowInteraction(ECoopMotion::Deposit,Now+.477);
                R->ShowInteraction(ECoopMotion::Pickup,Now+.557);
                Say(I==43?TEXT("Привод передан   •   вернитесь к трамваю"):TEXT("Посылка у нового курьера"));
            }
            return;
        }
    }
    if(I==37&&(Cmd==15||Cmd==16)){
        if(U==D.Owner||U==D.Partner){
            const int Slot=int(U==D.Partner);
            if(M[86+Slot]<21){
                M[94+Slot]=Cmd==15?1:2;
                (Slot?D.Until:D.Next)=Now+.234;
            }
        }
        return;
    }
    if(Cmd>=12){
        if(I==13&&S==1&&D.Owner==U&&Cmd<=14){
            for(int j=8;j<10;++j)M[j]=M[j+1];
            M[10]=Cmd-11;
            FString Signs;
            for(int j=8;j<=10;++j)if(M[j])Signs+=FString::Printf(TEXT("    %d"),int(M[j]));
            Say(TEXT("Подсказка из отсека A")+Signs);
            R->ShowInteraction(ECoopMotion::PanelHold,Now+.36);
        }
        return;
    }
    if(Cmd==10&&I==11&&D.Third==U&&S==3){DrivePulse=Now;return;}
    if(Cmd==8||Cmd==9){
        int Direction=Cmd==8?-1:1;
        if(I==10&&D.Owner==U)D.Turn=Direction*760;
        if(I==37&&(U==D.Owner||U==D.Partner)){
            const int Track=int(U==D.Partner);
            const double Here=Track?D.Rig.Y:D.Rig.X;
            const double Ahead=(Here<3300.?2785.:5745.)-Here;
            if(Ahead>=222.&&Ahead<1240.){
                M[88+Track]=uint8(int8(FMath::Sign(Direction)));
                D.Notice=TEXT("После клумбы косилки вернутся на полосу");
            }
        }
        return;
    }
    if(Cmd==4||Cmd==7){
        if(I==18&&U==D.Partner&&A&&S==2){
            const V Forward=R->GetActorForwardVector();
            const V Local=Loc(R);const V End=Local+FRotator(0,-Bay().Heading,0).RotateVector(Forward)*352.;
            if(End.X<206||End.X>L-132||FMath::Abs(End.Y)>575.||!Line(R,End)){
                Say(TEXT("Развернитесь к середине дорожки"));return;
            }
            Release(D.Owner);
            Move(A,Local+(End-Local)*.28+V(0,0,39));
            A->LaunchCharacter(Forward*338+V(0,0,221),true,true);
            A->ShowInteraction(ECoopMotion::Exit,Now+.84);
            D.Owner=D.Partner=-1;S=0;D.Until=0;D.Next=Now+2.;
            Say(TEXT("Мягкий толчок   •   вернитесь вместе на площадку"));return;
        }
        if(I==15&&Now-LastSignal>.8){
            LastSignal=Now;D.Until=Now+6;S=1;Say(Cmd==4?TEXT("V   •   тестовый сигнал   •   6 с"):TEXT("T   •   голосовой порог   •   6 с"));
        }
        return;
    }
    if(Cmd==5||Cmd==6){
        if(I==14){
            if(Cmd==5)M[U%64]^=1;
            if(Cmd==6&&S==2)Win(TEXT("Проверены режимы связи   •   звук оценивает команда"));
        }return;
    }
    if(Cmd==3){
        if(I==29){
            const int J=D.Holders.IndexOfByKey(U);
            if(Bodies.IsValidIndex(J)&&IsValid(Bodies[J])){
                auto* Body=Bodies[J].Get();
                const auto Front=R->GetActorForwardVector();
                const auto Start=R->GetActorLocation()+Front*96.+V(0,0,34.);
                Body->SetActorLocation(Start,false,nullptr,ETeleportType::TeleportPhysics);
                Body->Drop(Front*(J?592.:461.)+V(0,0,367.));
                Body->Body->SetPhysicsAngularVelocityInDegrees(R->GetActorRightVector()*486.);
                D.Holders[J]=-1;Balls();R->ShowInteraction(ECoopMotion::Deposit,Now+.44);
                Say(TEXT("Подача   •   ловите мяч у напарника"));
            }else if(D.Partner==U)D.Partner=-1;
            return;
        }
        if(I==31&&S==0&&U==D.Owner){Place();Say(TEXT("Колпак снова на верстаке"));return;}
        if(I==8&&D.Owner==U&&Bodies.IsValidIndex(D.Item)&&Bodies[D.Item]){
            Bodies[D.Item]->Drop(R->GetActorForwardVector()*(D.Item?600:265)+V(0,0,250));Place();
        }
        if(I==17&&U==D.Partner&&S==2){
            S=1;D.Partner=-1;D.Next=0;Say(TEXT("Помощник отошёл   •   E перезапуск"));
        }else if((I==17&&U==D.Owner)||(I==18&&(U==D.Owner||U==D.Partner))){
            Release(D.Owner);
            if(A)A->ShowInteraction(ECoopMotion::Idle,0);
            D.Owner=D.Partner=-1;S=0;D.Until=0;D.Next=Now+2;
            Say(TEXT("Свободное движение   •   пауза 2 с"));
        }
        if(I==10&&(U==D.Partner||U==D.Third)){D.Speed=0;Say(TEXT("Стояночный тормоз включён"));}
        if(I==11&&U==D.Third){D.Speed=0;DrivePulse=-10;}
        if(D.OnTug(U)){
            if(D.Speed>1.f)Say(TEXT("Выход доступен на остановке   •   водитель нажимает Q"));
            else{
                D.Tool=0;D.Speed=0;D.Until=0;DrivePulse=-10.;
                const double ExitX=D.Rig.X-93.;
                const double Deck=FMath::Clamp((ExitX-3400.)/3900.,0.,1.)*641.;
                Move(R,{ExitX,259.,Deck+110.});Release(U);
                R->ShowInteraction(ECoopMotion::Idle,0.);
                Say(TEXT("Оператор на мосту   •   E у правого борта для возврата"));
            }
        }
        if(I==9&&(U==D.Owner||U==D.Partner)){D.Owner=D.Partner=-1;D.Rig={820,0,88};D.Turn=0;S=0;}
        if(I==37&&(U==D.Owner||U==D.Partner)){
            auto& Pause=M[90+(U==D.Partner)];Pause^=1;
            Say(Pause?TEXT("Косилка на паузе   •   Q продолжить"):TEXT("Движение возобновлено"));
        }
        if(Loft::Active(D)&&U==D.Owner&&S==1&&!M[1]){
            D.Next=Now+FMath::Min(Loft::Elapsed(D,Now),Loft::Reach);
            S=2;Say(TEXT("Спуск   •   заряд останется в фонде"));
        }
        if(I==33&&!D.Tool){
            for(int j=D.Pickups.Num()-1;j>=0;--j)if(D.Pickups[j].User==U){
                M[D.Pickups[j].Key]=0;D.Pickups.RemoveAtSwap(j);
                R->ShowInteraction(ECoopMotion::Idle,0);Say(TEXT("Лоток снова доступен"));
            }
        }
        if(I==19||I==22||I==27||I==35||I==38){
            const int Held=D.Holders.IndexOfByKey(U);
            if(Held>=0&&Held<(I==35?6:I==38?10:3)){
                D.Holders[Held]=-1;R->ShowInteraction(ECoopMotion::Deposit,Now+.47);
                Say(TEXT("Предмет на исходной площадке"));
            }
        }
        if(I==28){
            const int Held=D.Holders.IndexOfByKey(U);
            if(Held>=0&&Held<3){
                D.Holders[Held]=-1;R->ShowInteraction(ECoopMotion::Deposit,Now+.33);
                Say(TEXT("Ваш модуль снова на стойке"));
            }else if(S){
                for(int j=0;j<3;++j)M[j]=0;
                S=0;Say(TEXT("Гнёзда свободны   •   можно собрать другую пару"));
            }
        }
        if(I==30){
            for(int i=0;i<Bodies.Num();i++)if(IsValid(Bodies[i])&&!M[i]&&(Bay().Local(Bodies[i]->GetActorLocation())-P).Size2D()<315){
                Bodies[i]->Body->SetPhysicsLinearVelocity(V::ZeroVector);
                Bodies[i]->Body->SetPhysicsAngularVelocityInDegrees(V::ZeroVector);
                Bodies[i]->SetActorLocationAndRotation(Bay().World({800,i?450.:-450.,149}),FRotator(0,Bay().Heading,0),false,nullptr,ETeleportType::TeleportPhysics);
                M[16+i]=0;
            }
        }
        if(I==39){
            const int Held=D.Holders.IndexOfByKey(U);
            if(Held>=0&&Held<6){
                D.Holders[Held]=-1;M[Held]=1;Haul();
                R->ShowInteraction(ECoopMotion::Deposit,Now+.4);
                Say(TEXT("Проба снова на площадке   •   E загрузить в тележку"));
            }
        }
        if(I==40&&!S&&Accepted.Contains(U)){
            Accepted.Remove(U);M[32+U%32]=0;D.Consents=Accepted.Num();
            Say(TEXT("Выбор отозван   •   E подтвердить у пульта"));
        }
        if(I==40&&S&&U==Agent&&D.Tool<2){
            for(int i=0;i<12;i++)if(M[i]&&(P-V(1063+401*(i/3),429*(i%3-1),90)).Size()<250){M[i]=0;D.Score--;++D.Tool;break;}
        }
        if(I==41){
            const int Held=D.Holders.IndexOfByKey(U);
            if(Held==4||Held==5){
                D.Holders[Held]=-1;Cabinet();R->ShowInteraction(ECoopMotion::Deposit,Now+.43);
                Say(TEXT("Мебель у исходного места"));
            }
        }
        if(I==42){M[32+U%32]^=1;C->Whisper(M[32+U%32]?TEXT("Широкая насадка"):TEXT("Точечная насадка"));}
        if(I==45&&D.Speed==0&&S>0&&Aboard(P)){
            const int Brush=D.Pickups.IndexOfByPredicate([U](const FMaterialPickup& Item){return Item.User==U;});
            if(Brush>=0){
                M[D.Pickups[Brush].Key]=0;D.Pickups.RemoveAtSwap(Brush);
                R->ShowInteraction(ECoopMotion::Idle,0);Say(TEXT("Щётка отведена   •   повторите проход через E"));
            }else if(D.Pickups.IsEmpty())StartLift(-1);
            else Say(TEXT("Напарник моет стекло   •   дождитесь конца прохода"));
        }
        if(I==46&&U==D.Owner){
            if(A)A->ShowInteraction(ECoopMotion::Idle,0);
            D.Owner=D.Partner=D.Third=-1;D.Item=-1;D.Until=0;D.Next=Now+.56;S=0;
            D.Seed=FMath::RandRange(0,999);Say(TEXT("Призма отпущена   •   ещё один заброс"));
        }
        return;
    }
    if(Cmd!=0||K<0||(Winch::Active(D)&&U==D.Partner))return;
    const V PickupPoint=(I>=32&&I<=43)?Station(K):V::ZeroVector;
    auto Gather=[&](double Height){
        FMaterialPickup* Item=D.Pickups.FindByPredicate([U](const FMaterialPickup& E){return E.User==U;});
        if(!Item)Item=&D.Pickups.AddDefaulted_GetRef();
        Item->User=U;Item->Point=V(PickupPoint.X,PickupPoint.Y,Height);
        Item->Key=K;Item->End=Now+.47;
    };
    auto JobEffect=[&](int Slot,V Spot,double Length){
        auto* Note=D.Streams.FindByPredicate([Slot](const FWashStroke& E){return E.User==Slot;});
        if(!Note)Note=&D.Streams.AddDefaulted_GetRef();
        Note->User=Slot;Note->Impact=Spot;Note->End=Now+Length;
    };
    if(D.IsToolTarget(K)){
        const V Contact=Station(K);
        if(R->GetVelocity().SizeSquared2D()<81.&&V::Dist2D(P,Contact)>26.){
            R->SetActorRotation(FRotator(0,Bay().Heading+(Contact-P).Rotation().Yaw,0));
        }
        if(I==42||(I==43&&S==0)){
            FWashStroke* Flow=D.Streams.FindByPredicate([U](const FWashStroke& Hit){return Hit.User==U;});
            if(!Flow)Flow=&D.Streams.AddDefaulted_GetRef();
            Flow->User=U;Flow->Impact=I==42?Contact:V(1311,Contact.Y,152);
            Flow->Wide=I==42&&M[32+U%32];Flow->End=Now+(I==42?.54:.67);
        }
    }
    R->ShowInteraction(ECoopMotion::PanelHold,Now+.43);
    switch(I){
    case 29:{
        if(K<2&&Bodies.IsValidIndex(K)&&IsValid(Bodies[K])){
            if(D.Holders[K]>=0||D.Holders.Contains(U))break;
            D.Holders[K]=U;Balls();
            Bodies[K]->Body->SetSimulatePhysics(false);
            Bodies[K]->SetActorEnableCollision(false);Bodies[K]->SetActorHiddenInGame(true);
            R->ShowInteraction(ECoopMotion::Pickup,Now+.49);
            Say(TEXT("Q подача   •   E на трамплине для прыжка с мячом"));
        }else if(K==2){
            M[2]=(M[2]+1)%3;R->ShowInteraction(ECoopMotion::Exit,Now+1.05);D.Partner=U;D.Next=Now+4.;
            Say(TEXT("Жест   •   E сменить аксессуар   •   Q снять"));
        }else if(K==3&&R->GetVelocity().Z<44.&&R->GetVelocity().Z>-136.&&P.Z<172.){
            auto* Note=D.Pickups.FindByPredicate([U](const FMaterialPickup& E){return E.User==U;});
            if(Note&&Note->End>Now)break;
            if(!Note)Note=&D.Pickups.AddDefaulted_GetRef();
            Note->User=U;Note->Key=K;Note->Point=P;Note->End=Now+1.47;
            D.DoorTime=Now;
            R->LaunchCharacter(V(0,0,727.),false,true);
            Say(TEXT("В полёте   •   Q подача с высоты"));
        }else break;
        if(!(Completed&(uint64(1)<<28))){Completed|=uint64(1)<<28;StoreCrew();ForceNetUpdate();}
        break;
    }
    case 8:
        if(K<2&&Bodies.IsValidIndex(K)&&Bodies[K]){
            if(K==1&&I==8){
                if(D.DoorTime>0&&Now-D.DoorTime<1.)break;
                D.DoorTime=Now;
                Bodies[K]->Drop(R->GetActorForwardVector()*366+V(0,0,520));
                Say(TEXT("Бросок   •   следите за приземлением колбы"));
            }
            else if(Take()){
                Bodies[K]->Body->SetSimulatePhysics(false);
                Bodies[K]->SetActorEnableCollision(false);Bodies[K]->SetActorHiddenInGame(I==8);
                Say(TEXT("Q   Бросить   •   E у платформы для сдачи"));}
        }else if(I==8&&K==2&&Place()){M[0]=1;Bodies[0]->Destroy();++D.Score;Done(2);}
        break;
    case 9:
        if(!K&&!A&&D.Partner!=U)D.Owner=U;
        if(K==1&&!B&&D.Owner!=U)D.Partner=U;
        S=(D.Owner!=-1)+(D.Partner!=-1);
        Say(S==2?TEXT("Шагайте вместе к опоре"):TEXT("Партнёр нужен у второй ручки"));break;
    case 10:
        if(K==0&&!A&&U!=D.Partner&&U!=D.Third){D.Owner=U;freeze(R);}
        if(K==1&&(!B||D.Partner==U)&&U!=D.Owner&&U!=D.Third){D.Partner=U;freeze(R);D.Speed=D.Speed?0:610;}
        if(K==2&&U!=D.Owner&&U!=D.Partner&&(D.Third<0||D.Third==U)){D.Third=U;freeze(R);D.Speed=0;}
        if(U==D.Owner||U==D.Partner||U==D.Third)C->ClientSetRotation(FRotator(-13,Bay().Heading,0),true);
        Say(TEXT("Руль  ← →     Тяга  E     Тормоз  E или Q у тяги"));break;
    case 11:
        if(!K&&S==0){D.Owner=U;S=1;Say(TEXT("Разведка завершена   •   напарник включает луч"));}
        else if(K==1&&!D.Tool&&U!=D.Owner&&U!=D.Third&&(D.Partner<0||U==D.Partner)){
            D.Partner=U;S=FMath::Max(S,2);D.Until=Now+10;
            Say(S==2?TEXT("Луч включён   •   оператор может сесть справа от руля"):TEXT("Луч заряжен на 10 с   •   W — ход"));
        }
        else if(K==3&&S>=2&&U==D.Partner&&U!=D.Third){
            if(!D.Tool){
                if(D.Speed>=1.f)break;
                D.Tool=1;freeze(R);AlignCrew();
                C->ClientSetRotation(FRotator(-13,Bay().Heading,0),true);
                Say(TEXT("Пульт на борту   •   E продлевает тягу на 10 с"));
            }else Say(TEXT("Тяга продлена с борта   •   10 с"));
            D.Until=Now+10.;
        }
        else if(K==2&&U!=D.Partner&&S==2){D.Third=U;freeze(R);D.Speed=0;S=3;C->ClientSetRotation(FRotator(-11,Bay().Heading,0),true);Say(TEXT("Водитель   •   держите W     Оператор   •   E для подпитки"));}
        else Say(TEXT("Передайте управление напарнику"));break;
    case 12:
        if(K==0&&S==0){
            S=1;D.Stock=1+Secret;D.Owner=U;Say(FString::Printf(TEXT("Сканер   •   возьмите блок %d и вставьте в станцию"),D.Stock));
        }else if(K>0&&S==1){
            if(K==D.Stock&&Take()){S=2;D.Rig=V(855.+390.*(K-1),501.,115.);D.Next=Now+.47;Say(TEXT("Блок выбран   •   отнесите его к станции"));}
            else{S=0;D.Stock=0;Secret=(Secret+1+D.Seed%2)%3;Say(TEXT("Другой разъём   •   повторите сканирование"));}
        }else if(K==0&&S==2&&D.Item==D.Stock&&Place()){
            D.Rig=Bay().Local(R->GetActorTransform().TransformPosition({51.,0.,29.}));D.Next=Now+.59;S=3;Win(TEXT("Станция снова в работе"));}
        break;
    case 13:{
        static constexpr int Combinations[6][3]={{1,3,2},{2,1,3},{3,1,2},{1,2,3},{2,3,1},{3,2,1}};
        if(K==0&&S==0){
            D.Owner=U;S=1;D.Stock=0;Secret=FMath::RandRange(0,5);
            auto* Code=Combinations[Secret];
            M[8]=M[9]=M[10]=0;
            C->PersonalPanel(FIntVector(Code[0],Code[1],Code[2]));
            Say(TEXT("Второй игрок   •   нажмите клавиши в указанном порядке"));
        }else if(U!=D.Owner&&S==1&&D.Stock>=0&&D.Stock<3){
            if(K==Combinations[Secret][D.Stock]){
                M[K-1]=1;++D.Stock;
                if(D.Stock==3){S=2;Win(TEXT("Оба отсека синхронизированы"));}
                else Say(FString::Printf(TEXT("Принято %d из 3"),D.Stock));
            }else{
                S=0;D.Stock=0;M[8]=M[9]=M[10]=0;M[0]=M[1]=M[2]=0;D.Owner=-1;
                for(auto It=GetWorld()->GetPlayerControllerIterator();It;++It)if(auto* Player=Cast<AFacilityController>(It->Get()))Player->Whisper(FString());
                Say(TEXT("Повторите чтение   •   последовательность обновлена"));
            }
        }else if(K>0&&D.Owner==U)Say(TEXT("Клавиши активны у напарника"));
        break;}
    case 14:
        for(APlayerState* PS:PlayerArray)if(PS&&PS->GetPlayerId()!=U&&PS->GetPawn()&&CastChecked<ACoopPlayerState>(PS)->Participates){
            auto Q=Loc(PS->GetPawn());
            if(!K&&S==0&&(P-Q).Size()<900&&Line(R,Q))S=1;
            if(K==1&&S==1&&Q.Y<0&&!Line(R,Q)&&M[U%64]){S=2;Say(TEXT("K   Включите режим тишины"));}
        }break;
    case 15:if(D.Until>Now)Win();break;
    case 16:
        if(P.Z<263.||P.Z>345.){Say(TEXT("Пульты на верхних мостках"));break;}
        M[K]=1;
        if(M[0]&&M[1]){
            D.Score=U==D.Owner?1:2;
            Win(D.Score==2?TEXT("Две ветви   •   премия 25 жетонов"):TEXT("Обе точки включены"));
        }else{S=1;D.Owner=U;D.Until=Now+11.5;}
        break;
    case 17:
        if(!K&&Now>=D.Next){
            D.Rig={FMath::Clamp(P.X,1031.,1146.),FMath::Clamp(P.Y,-71.,71.),130.};
            D.Owner=U;Move(R,D.Rig);freeze(R);D.Until=Now+16;S=1;R->ShowInteraction(ECoopMotion::CrouchIdle,Now+16);
            Say(TEXT("Напарник   •   подойдите и нажмите E"));
        }else if(K==1&&S==1&&A&&U!=D.Owner&&D.Until-Now>1.63){
            S=2;D.Partner=U;D.Next=Now+1.58;Anchors.Add(U,P);
            Say(TEXT("Передача заряда   •   стойте рядом   •   Q прервать"));
        }break;
    case 18:
        if(Now<D.Next)break;
        if(!K){D.Owner=U;D.Rig=P;D.Until=Now+15;S=1;Say(TEXT("Подхват разрешён   •   Q освобождает"));}
        else if(A&&U!=D.Owner){
            if(!B){D.Partner=U;freeze(A);A->SetActorEnableCollision(false);S=2;Say(TEXT("Донесите друга до кольца и нажмите E"));}
            else if(B==R&&(P-V(L-520,0,96)).Size2D()<285){
                Release(D.Owner);Move(A,P+V(93,0,52));A->ShowInteraction(ECoopMotion::Exit,Now+.86);A->LaunchCharacter(FRotator(0,Bay().Heading,0).Vector()*370+V(0,0,170),true,true);Win();
            }
        }break;
    case 19:{
        const int Held=D.Holders.IndexOfByKey(U);
        if(K<3){
            if(Held>=0||M[K]||D.Holders[K]>=0)break;
            D.Holders[K]=U;
            R->ShowInteraction(ECoopMotion::Pickup,Now+.57);
            Say(TEXT("E у борта   •   погрузить      Q   •   вернуть на склад"));
            break;
        }
        if(K<5){
            const int Side=K-2;
            int Last=-1,Depth=0;
            for(int J=0;J<3;++J)if(M[J]==Side&&M[4+J]>Depth){Depth=M[4+J];Last=J;}
            if(Held>=0&&Held<3){
                M[Held]=Side;M[4+Held]=Depth+1;D.Holders[Held]=-1;
                R->ShowInteraction(ECoopMotion::Deposit,Now+.56);
            }else if(Last>=0){
                M[Last]=0;M[4+Last]=0;
            }else{
                Say(TEXT("Борт свободен   •   выберите груз с весом 6 кг"));break;
            }
            D.Rig=V(D.Score,D.Stock,0);D.Next=Now+.71;
            D.Score=D.Stock=0;
            for(int J=0;J<3;++J){
                if(M[J]==1)D.Score+=J==2?14:6;
                if(M[J]==2)D.Stock+=J==2?14:6;
            }
        }
        Say(FString::Printf(TEXT("Левый борт %d    •    Правый %d    •    Норма 12 кг поровну"),D.Score,D.Stock));
        if(D.Stock+D.Score>12)Say(TEXT("Перегруз   •   E у борта вернёт верхний ящик"));
        else if(D.Stock==6&&D.Score==6){
            if(D.Holders.ContainsByPredicate([](int32 H){return H>=0;}))Say(TEXT("Лишний груз   •   Q вернёт ящик на склад"));
            else if(K==5){D.DoorTime=Now;Win(TEXT("Груз в равновесии   •   12 кг"));}
            else Say(TEXT("Баланс 6 + 6   •   E у пульта отправки"));
        }
        break;
    }
    case 20:{
        const int Prior=S;
        if(K<S){S=K;Say(TEXT("Разрыв цепи   •   следующие узлы погасли"));}
        else if(K>S)Say(FString::Printf(TEXT("Подайте питание через звено %02d"),S+1));
        else if(++S==3)Win(TEXT("Все три звена под нагрузкой"));
        else Say(FString::Printf(TEXT("Под питанием   •   %d из 3"),S));
        if(S!=Prior){
            D.Owner=U;D.Item=K;D.Next=Now+.81;D.Turn=S>Prior?1.:-1.;
            const V Contact=V(663.+555*K,(K-1)*230.,151.);
            if((P-Contact).Size2D()>45.)R->SetActorRotation(FRotator(0,Bay().Heading+(Contact-P).Rotation().Yaw,0));
            R->ShowInteraction(ECoopMotion::PanelHold,D.Next);
        }
        break;
    }
    case 21:
        if(K==20){if(D.Score==5)Win();}
        else if(K>=0&&K<5&&!M[K]){
            M[K]=1;++D.Score;
            FMaterialPickup& Shard=D.Pickups.AddDefaulted_GetRef();
            Shard.User=U;Shard.Key=K;Shard.Point={1432.,300.*(K-2),66.};Shard.End=Now+1.155;
            if((P-Shard.Point).Size2D()>30.)R->SetActorRotation(FRotator(0,Bay().Heading+(Shard.Point-P).Rotation().Yaw,0));
            R->ShowInteraction(ECoopMotion::PanelHold,Now+.614);
            Say(D.Score==5?TEXT("Свод открыт   •   пройдите к выходу"):FString::Printf(TEXT("Резонанс   •   снято %d из 5 секций"),D.Score));
        }
        break;
    case 22:case 23:
        if(Now>=D.Until)break;
        if(K==20||(I==23&&K==21)){
            if(D.Score>=(I==22?3:1)){
                D.Tool=K==21?1:0;
                D.Rig.X=D.Until-Now;D.Holders.Init(-1,24);
                Win(FString::Printf(TEXT("Эвакуировано    %d"),D.Score));
            }
            break;
        }
        if(I==23&&K<3&&!M[K]){
            if(D.Until-Now<=3.){Say(TEXT("Меньше 3 секунд   •   сразу к выходу"));break;}
            M[K]=1;D.Holders[K]=U;++D.Score;D.Until-=3;
            R->ShowInteraction(ECoopMotion::Pickup,Now+.55);
            Say(FString::Printf(TEXT("Груз на %d жет.   •   личный рекорд команды %d   •   выход у шлюза"),D.Score*45,BestCargo*45));
        }else if(I==22&&K==3){
            int Held=D.Holders.IndexOfByKey(U);
            if(Held>=0&&Held<3&&!M[Held]){
                D.Holders[Held]=-1;M[Held]=1;++D.Score;
                R->ShowInteraction(ECoopMotion::Deposit,Now+.62);
                Say(FString::Printf(TEXT("На приёмке %d из 3   •   %s"),D.Score,D.Score==3?TEXT("К шлюзу"):TEXT("Ещё один рейс")));
            }
        }else if(I==22&&K<3&&D.Holders[K]<0&&!M[K]&&!D.Holders.Contains(U)){
            D.Holders[K]=U;R->ShowInteraction(ECoopMotion::Pickup,Now+.64);
            Say(TEXT("Посылка закреплена   •   на жёлтую платформу"));
        }break;
    case 24:{
        int Old=D.Seed%2;
        if(K%2==Old){
            M[S]=Old+1;++S;
            if(S==3)Win();else Say(TEXT("Проход принят   •   смотрите на следующий створ"));
            D.Seed=FMath::RandRange(0,999);
        }else{
            S=0;M[0]=M[1]=M[2]=0;D.Seed=2*FMath::RandRange(0,499)+(1-Old);
            Say(TEXT("Маршрут изменился   •   вернитесь к бирюзовому сигналу"));
        }
        break;
    }
    case 25:
        if(D.Stock<=0||M[K]||D.Owner==U)break;
        if(!K){
            M[0]=1;--D.Stock;D.Tool=1;D.DoorTime=Now;
            Say(TEXT("Резак собран   •   +1 к добыче в 26"));
            if(M[1]&&!Loft::Active(D))Win(TEXT("Дом обустроен   •   добыча в 26 усилена"));
        }else if(K==1&&!S&&!R->bIsCrouched){
            D.Rig=P;D.Owner=U;S=1;D.Next=Now+Loft::Duration;
            freeze(R);R->SetActorEnableCollision(false);
            R->ShowInteraction(ECoopMotion::PanelHold,D.Next);
            R->SetActorRotation(FRotator(0,Bay().Heading,0));C->ClientSetRotation(FRotator(-8.,Bay().Heading+34.,0.),true);
            Say(TEXT("Установка света   •   Q спуститься"));
        }
        break;
    case 26:
        if(K==0&&D.Item<0){
            D.Item=2+D.Tool*3+(Improvements&1);D.Owner=U;
            D.Next=Now+.866;D.DoorTime=0.;D.Third=-1;
            R->ShowInteraction(ECoopMotion::Pickup,Now+.69);
            Say(FString::Printf(TEXT("В корзине %d   •   отправляйтесь к лотку"),D.Item));
        }
        if(K==1&&U==D.Owner){
            int Sale=D.Item;if(!Place())break;
            D.Stock+=Sale;D.Score+=Sale;
            D.DoorTime=Now;D.Rig=Loc(R);D.Third=U;M[5]=uint8(Sale);++M[4];
            if(D.Tool>0)Win(FString::Printf(TEXT("Добыто за два цикла    %d"),D.Score));
            else Say(TEXT("Улучшите бур у верстака за 2 жетона"));
        }
        if(K==2&&D.Stock>=2&&!D.Tool&&D.Item<0){
            D.Stock-=2;++D.Tool;S=1;Say(TEXT("Бур усилен   •   следующая корзина на 3 больше"));
        }break;
    case 27:{
        const int Held=D.Holders.IndexOfByKey(U);
        if(K<2&&Held<0&&!M[K]&&D.Holders[K]<0){
            D.Holders[K]=U;
            R->ShowInteraction(ECoopMotion::Pickup,Now+.65);
            Say(TEXT("Заказ закреплён   •   E у прилавка   •   Q на склад"));
        }else if(K==2&&Held>=0&&Held<2&&!M[Held]){
            D.Holders[Held]=-1;M[Held]=1;++D.Score;
            R->ShowInteraction(ECoopMotion::Deposit,Now+.56);
            Say(FString::Printf(TEXT("Заказ принят   •   на прилавке %d из 2"),D.Score));Done(2);
        }else if(K>=3&&U==Agent&&K-3==Secret&&!Accepted.Contains(U)){
            C->Whisper(TEXT("Личная находка получена   •   звезда коллекции"));
            Accepted.Add(U);
            if(auto* PS=C->GetPlayerState<ACoopPlayerState>()){PS->Merit=1;PS->ForceNetUpdate();}
        }
        break;
    }
    case 28:{
        const int Held=D.Holders.IndexOfByKey(U);
        int Occupied=S;
        for(int k=0;k<3;++k)if(D.Holders[k]>=0)++Occupied;
        if(K<3&&Occupied<2&&Held<0&&!M[K]&&D.Holders[K]<0){
            D.Holders[K]=U;R->ShowInteraction(ECoopMotion::Pickup,Now+.62);
            Say(TEXT("Несите модуль к замку   •   E установить   •   Q вернуть"));
        }else if(K==3&&Held>=0&&Held<3&&S<2&&!M[Held]){
            D.Holders[Held]=-1;M[Held]=1;++S;
            R->ShowInteraction(ECoopMotion::Deposit,Now+.55);
            Say(S==1?TEXT("Добавьте второй модуль"):TEXT("Нажмите E ещё раз у верстака, чтобы проверить пару"));
        }else if(K==3&&S==2&&M[0]){
            D.Tool=M[1]?1:2;D.DoorTime=Now;
            Win(D.Tool==1?TEXT("Оптическая турбина   •   замок открыт"):TEXT("Световой импульс   •   замок открыт"));
        }else if(K==3)Say(TEXT("Линза с ротором или импульсом   •   Q очистить верстак"));
        break;
    }
    case 30:
        if(Bodies.IsValidIndex(K)&&Bodies[K]){
            V Forward=R->GetActorForwardVector();Forward.Z=0;Forward.Normalize();
            auto* Load=Bodies[K].Get();
            V Delta=Load->GetActorLocation()-R->GetActorLocation();
            if(V::DotProduct(Forward,Delta)<20){Say(TEXT("Повернитесь к блоку   •   Q вернуть на старт"));break;}
            Load->Body->SetPhysicsAngularVelocityInDegrees(V::ZeroVector);
            auto* Impact=D.Pickups.FindByPredicate([U](const FMaterialPickup& E){return E.User==U;});
            if(!Impact)Impact=&D.Pickups.AddDefaulted_GetRef();
            Impact->User=U;Impact->Key=K;Impact->Point=Bay().Local(Load->GetActorLocation());Impact->End=Now+.579;
            R->ShowInteraction(ECoopMotion::PanelHold,Now+.51);
            Load->Drop(Forward*(K?616:584)+V(0,0,66));
            Say(TEXT("Ведите к рамке своего цвета   •   Q вернуть блок"));
        }break;
    case 31:
        if(S)break;
        if(!K&&Take()){
            if(D.Partner==U)D.Partner=-1;
            Say(TEXT("E   у основания крана    •    Q вернуть колпак"));
        }else if(K==2&&D.Owner!=U&&P.Z>333.&&!Winch::Active(D)){
            D.Partner=U;D.Until=Now+29.;++M[8];M[9]=1;
            D.Pickups.SetNum(1);auto& Crew=D.Pickups[0];
            Crew.User=U;Crew.Key=K;Crew.Point=P;Crew.End=Now+Winch::Duration;
            freeze(R);R->ShowInteraction(ECoopMotion::PanelHold,Now+Winch::Return);
            Say(TEXT("Верхний привод готов   •   напарник надевает колпак внизу"));
        }else if(K==1&&Place()){
            D.Rig=P+V(FMath::Cos(FMath::DegreesToRadians(R->GetActorRotation().Yaw-Bay().Heading))*53.,
                FMath::Sin(FMath::DegreesToRadians(R->GetActorRotation().Yaw-Bay().Heading))*53.,4.);
            D.Tool=D.Partner>=0&&D.Partner!=U&&D.Until>Now?1:0;
            D.Third=U;S=1;D.DoorTime=Now;D.Next=Now+(D.Tool?1.954:2.79);
            Say(D.Tool?TEXT("Два привода   •   ускоренный подъём"):TEXT("Подъём   •   шапка растёт"));
        }
        break;
    case 32:
        if(K<16){
            if(D.Stock<4+4*D.Tool){Gather(9.);M[K]=1;++D.Stock;
                if(D.Tool&&D.Stock<8&&!M[K^1]){M[K^1]=1;++D.Stock;}}
            else Say(TEXT("Мешок полон   •   сдайте пыль"));
        }else if(K==20){
            D.Rig=P;D.DoorTime=Now;D.Third=U;M[53]=uint8(D.Stock);D.Score+=D.Stock;D.Stock=0;
            R->ShowInteraction(ECoopMotion::Deposit,Now+.764);
            Say(FString::Printf(TEXT("Пыль в контейнере   •   %d из 16"),D.Score));
        }else if(K==21){D.Tool=1;Say(TEXT("Двойная щётка   •   мешок на восемь мер"));}
        if(D.Tool&&D.Score>=16)Win();break;
    case 33:
        if(K==30){D.Score+=D.Stock;D.Stock=0;Say(TEXT("Кожура собрана   •   автомат доступен после шести лотков"));}
        else if(K==31&&D.Pickups.IsEmpty()&&D.Stock==0){
            D.Tool=1;S=1;D.DoorTime=Now;D.Next=Now+.42;M[49]=uint8(D.Score);
            Say(TEXT("Барабан вращается   •   партия обрабатывается"));
        }else if(K<24&&!D.Tool&&!M[K]){
            if(D.Pickups.ContainsByPredicate([U](const FMaterialPickup& Hit){return Hit.User==U;}))break;
            Gather(108.);D.Pickups.Last().End=Now+.852;M[K]=2;
            R->ShowInteraction(ECoopMotion::PanelHold,Now+.852);
            Say(TEXT("Снимаем кожуру   •   Q отменить"));
        }
        if(D.Score==24&&D.Tool)Win();break;
    case 34:
        if(Now>=D.Next&&S<6){
            D.Next=Now+.48;D.DoorTime=Now;D.Third=U;D.Rig=P;++S;
            R->ShowInteraction(ECoopMotion::PanelHold,Now+.422);
            if(S==6)Win(TEXT("Открыт световой маяк"));
            else Say(FString::Printf(TEXT("Слой %d снят   •   двигайтесь к центру"),S));
        }break;
    case 35:case 38:
        if(K==14&&I==35&&D.Score==6){
              if(S>=6||Now<D.Next)break;
              D.Next=Now+.357;D.DoorTime=Now;D.Third=U;++S;
              R->ShowInteraction(ECoopMotion::Deposit,Now+.36);
              if(S==6)Win(TEXT("Маяк собран   •   включён огонь"));
              else Say(FString::Printf(TEXT("Секция %d установлена   •   удерживайте E для сборки"),S));break;}
        if(K<12&&D.Holders[K]<0&&!D.Holders.Contains(U)&&!M[K]){
            if(I==38)Gather(19.);
            D.Holders[K]=U;R->ShowInteraction(ECoopMotion::Pickup,Now+.57);
            Say(K%2?TEXT("Несите в янтарный лоток"):TEXT("Несите в бирюзовый лоток"));
        }else if(K>=12){
            int Held=D.Holders.IndexOfByKey(U);
            if(Held>=0&&K-12==Held%2){
                M[Held]=1;D.Holders[Held]=-1;++D.Score;R->ShowInteraction(ECoopMotion::Deposit,Now+.56);
                if(I==38){
                      JobEffect(Held,{815.+490*(Held/2),Held%2?849.1:-849.1,34.},2.44);
                      Say(Held%2?TEXT("Металл отсортирован   •   у дорожки выросло дерево"):TEXT("Стекло принято   •   клумба цветёт"));
                      Done(10);
                  }else Say(D.Score==6?TEXT("Все детали на месте   •   соберите маяк"):TEXT("Деталь подходит"));
            }else Say(TEXT("Сверьте цвет груза и лотка"));
        }break;
    case 36:
        if(K==30){D.Stock=1;R->ShowInteraction(ECoopMotion::Pickup,Now+.6);Say(TEXT("Капсула найдена   •   соберите восемь срезов"));}
        else if(++M[K]==2){Gather(13.);++D.Score;Say(TEXT("Срез собран   •   искры укажут место тайника"));}
        else{JobEffect(K,PickupPoint,.83);Say(TEXT("Скошено   •   удерживайте E для сбора"));}
        if(D.Stock&&D.Score>=8)Win();break;
    case 37:
        if((K==0&&!A&&U!=D.Partner)||(K==1&&!B&&U!=D.Owner)){
            (K==0?D.Owner:D.Partner)=U;R->SetInVehicle(true);
            R->SetActorLocationAndRotation(Bay().World({715,K?572.:-572.,137}),FRotator(0,Bay().Heading,0),false,nullptr,ETeleportType::TeleportPhysics);
            C->ClientSetRotation(FRotator(-16,Bay().Heading,0),true);
            Say(D.Owner>=0&&D.Partner>=0?TEXT("A D   объезд клумб     W   быстрее     S   тормоз     Q   пауза"):TEXT("Ожидание второго пилота"));
        }break;
    case 39:
        if(K<6&&M[K]<2&&!D.Holders.Contains(U)){
            Gather(M[K]?28.:65.);
            if(++M[K]==2){
                D.Holders[K]=U;Haul();
                R->ShowInteraction(ECoopMotion::Pickup,Now+.56);
                Say(TEXT("Везите образец к ситу   •   Q вернуть пробу"));
            }else Say(TEXT("Пласт снят   •   удерживайте E для погрузки"));
        }else if(K==10&&!D.Stock){
            const int Held=D.Holders.IndexOfByKey(U);
            if(Held>=0&&Held<6){
                D.Stock=Held==D.Seed%6?10:1;D.Holders[Held]=-1;Haul();
                S=1;D.DoorTime=Now;D.Next=Now+1.159;D.Rig=P;D.Third=U;M[31]=Held+1;
                R->ShowInteraction(ECoopMotion::Deposit,Now+.59);
                Say(TEXT("Сито работает   •   посмотрите на экран анализатора"));
            }
        }else if(K==11&&D.Stock&&S==2){
            if(D.Stock>=10){
                S=3;
                for(int j=0;j<6;++j)D.Holders[j]=-1;
                Haul();Win(TEXT("Найдена световая жила"));
            }else{
                ++D.Score;D.Stock=0;S=0;D.Third=-1;D.DoorTime=0;M[31]=0;
                Say(TEXT("Чистый грунт   •   возьмите ещё пробу"));
            }
        }
        break;
    case 40:
        if(K==20){
            Accepted.Add(U);D.Consents=Accepted.Num();M[32+U%32]=1;Say(FString::Printf(TEXT("Согласие   %d из %d   •   минимум двое"),D.Consents,ParticipantCount));
            if(ParticipantCount>=2&&D.Consents==ParticipantCount){
                S=1;Agent=Accepted.Array()[FMath::RandRange(0,D.Consents-1)];
                for(auto It=GetWorld()->GetPlayerControllerIterator();It;++It)if(auto* PC=Cast<AFacilityController>(It->Get());PC&&PC->PlayerState&&PC->PlayerState->GetPlayerId()==Agent)
                    PC->Whisper(TEXT("Тайная роль   •   Q рядом с чистым местом вернёт пятно дважды"));
            }
        }else if(S&&Accepted.Contains(U)&&!M[K]){JobEffect(K,PickupPoint,.566);M[K]=1;++D.Score;Done(12);}break;
    case 41:
        if(K<4&&!M[K]&&!D.Holders.Contains(U)){
            JobEffect(K,PickupPoint,.57);M[K]=1;++D.Score;
            R->ShowInteraction(ECoopMotion::Pickup,Now+.57);
        }else if((K==4||K==5)&&!M[K]&&D.Holders[K]<0&&!D.Holders.Contains(U)){
            D.Holders[K]=U;Cabinet();
            R->ShowInteraction(ECoopMotion::Pickup,Now+.571);
            Say(K==4?TEXT("Стол   •   широкий прямоугольник"):TEXT("Кресло   •   квадратный контур"));
        }else if((K==6||K==7)&&D.Holders[K-2]==U&&!M[K-2]){
            JobEffect(K-2,Bay().Local(R->GetActorTransform().TransformPosition(V(K==6?70.:78.,0.,-27.))),.481);
            D.Holders[K-2]=-1;M[K-2]=1;Cabinet();++D.Score;
            R->ShowInteraction(ECoopMotion::Deposit,Now+.51);Say(TEXT("Мебель на своём месте"));
        }else Say(TEXT("Форма мебели подходит ко второму контуру"));
        Done(6);break;
    case 42:{
        D.Tool=M[32+U%32];D.Partner=U;D.Next=Now+.54;D.Rig=Station(K);D.Item=K;
        int Layer=M[K];
        for(int i=0;i<24;++i)if((i==K||(D.Tool&&FMath::Abs(K-i)==1&&i/4==K/4))&&M[i]==Layer&&Layer<2){
            auto* Tile=D.Pickups.FindByPredicate([i](const FMaterialPickup& Hit){return Hit.Key==i;});
            if(!Tile)Tile=&D.Pickups.AddDefaulted_GetRef();
            Tile->Key=i;Tile->User=U;Tile->End=Now+.462;
            Tile->Point=V(i-K,D.Tool,0.);
            if(++M[i]==2)++D.Score;
        }
        Say(Layer?TEXT("Мозаика открыта"):TEXT("Пена нанесена   •   E смыть"));
        Done(24);break;
    }
    case 43:
        if(!S){
            if(K<8||K>10||M[K])break;
            D.Partner=U;D.Next=Now+.67;D.Rig={1311,PickupPoint.Y,152};M[K]=1;
            int Clean=M[8]+M[9]+M[10];
            if(Clean==3){S=1;Say(TEXT("Корпус чист   •   соберите лом магнитом"));}
            else Say(FString::Printf(TEXT("Очищено секций    %d из 3"),Clean));
        }else if(S==1&&K>=0&&K<4&&!M[K]){
            Gather(13.);M[K]=1;
            if(++D.Stock==4){S=2;Say(TEXT("Сырья достаточно   •   включите переработчик"));}
            else Say(FString::Printf(TEXT("Собрано лома    %d из 4"),D.Stock));
        }else if(S==2&&K==6&&Take()){
            S=3;D.Stock=1;D.Rig={2854.,0.,179.};D.DoorTime=Now;M[25]=1;
            Carrier=C->GetPlayerState<ACoopPlayerState>();Say(TEXT("Привод готов   •   отнесите его к кабине трамвая"));
        }
        else if(S==3&&K==0){
            if(D.Item==6&&Place()){
                D.Rig=Bay().Local(R->GetActorTransform().TransformPosition({39.2,0.,24.}));
                D.DoorTime=Now;CancelOffer();D.Stock=0;Win(TEXT("Трамвай снова в строю"));
            }
            else Say(TEXT("Монтаж выполняет робот с приводом"));
        }break;
    case 44:
        if(K==0&&Take()){
            S=1;Carrier=C->GetPlayerState<ACoopPlayerState>();D.Rig={758.,0.,143.};D.DoorTime=Now;M[25]=1;
            Say(TEXT("Отнесите коробку к весам   •   Q передача"));
        }else if(K==1&&U==D.Owner){
            D.Stock=2+D.Seed%7;S=2;D.DoorTime=Now;M[25]=0;CancelOffer();
            D.Rig=Bay().Local(R->GetActorTransform().TransformPosition({43.7,0.,20.}));
            Say(FString::Printf(TEXT("Масса   %d кг   •   выберите весовой коридор"),D.Stock));
        }else if((K==2||K==3)&&U==D.Owner){
            if(K==(D.Stock<5?2:3)){
                S=3;M[27]=K;D.DoorTime=Now;M[25]=0;CancelOffer();
                Say(TEXT("Вес принят   •   переходите к упаковке"));
            }else Say(TEXT("Проверьте вес и цвет коридора"));
        }else if(K==4&&U==D.Owner){
            S=4;D.DoorTime=Now;M[25]=0;CancelOffer();
            D.Rig=Bay().Local(R->GetActorTransform().TransformPosition({43.7,0.,20.}));
            Say(TEXT("Упаковка готова   •   отнесите к выдаче"));
        }else if(K==5&&Place()){
            D.DoorTime=Now;M[25]=0;CancelOffer();Carrier=nullptr;
            D.Rig=Bay().Local(R->GetActorTransform().TransformPosition({43.7,0.,20.}));
            S=5;D.Score=1;Say(TEXT("Первое отправление вручено   •   включите ленту"));
        }
        else if(K==6){S=6;D.Rig.X=740;D.Next=Now+4.24;Say(TEXT("Лента запущена   •   ещё две посылки"));}break;
    case 45:
        if(D.Speed!=0)break;
        if(K==14&&P.Z<182.&&S>0){
            bool Occupied=false;
            for(auto& Member:PlayerArray)if(Member&&Member->GetPawn()&&Aboard(Loc(Member->GetPawn())))Occupied=true;
            if(Occupied||!D.Pickups.IsEmpty()){
                M[20]=1;Say(TEXT("На площадке ждут кабину   •   Q на ярус ниже"));
            }else StartLift(-S);
            break;
        }
        if(!Aboard(P))break;
        if(!K){
            if(D.Pickups.IsEmpty())StartLift(S<4?1:-1);
            else Say(TEXT("Завершите проход щёткой перед подъёмом"));
        }else if(K<=12&&S==(K-1)/3+1&&!M[K]&&!D.Pickups.ContainsByPredicate([U](const FMaterialPickup& Item){return Item.User==U;})){
            auto& Stroke=D.Pickups.AddDefaulted_GetRef();
            Stroke.User=U;Stroke.Key=K;Stroke.Point=Station(K);Stroke.End=Now+.861;
            M[K]=2;R->ShowInteraction(ECoopMotion::PanelHold,Stroke.End);
            Say(TEXT("Щётка на стекле   •   Q отвести"));
        }break;
    case 46:
        if(!K&&D.Owner==-1&&Now>=D.Next){
            D.Owner=U;D.Partner=D.Third=-1;D.Tool=0;S=1;D.DoorTime=Now+1.08+.123*(D.Seed%8);
            D.Next=Now;
            R->SetActorRotation(FRotator(0,Bay().Heading,0));
            D.Until=D.DoorTime+6.25;D.Item=1+D.Seed%3;
            R->ShowInteraction(ECoopMotion::PanelHold,D.Until);
            Say(TEXT("Луч в воде   •   дождитесь свечения у сачка"));
        }else if(K==1&&S==2&&U!=D.Owner&&D.Owner!=-1&&U==D.Third&&Now<D.Until){
            const bool Fits=D.Stock+D.Item<=6;
            if(A)A->ShowInteraction(ECoopMotion::Idle,0);
            R->ShowInteraction(ECoopMotion::Pickup,Now+.67);
            D.Partner=U;D.Third=INDEX_NONE;D.Tool=Fits?1:2;
            R->SetActorRotation(FRotator(0,Bay().Heading,0));
            if(Fits){D.Stock+=D.Item;M[D.Score]=D.Item;++D.Score;
                Say(FString::Printf(TEXT("В садке %d из 6 кг   •   ещё один заброс"),D.Stock));
            }else Say(TEXT("Лимит 6 кг   •   призма вернулась в воду"));
            D.Owner=-1;D.Until=0;D.Item=-1;S=0;
            D.Seed=FMath::RandRange(0,999);
            if(!Fits)D.Seed-=D.Seed%3;
            D.Next=Now+Tide::Haul;
            if(D.Stock>=5)Win(FString::Printf(TEXT("Бухта   •   общий улов %d кг"),D.Stock));
        }break;
    }
}

bool AFacilityState::Aboard(const FVector& P)const{
    return P.X>1153&&P.X<1615&&FMath::Abs(P.Y)<390&&FMath::Abs(P.Z-D.Rig.Z-96)<71;
}
double AFacilityState::DeckHeight()const{
    if(D.Speed==0)return D.Rig.Z;
    double Fraction=FMath::Clamp((GetServerWorldTimeSeconds()-D.DoorTime)/FMath::Max(.02,D.Next-D.DoorTime),0.,1.);
    return D.Rig.Z-D.Speed*(1-Fraction*Fraction*(3.-2.*Fraction));
}
void AFacilityState::StartLift(int32 Delta){
    if(!HasAuthority()||D.Id!=45||D.Speed!=0||D.Stage+Delta<0||D.Stage+Delta>4||!Delta)return;
    Anchors.Reset();D.Holders.Init(-1,24);
    for(auto& P:PlayerArray)if(P)if(auto* R=Cast<ACoopCharacter>(P->GetPawn())){
        auto Q=Bay().Local(R->GetActorLocation());
        if(!Aboard(Q))continue;
        Q.Z=98;D.Holders[Anchors.Num()]=P->GetPlayerId();Anchors.Add(P->GetPlayerId(),Q);
        R->GetCharacterMovement()->StopMovementImmediately();R->GetCharacterMovement()->DisableMovement();
    }
    if(Anchors.IsEmpty()&&Delta>0)return;
    D.DoorTime=GetServerWorldTimeSeconds();D.Next=D.DoorTime+.82+.65*FMath::Abs(Delta);
    D.Speed=Delta*360.f;D.Stage+=Delta;D.Rig.Z=D.Stage*360.;
    D.Notice=Delta>0?TEXT("Подъём   •   поручни закрыты"):TEXT("Спуск   •   оставайтесь на площадке");
    ForceNetUpdate();
}
void AFacilityState::UpdateLift(bool Finish){
    const double Height=DeckHeight();
    for(auto& P:PlayerArray)if(P)if(auto* R=Cast<ACoopCharacter>(P->GetPawn())){
        FVector* Pos=Anchors.Find(P->GetPlayerId());
        if(!Pos)continue;
        R->SetActorLocation(Bay().World(*Pos+FVector(0,0,Height)),false,nullptr,ETeleportType::TeleportPhysics);
        if(Finish){R->GetCharacterMovement()->SetMovementMode(MOVE_Walking);R->ForceNetUpdate();}
    }
    if(Finish){
        D.Speed=0;D.Holders.Init(-1,24);Anchors.Reset();D.Next=0;
        if(D.Stage==0)D.Marks[20]=0;
        D.Notice=FString::Printf(TEXT("Ярус %d   •   чистых окон %d из 12"),D.Stage,D.Score);
        if(D.Score==12&&D.Stage==0)Win(TEXT("Двенадцать чистых окон   •   команда внизу"));ForceNetUpdate();
    }
}
