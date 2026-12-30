#include "Facility.h"
#include "Meridian.h"
#include "RoomReadout.h"
#include "CityFoley.h"
#include "Chartroom.h"
#include "TimeGallery.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "Camera/CameraActor.h"
#include "Kismet/GameplayStatics.h"

namespace
{
int WardrobeAt(const AFacilityState* City,const APawn* Robot)
{
    if(!City||!Robot||City->Phase||City->D.Id!=1||!City->Library||City->Library->Bays.IsEmpty())return INDEX_NONE;
    const FVector P=City->Bay().Local(Robot->GetActorLocation());
    if(P.Z>175.||FMath::Abs(P.Y)<253.||FMath::Abs(P.Y)>393.)return INDEX_NONE;
    const int Row=FMath::RoundToInt((P.X-537.)/171.);
    if(Row<0||Row>4||FMath::Abs(P.X-(537.+Row*171.))>85.5)return INDEX_NONE;
    return Row+(P.Y>0?5:0);
}
}

void AFacilityController::DriveKey(FName Key,bool Down){
#if !UE_BUILD_SHIPPING
    if(IsLocalController())InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),FKey(Key),Down?IE_Pressed:IE_Released,FPlatformTime::Cycles64()));
#endif
}
void AFacilityController::SetupInputComponent(){
    Super::SetupInputComponent();
    auto Key=[&](FKey K,TFunction<void()> Action,EInputEvent Event=IE_Pressed){
        FInputKeyBinding B(FInputChord(K),Event);B.KeyDelegate.GetDelegateForManualSet().BindLambda([Action](){Action();});InputComponent->KeyBindings.Add(MoveTemp(B));
    };
    Key(EKeys::M,[this]{OrdersOpen=false;MapOpen=!MapOpen;if(MapOpen)if(auto* S=GetWorld()->GetGameState<AFacilityState>())Cursor=S->Target;});
    Key(EKeys::U,[this]{
        if(auto* S=GetWorld()->GetGameState<AFacilityState>();MapOpen&&!OrdersOpen&&S)Cursor=S->NextChallenge(Cursor<46?Cursor+1:2);
    });
    Key(EKeys::Y,[this]{
        auto* S=GetWorld()->GetGameState<AFacilityState>();
        if(HasAuthority()&&IsLocalController()&&!MapOpen&&S&&S->Phase==0&&S->D.Id==1){
            S->Showcase=(S->Showcase+1)%S->FleetChoices(S->Earnings);
            S->StoreCrew();S->ForceNetUpdate();
        }
    });
    Key(EKeys::G,[this]{if(MapOpen&&OrdersOpen){PostAccept();return;}if(MapOpen){StreetAction(1,Cursor);MapOpen=false;}else StreetAction(2);});
    Key(EKeys::Z,[this]{
        if(auto* S=GetWorld()->GetGameState<AFacilityState>()){
            if(S->InTown()){StreetAction(12,0);MapOpen=false;}
            else if(!MapOpen&&S->D.Id==13)InputArc(12);
        }
    });
    Key(EKeys::X,[this]{
        if(auto* S=GetWorld()->GetGameState<AFacilityState>()){
            if(S->InTown()){StreetAction(12,1);MapOpen=false;}
            else if(!MapOpen&&S->D.Id==13)InputArc(13);
        }
    });
    Key(EKeys::C,[this]{
        auto* S=GetWorld()->GetGameState<AFacilityState>();
        if(!MapOpen&&S&&S->D.Id==13){InputArc(14);return;}
        if(!MapOpen&&S&&S->InCar(PlayerState))DriverCamera=(DriverCamera+1)%3;
    });
    Key(EKeys::LeftMouseButton,[this]{
        if(MapOpen){MapClick();return;}
        if(auto* S=GetWorld()->GetGameState<AFacilityState>();S&&S->D.IsToolTarget(S->Nearest(GetPawn())))InputArc(0);
    });
    Key(EKeys::RightMouseButton,[this]{if(MapOpen)MapOpen=false;});
    Key(EKeys::P,[this]{
        if(MapOpen){TogglePostDirectory();return;}
        auto* S=GetWorld()->GetGameState<AFacilityState>();
        const auto* Robot=Cast<ACoopCharacter>(GetPawn());
        if(!S||!S->InTown()||!Robot||!PlayerState)return;
        const bool Escort=S->Mail.Keeper>=0&&PlayerState->GetPlayerId()!=S->Mail.Keeper&&!HasAuthority();
        if(S->InCar(PlayerState)||Robot->AtBench()||Escort){
            MapOpen=true;Cursor=S->Target;TogglePostDirectory();
        }else StreetAction(4);
    });
    Key(EKeys::MouseScrollUp,[this]{if(MapOpen&&OrdersOpen)PostStep(-PostPage);});
    Key(EKeys::MouseScrollDown,[this]{if(MapOpen&&OrdersOpen)PostStep(PostPage);});
    Key(EKeys::O,[this]{if(auto* S=GetWorld()->GetGameState<AFacilityState>();S&&S->InTown()){
        if(Lookout>=0)ToggleLens(true);
        StreetAction(6);MapOpen=false;
    }});
    Key(EKeys::L,[this]{if(auto* S=GetWorld()->GetGameState<AFacilityState>();S&&S->InTown()){
        if(Lookout>=0)ToggleLens(true);
        StreetAction(7);MapOpen=false;
    }});
    Key(EKeys::I,[this]{if(auto* S=GetWorld()->GetGameState<AFacilityState>();S&&S->InTown()){
        if(Lookout>=0)ToggleLens(true);
        StreetAction(8);MapOpen=false;
    }});
    Key(EKeys::H,[this]{StreetAction(3);});
    Key(EKeys::N,[this]{EffectsMuted=!EffectsMuted;});
    Key(EKeys::J,[this]{InputArc(11);});
    auto Nav=[this](int N){
        if(MapOpen&&OrdersOpen){PostStep(FMath::Abs(N)==23?FMath::Sign(N)*PostPage:N);return;}
        if(MapOpen)Cursor=(Cursor-1+N+46)%46+1;
    };
    Key(EKeys::Right,[Nav]{Nav(23);});Key(EKeys::Left,[Nav]{Nav(-23);});
    Key(EKeys::Up,[Nav]{Nav(-1);});Key(EKeys::Down,[Nav]{Nav(1);});
    Key(EKeys::Home,[this]{InputArc(2);});
    Key(EKeys::Q,[this]{InputArc(3);});
    Key(EKeys::V,[this]{InputArc(4);});
    Key(EKeys::T,[this]{PTT(true);}); Key(EKeys::T,[this]{PTT(false);},IE_Released);
    Key(EKeys::B,[this]{
        if(MapOpen)return;
        if(auto* S=GetWorld()->GetGameState<AFacilityState>();S&&S->InTown())StreetAction(11);
        else TapRadio();
    });
    Key(EKeys::K,[this]{TapMute();});
    
    Key(EKeys::BackSpace,[this]{if(MapOpen&&OrdersOpen){PostBack();return;}if(auto* GI=GetGameInstance<UCoopGameInstance>())GI->LeaveSession();});
}
void AFacilityController::InputArc(int Cmd){
    auto* S=GetWorld()->GetGameState<AFacilityState>();if(!S||!S->Library||!GetPawn())return;
    if(MapOpen&&(Cmd==0||Cmd==3||Cmd==4))return;
    if(auto* Member=GetPlayerState<ACoopPlayerState>();S->Phase&&Member&&!Member->Participates){
        if(Cmd==3)FocusNext=true;
        return;
    }
    if(S->InTown()&&(Cmd==0||Cmd==3))if(auto* R=Cast<ACoopCharacter>(GetPawn());R&&R->AtBench()){StreetAction(11);return;}
    if((Cmd==0||Cmd==3)&&!MapOpen&&S->InTown()&&!S->InCar(PlayerState)&&S->Mail.Goal()<0){
        const int32 Dial=Meridian::Read(GetPawn()->GetActorLocation());
        if(Dial>0&&!S->Closest(GetPawn())){
            if(Cmd==0){OrdersOpen=false;MapOpen=true;Cursor=Dial;}
            else StreetAction(15,Dial);
            return;
        }
    }
    if(Cmd==0&&!MapOpen&&S->D.Id==1&&!S->InCar(PlayerState)&&Chartroom::Close(GetPawn()->GetActorLocation())){
        MapOpen=true;Cursor=S->Target;return;
    }
    if(Cmd==3&&!MapOpen&&S->InTown()&&!S->InCar(PlayerState)){
        const int Case=TimeGallery::Sample(GetPawn()->GetActorLocation());
        if(Case>0){
            if(Lookout>=0)ToggleLens(true);
            StreetAction(9,Case);return;
        }
    }
    if((Cmd==0||Cmd==3)&&!MapOpen&&ToggleLens(Cmd==3))return;
    if(Cmd==4&&S->D.Id==14){SendProbe();return;}
    if(Cmd==4&&S->InTown()){StreetAction(10);return;}
    if(Cmd==3&&S->InTown()){if(!MapOpen)StreetAction(5);return;}
    if(Cmd==0&&S->InTown()){if(!MapOpen)StreetAction(0);return;}
    if(Cmd==0&&!S->Phase&&S->D.Id==1){
        const int Booth=WardrobeAt(S,GetPawn());
        if(Booth>=0){Command(S->D.Epoch,Booth,Cmd);return;}
    }
    if(Cmd==0&&HasAuthority()&&!S->Phase){
        for(auto& B:S->Library->Bays)if(B.Number!=S->D.Id&&(B.Entry-GetPawn()->GetActorLocation()).Size2D()<218){
            Cursor=B.Number;MapOpen=true;ServerStart();return;
        }
    }
    if(Cmd==0&&S->D.Id>=32){
        ToolEpoch=S->D.Epoch;
        RepeatWork=GetWorld()->GetTimeSeconds()+.49;
    }
    Command(S->D.Epoch,S->Nearest(GetPawn()),Cmd);
}
void AFacilityController::Command_Implementation(int Epoch,int Key,int Cmd){
    auto* S=GetWorld()->GetGameState<AFacilityState>();
    if(!S||S->D.Epoch!=Epoch||Cmd<0||Cmd>16||(Cmd>=15&&S->D.Id!=37))return;
    if(Cmd==2&&IsLocalController()){MapOpen=false;S->ResetBay(1);S->StationCars();return;}
    double Now=GetWorld()->GetTimeSeconds();
    if(Cmd!=1 && Now<Throttle)return;
    if(Cmd!=1)Throttle=Now+.075;
    if(Cmd==0&&!S->Phase&&S->D.Id==1){
        const int Booth=WardrobeAt(S,GetPawn());
        if(Booth>=0&&Booth==Key){
            ServerChoose(Booth);
            UE_LOG(LogTemp,Display,TEXT("CITY_ROSTER picked=%02d slot=%d"),Booth+1,PlayerState?PlayerState->GetPlayerId():-1);
        }
        return;
    }
    if(Cmd==11){
        if(auto* PS=GetPlayerState<ACoopPlayerState>()){PS->CityHelmet=!PS->CityHelmet;PS->ForceNetUpdate();}
        return;
    }
    S->Act(this,Key,Cmd);
}
void AFacilityController::Whisper_Implementation(const FString& Info){
    GlyphOrder=FIntVector::ZeroValue;
    Quiet();PrivateNote=Info;RadioOn=false;MapOpen=false;ProbeCount=ProbeMuted=0;ProbeGain=0;
    StreamsPeak=StreamsMuted=0;ProbeAt=LightNext=0;
}
void AFacilityController::PersonalPanel_Implementation(FIntVector Symbols){
    GlyphOrder=Symbols;
    PrivateNote=FString::Printf(TEXT("Порядок знаков   •   %d   %d   %d"),Symbols.X,Symbols.Y,Symbols.Z);
}
void AFacilityController::PlayerTick(float Dt){
    Super::PlayerTick(Dt);
    if(!IsLocalController())return;
    auto* S=GetWorld()->GetGameState<AFacilityState>();
    if(!S)return;
    if(OrdersOpen&&(!MapOpen||!S->InTown()||PostEpoch!=S->D.Epoch))OrdersOpen=false;
    if(MapFocus!=MapOpen){
        MapFocus=MapOpen;
        if(MapOpen){
            RestoreCursor=bShowMouseCursor;
            FInputModeGameAndUI Mode;
            Mode.SetHideCursorDuringCapture(false);
            Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
            SetInputMode(Mode);bShowMouseCursor=true;
            SetIgnoreLookInput(true);SetIgnoreMoveInput(true);
        }else{
            SetIgnoreLookInput(false);SetIgnoreMoveInput(false);
            if(!RestoreCursor){bShowMouseCursor=false;SetInputMode(FInputModeGameOnly());}
        }
    }
    if(auto* Member=GetPlayerState<ACoopPlayerState>();S->Phase&&Member&&!Member->Participates){
        WatchCrew(S,Dt);return;
    }
    Following=SeenRobot=FocusEpoch=INDEX_NONE;FocusNext=false;FollowCar.Reset();
    CityInput(Dt);
    if(!Effects)Effects=MakeShared<FCityFoley>();
    Effects->Tick(*this,*S,Dt);
    if(ToolEpoch==S->D.Epoch){
        const double Now=GetWorld()->GetTimeSeconds();
        if(MapOpen||!S->Phase||S->D.Won||(!IsInputKeyDown(EKeys::E)&&!IsInputKeyDown(EKeys::LeftMouseButton))){
            ToolEpoch=INDEX_NONE;
        }else if(Now>=RepeatWork){
            const int32 Key=S->Nearest(GetPawn());
            if(S->D.IsToolTarget(Key)){
                Command(S->D.Epoch,Key,0);
                RepeatWork=Now+(S->D.Id==34?.56:S->D.Id==42?.48:.39);
            }else RepeatWork=Now+.071;
        }
    }
    Reception();
    if((S->D.Id==10||S->D.Id==11||S->D.Id==37)&&!MapOpen&&S->Phase&&!S->D.Won&&GetWorld()->TimeSeconds>=NextMotion){
        NextMotion=GetWorld()->TimeSeconds+.092;
        if(S->D.Id==11){if(IsInputKeyDown(EKeys::W)&&PlayerState&&S->D.Third==PlayerState->GetPlayerId())InputArc(10);}
        else if(S->D.Id==37){
            if(IsInputKeyDown(EKeys::Left)||IsInputKeyDown(EKeys::A))InputArc(8);
            else if(IsInputKeyDown(EKeys::Right)||IsInputKeyDown(EKeys::D))InputArc(9);
            else if(IsInputKeyDown(EKeys::S))InputArc(16);
            else if(IsInputKeyDown(EKeys::W))InputArc(15);
        }else if(IsInputKeyDown(EKeys::Left)||IsInputKeyDown(EKeys::Right))InputArc(IsInputKeyDown(EKeys::Left)?8:9);
    }
}
void AFacilityController::EndPlay(const EEndPlayReason::Type Reason){
    if(Effects){Effects->Close(*this);Effects.Reset();}
    Quiet();Super::EndPlay(Reason);
}
void AFacilityHUD::DrawHUD(){
    Super::DrawHUD();
    auto* C=Cast<AFacilityController>(PlayerOwner);auto* S=GetWorld()->GetGameState<AFacilityState>();
    if(!Canvas||!C||!S||!S->Library||!C->GetPawn()||!C->PlayerState||!S->D.ReadyForView())return;
    const auto& D=S->D;auto& B=S->Bay();
#if WITH_EDITOR && !UE_BUILD_SHIPPING
    if(C->GetViewTarget()&&C->GetViewTarget()->ActorHasTag("QA_Observer"))return;
#endif
    if(C->MapOpen||S->InTown()||(S->Phase&&!C->GetPlayerState<ACoopPlayerState>()->Participates)){DrawTown(S,C);return;}
    bool Film=FParse::Param(FCommandLine::Get(),TEXT("ArcTour"));
    if(Film&&S->Frame>418)return;
    const float K=FMath::Min(Canvas->SizeX/1440.f,Canvas->SizeY/810.f);
    const float Left=(Canvas->SizeX-1440*K)*.5f,Top=(Canvas->SizeY-810*K)*.5f;
    const FLinearColor White(.90f,.95f,1),Mint(.12f,.94f,.82f),Gold(1,.60f,.14f),Ink(.007f,.02f,.034f,.92f);
    auto Rect=[&](float x,float y,float w,float h,FLinearColor T){DrawRect(T,Left+x*K,Top+y*K,w*K,h*K);};
    auto Text=[&](FString T,float x,float y,float Size,FLinearColor Color,float Max=1350){
        float W,H;GetTextSize(T,W,H,GEngine->GetMediumFont(),1);
        float Scale=FMath::Min(Size/FMath::Max(1.f,H),Max/FMath::Max(1.f,W));
        DrawText(T,Color,Left+x*K,Top+y*K,GEngine->GetMediumFont(),K*Scale,false);
    };
    if(Film&&S->Frame<=2){
        for(const auto& A:S->Library->Bays){
            FVector Mid=A.World({A.Size.X*50,0,300});
            float X=(.5f+(Mid.X-16750)/64800)*1440;
            float Y=405+(Mid.Y-12650)/64800*1440;
            Rect(X-14,Y-11,28,22,Ink);
            Text(FString::Printf(TEXT("%02d"),A.Number),X-10,Y-10,19,A.Number<=7?Mint:A.Number>=32?White:Gold,22);
        }
        return;
    }
    if(C->MapOpen){
        Rect(85,35,1270,740,Ink);
        Text(TEXT("Маршруты комплекса"),125,57,40,White);
        for(auto& A:S->Library->Bays){
            int i=A.Number-1;float x=125+(i/16)*404,y=126+(i%16)*35;
            if(A.Number==C->Cursor)Rect(x-8,y-3,395,32,FLinearColor(.02f,.35f,.32f));
            Text(FString::Printf(TEXT("%02d   %s"),A.Number,*A.Title),x,y,24,A.Number==D.Id?Gold:White,370);
        }
        Text(TEXT("Стрелки   Выбор       Enter   Переход группы для хоста       M   Закрыть"),125,711,23,Mint);return;
    }
    Rect(24,22,662,124,Ink);Rect(24,22,6,124,D.Won?Gold:Mint);
    Text(FString::Printf(TEXT("%02d    %s"),D.Id,*B.Title),48,33,34,White,607);
    Text(D.Won?D.Notice:B.Task,49,76,23,Mint,602);
    const auto* Selected=C->GetPlayerState<ACoopPlayerState>();
    if(!Selected)return;
    const FRoomReadout Meter(*S,*Selected);
    FString Info=Meter.Line;
    const double Remaining=FMath::Max(0.,D.Until-S->GetServerWorldTimeSeconds());
    if(D.Until>0&&!D.Expired&&Remaining>0.)Info+=FString::Printf(TEXT("      •     %.1f с"),Remaining);
    Text(Info,49,109,22,White,610);
    if(Meter.Fill>=0.f){
        Rect(30,142,656,4,FLinearColor(.044f,.105f,.142f));
        if(Meter.Fill>0.f)Rect(30,142,656*Meter.Fill,4,D.Won?Gold:Mint);
    }
    Rect(1135,22,282,51,Ink);Text(TEXT("M    Карта города"),1154,34,25,Gold,250);
    if(!S->Phase&&D.Id==1){
        const TCHAR* Coats[]={TEXT("Янтарь"),TEXT("Бирюза"),TEXT("Коралл"),TEXT("Фарфор")};
        const int32 N=S->FleetChoices(S->Earnings);
        Rect(1135,78,282,64,Ink);
        const auto Finish=Coats[FMath::Clamp(S->Showcase,0,3)];
        auto Label=N>1&&C->HasAuthority()?TEXT("Y    Кузов"):TEXT("Кузов");
        Text(FString::Printf(TEXT("%s   •   %s"),Label,Finish),1154,86,22,Mint,247);
        const int32 Need[]={0,100,300,1000};
        Text(N==4?FString::Printf(TEXT("%d жет.     •    4 цвета"),S->Earnings):FString::Printf(TEXT("Новый цвет    %d / %d жет."),S->Earnings,Need[N]),1154,112,19,White,246);
    }
    if(S->Phase&&D.Won){
        Rect(1135,78,282,64,Ink);
        Text(D.Reward?FString::Printf(TEXT("Команде    +%d жет."),D.Reward):TEXT("Повтор пройден"),1154,86,22,D.Reward?Gold:Mint,247);
        Text(FString::Printf(TEXT("Всего    %d жет."),S->Earnings),1154,112,19,White,246);
    }
    if(C->EffectsMuted){
        const float EY=C->Feeds.IsEmpty()?147:201;
        Rect(1135,EY,282,39,Ink);Text(TEXT("N    Включить эффекты"),1154,EY+8,20,White,246);
    }
    if(!D.Notice.IsEmpty()&&!D.Won){Rect(24,152,662,41,Ink);Text(D.Notice,48,159,23,Gold,611);}
    if(!C->PrivateNote.IsEmpty()){Rect(24,198,662,40,Ink);Text(C->PrivateNote,48,205,22,Mint,610);}
    if(!D.Won&&D.Id==13){
        Rect(828,87,589,52,Ink);
        Text(FString::Printf(TEXT("T   Связь %s     K   Звук %s     Z   1    X   2    C   3"),C->Speaking?TEXT("в эфире"):TEXT("удержать"),C->Muted?TEXT("выкл"):TEXT("вкл")),848,102,22,White,550);
    }else if(!D.Won&&D.Id==15){
        Rect(828,87,589,52,Ink);
        Text(FString::Printf(TEXT("T   Порог %s     K   Звук %s     V   Тест света"),C->Speaking?TEXT("активен"):TEXT("удержать"),C->Muted?TEXT("выкл"):TEXT("вкл")),848,102,22,White,547);
    }else if(!D.Won&&D.Id==14){
        Rect(848,87,569,52,Ink);Text(FString::Printf(TEXT("T   Микрофон %s    B   Рация %s    K   Тишина %s    V   Тест"),C->Speaking?TEXT("+"):TEXT("–"),C->RadioOn?TEXT("+"):TEXT("–"),C->Muted?TEXT("+"):TEXT("–")),868,102,22,White,530);
    }
    if(!D.Won&&(D.Id==13||D.Id==14)&&!C->Feeds.IsEmpty()){
        TArray<int32> Keys;
        C->Feeds.GetKeys(Keys);
        Keys.Sort();
        int32 Slot=0;
        for(int32 VoiceId:Keys){
            const FCityVoiceFeed& Feed=C->Feeds.FindChecked(VoiceId);
            const float X=830+Slot++*198;
            const auto Code=Feed.IsTest?Gold:Mint;
            Rect(X,147,191,46,Ink);
            Text(FString::Printf(TEXT("TG %02d    %s %d%%"),Feed.Preset+1,Feed.IsTest?TEXT("Тест"):TEXT("Эфир"),FMath::RoundToInt(Feed.Gain*100)),X+11,155,20,Code,174);
            Rect(X,189,191*Feed.Gain,4,Code);
        }
    }
    FPoint46 Near;int Key=S->Nearest(C->GetPawn(),&Near);
    FString Tip;
    if(S->Phase&&!C->GetPlayerState<ACoopPlayerState>()->Participates)Tip=TEXT("Обзор  •  Вход в команду со следующего лобби");
    else if(!S->Phase){
        const int Booth=WardrobeAt(S,C->GetPawn());
        if(Chartroom::Close(C->GetPawn()->GetActorLocation()))Tip=TEXT("E   Открыть макет     •     Стрелки   Адрес     •     G   Выбрать поездку");
        else if(Booth>=0)Tip=FString::Printf(TEXT("E   Выбрать TG %02d      J   Визор      F   Готовность      Enter   В гараж"),Booth+1);
        else Tip=TEXT("E   У стенда      1–0   Робот      J   Визор      F   Готовность      Enter   В гараж");
    }
    else if(D.Won)Tip=TEXT("Enter   К машине       R   Повторить       Home   Атриум");
    else if(D.Expired)Tip=TEXT("Время вышло      R   Повторить");
    else if(Key>=0&&!Near.Name.IsEmpty())Tip=TEXT("E     ")+Near.Name;
    else if(D.Id==2)Tip=D.Stage?TEXT("Shift   Бег к бирюзовой метке"):TEXT("W   Шагом к первой метке");
    else if(D.Id==3)Tip=TEXT("Пробел   Прыжок за 1–2 метра до барьера");
    else if(D.Id==4)Tip=TEXT("Левый Ctrl   Присед под сводом");
    else if(D.Id==15)Tip=TEXT("Удерживайте T для голоса или V для теста");
    if(Key>=0&&Selected->Participates&&!D.Won&&!D.Expired&&!Near.Name.IsEmpty()){
        const bool Tool=D.IsToolTarget(Key);
        const bool Ongoing=Tool&&C->ToolEpoch==D.Epoch;
        const FLinearColor Colour=Ongoing?Gold:Mint;
        if(Tool)Tip=TEXT("E или ЛКМ    Удерживать    •    ")+Near.Name;
        FVector2D Pt;
        if(C->ProjectWorldLocationToScreen(B.World(Near.P),Pt,true)&&Pt.Y>Top+141*K&&Pt.Y<Top+643*K&&Pt.X>40*K&&Pt.X<Canvas->SizeX-40*K){
            const float CX=(Pt.X-Left)/K,CY=(Pt.Y-Top)/K;
            const float Radius=Ongoing?10+FMath::Abs(3*FMath::Sin(S->GetServerWorldTimeSeconds()*8.)):14.;
            for(float X0:{-1.f,1.f})for(float Y0:{-1.f,1.f}){
                const float XPos=CX+X0*Radius,YPos=CY+Y0*Radius;
                Rect(XPos-(X0>0?8:1),YPos-1,10,3,Ink);
                Rect(XPos-1,YPos-(Y0>0?8:1),3,10,Ink);
                Rect(XPos-(X0>0?7:0),YPos,8,2,Colour);
                Rect(XPos,YPos-(Y0>0?7:0),2,8,Colour);
            }
        }
    }
    if((D.Id==5||D.Id==7)&&D.Stage==1&&Selected->Participates){
        if(S->Carrier==Selected&&D.Third>=0)Tip=TEXT("Дождитесь подтверждения    •    Q   Отмена");
        if(S->Carrier!=Selected&&D.Third!=Selected->GetPlayerId())Tip=TEXT("Ячейка у напарника   •   подойдите для передачи");
    }
    if(D.MailOrDrive()&&Selected->Participates){
        if(S->Carrier==Selected&&D.Third>=0)Tip=TEXT("Передача    •    ждите подтверждения    •    Q отмена");
        if(D.Third==Selected->GetPlayerId())Tip=D.Id==43?TEXT("E    Принять привод"):TEXT("E    Принять посылку");
    }
    if(D.Id==9&&!D.Won&&(D.Owner==C->PlayerState->GetPlayerId()||D.Partner==C->PlayerState->GetPlayerId()))
        Tip=D.Stage==2?TEXT("Идите к опорам вместе   •   Q отпустить"):TEXT("Ручка у вас   •   ждите напарника   •   Q отпустить");
    if(D.Id==10&&!D.Won){
        const int UID=C->PlayerState->GetPlayerId();
        if(D.Owner==UID)Tip=TEXT("Стрелки   •   выровняйте платформу по следующему створу");
        if(D.Partner==UID)Tip=D.Speed?TEXT("E или Q   Тормоз    •    остановитесь за финишем"):TEXT("E   Включить тягу");
        if(D.Third==UID)Tip=TEXT("E или Q   Тормоз");
    }
    if(D.Id==11&&D.Third==C->PlayerState->GetPlayerId()&&!D.Won)Tip=TEXT("W   Тяга    •    Q   Тормоз    •    Напарник продлевает луч");
    if(D.Id==11&&D.Partner==C->PlayerState->GetPlayerId()&&!D.Won){
        if(D.Tool)Tip=TEXT("E   Подпитать луч     •     Q   Выйти на остановке");
        else if(Key!=3&&D.Speed<1.f)Tip=Key==1?TEXT("E   Подпитать здесь     •     Справа от руля есть второй пульт"):TEXT("Справа от руля   •   E у поручня для посадки");
    }
    if(D.Id==14&&D.Stage==2&&!D.Won)Tip=TEXT("K   Отключить звук локально");
    if(D.Id==46&&!D.Won&&D.Owner>=0){
        const int UID=Selected->GetPlayerId();
        if(UID==D.Owner){
            Tip=D.Stage==1?TEXT("Леска натянута   •   Q   Отпустить"):D.Stock+D.Item>6?
                TEXT("Садок переполнится   •   Q   Отпустить призму"):TEXT("Луч держит призму   •   напарник подхватывает сачком   •   Q   Отпустить");
        }else if(D.Stage==1){
            Tip=UID==D.Third?TEXT("Сачок в руках   •   дождитесь свечения"):TEXT("Подойдите к сачку у края причала");
        }else if(Key==1)Tip=D.Stock+D.Item>6?TEXT("Лимит 6 кг   •   E   Вернуть призму в воду"):TEXT("E   Подхватить призму сачком");
    }
    if(D.Id==37&&!D.Won&&(Selected->GetPlayerId()==D.Owner||Selected->GetPlayerId()==D.Partner)){
        const int Slot=int(Selected->GetPlayerId()==D.Partner);
        const int Steering=int8(D.Marks[88+Slot]);
        if(D.Marks[86+Slot]==21)Tip=TEXT("Ваша полоса готова    •    ждём напарника");
        else if(D.Marks[90+Slot])Tip=TEXT("Косилка на паузе    •    Q   Продолжить");
        else if(Steering!=0)Tip=Steering<0?TEXT("Объезд слева    •    Q   Пауза"):TEXT("Объезд справа    •    Q   Пауза");
        else if(D.Marks[92+Slot])Tip=TEXT("Перед клумбой    •    стрелка влево или вправо");
        else if(D.Marks[94+Slot]==2)Tip=TEXT("Тормоз   •   отпустите S для движения");
        else Tip=TEXT("A D   объезд     W   быстрее     S   тормоз     Q   пауза");
    }
    if(D.Id==25&&D.Owner==Selected->GetPlayerId()&&D.Stage&& !D.Won){
        Tip=D.Stage==2||D.Marks[1]?TEXT("Спуск по стремянке"):TEXT("Q   Спуститься и сохранить заряд");
    }
    if(D.Id==17&&D.Owner>=0&&!D.Won){
        if(D.Owner==Selected->GetPlayerId())Tip=TEXT("Q   Вернуться на ноги");
        else if(D.Stage==2)Tip=TEXT("Идёт подзарядка    •    Q   Прервать");
    }
    if(D.Id==18&&D.Partner>=0&&!D.Won){
        if(D.Partner==Selected->GetPlayerId())Tip=TEXT("E   У кольца     V   Мягкий толчок     Q   Отпустить");
        else if(D.Owner==Selected->GetPlayerId())Tip=TEXT("Q   Спуститься на пол");
    }
    if(D.Id==13&&D.Stage==1&&D.Owner==C->PlayerState->GetPlayerId())Tip=TEXT("Передайте код в отсек B   •   Z X C или голосом через T");
    if(C->HasAuthority())for(auto& A:S->Library->Bays)if(A.Number!=D.Id&&(A.Entry-C->GetPawn()->GetActorLocation()).Size2D()<218)Tip=FString::Printf(TEXT("E   Войти   %02d    %s"),A.Number,*A.Title);
    if(Tip.IsEmpty()&&!Film&&S->Phase&&!D.Won){
        double Best=1.e9;FString Target;
        for(auto& Pt:S->Points()){
            if(!Pt.Active||Pt.Name.IsEmpty())continue;
            if((D.Id==5||D.Id==7)&&Pt.Key==5&&D.Third!=Selected->GetPlayerId())continue;
            if(D.Id==24&&Pt.Key%2!=D.Seed%2)continue;
            if(D.Id==27&&Pt.Key<3&&((Pt.Key==2)!=D.Holders.Contains(Selected->GetPlayerId())))continue;
            if(D.Id==29&&Pt.Key<2&&D.Holders.Contains(Selected->GetPlayerId()))continue;
            if(D.Id==28&&D.Stage<2&&((Pt.Key==3)!=D.Holders.Contains(Selected->GetPlayerId())))continue;
            if(D.Id==22&&Pt.Key!=20&&C->PlayerState&&(Pt.Key==3)!=D.Holders.Contains(C->PlayerState->GetPlayerId()))continue;
            if((D.Id==35||D.Id==38)&&C->PlayerState&&Pt.Key<14){
                auto Held=D.Holders.IndexOfByKey(C->PlayerState->GetPlayerId());
                if(Held>=0?Pt.Key!=12+Held%2:Pt.Key>=12)continue;
            }
            if(!D.WorkerTarget(Pt.Key,Selected->GetPlayerId()))continue;
            if(D.Id==45&&D.Stage>0&&((Pt.Key==14)!=(C->GetPawn()->GetActorLocation().Z<218.)))continue;
            if(D.Id==41&&Pt.Key>=6&&D.Holders.IndexOfByKey(Selected->GetPlayerId())!=Pt.Key-2)continue;
            if(D.Id==39&&Pt.Key<11&&((Pt.Key==10)!=D.Holders.Contains(Selected->GetPlayerId())))continue;
            if(D.Id==36&&D.Stock&&Pt.Key==30)continue;
            if(D.Id==32&&D.Stock>=4+4*D.Tool&&Pt.Key!=20)continue;
            if(D.Id==33&&D.Stock>=6&&!D.Tool&&Pt.Key<24)continue;
            if(D.Id==20&&Pt.Key!=D.Stage)continue;
            if(D.Id==19){
                const bool Carrying=D.Holders.Contains(Selected->GetPlayerId());
                if(Carrying){
                    if(Pt.Key<3||Pt.Key==5)continue;
                    Pt.Name=TEXT("Погрузить на борт");
                }else if(D.Stock==6&&D.Score==6){if(Pt.Key!=5)continue;}
                else if(D.Stock+D.Score>=12){
                    if(Pt.Key!=(D.Stock>D.Score?4:3))continue;
                    Pt.Name=TEXT("Снять верхний ящик");
                }else if(Pt.Key>=2)continue;
            }
            if((D.Id==6||D.Id==7)&&((Pt.Key==2&&S->PanelAActive)||(Pt.Key==3&&S->PanelBActive)))continue;
            FVector Delta=B.World(Pt.P)-C->GetPawn()->GetActorLocation();
            if(Delta.Size()<Best){
                Best=Delta.Size();
                double Turn=FRotator::NormalizeAxis(Delta.Rotation().Yaw-C->GetControlRotation().Yaw);
                FString Direction=FMath::Abs(Turn)>115?TEXT("Позади"):FMath::Abs(Turn)<24?TEXT("Впереди"):Turn<0?TEXT("Слева"):TEXT("Справа");
                Target=FString::Printf(TEXT("%s   %.1f м    •    %s"),*Direction,Best/100.,*Pt.Name);
            }
        }
        if(!Target.IsEmpty()){Rect(378,685,684,39,Ink);Text(Target,397,692,22,Mint,647);}
    }
    if(!Tip.IsEmpty()){Rect(350,650,740,56,Ink);Text(Tip,379,661,28,Mint,682);}
    if(S->HoldEnd>0){Rect(350,706,740,8,Ink);Rect(350,706,740*FMath::Clamp(1-(S->HoldEnd-S->GetServerWorldTimeSeconds())*.5,0.,1.),8,Gold);}
    const bool Help=C->IsInputKeyDown(EKeys::LeftAlt);
    if(Help){
        Rect(976,210,441,398,Ink);
        Rect(976,210,5,398,Gold);
        Text(TEXT("Управление"),1000,227,30,White,372);
        const TCHAR* Keys[]={TEXT("WASD"),TEXT("Shift"),TEXT("Ctrl"),TEXT("Пробел"),TEXT("E / Q"),TEXT("N"),TEXT("R"),TEXT("Home"),TEXT("Backspace")};
        const TCHAR* Actions[]={TEXT("Движение"),TEXT("Бег"),TEXT("Присесть"),TEXT("Прыжок"),TEXT("Действие и инструмент"),TEXT("Звуки механизмов"),TEXT("Повторить испытание"),TEXT("Вернуться в атриум"),TEXT("Выйти в меню")};
        for(int J=0;J<9;++J){
            Text(Keys[J],1000,276+35*J,22,Mint,122);
            Text(Actions[J],1142,276+35*J,22,White,254);
        }
    }
    Rect(214,752,1012,39,Ink);
    const FString Legend=S->Phase?TEXT("WASD   Ход      Shift   Бег      E   Действие      Q   Инструмент      R   Сброс      G   В город      Alt   Клавиши"):
        TEXT("WASD   Ход      Shift   Бег      Ctrl   Присед      Пробел   Прыжок      Alt   Клавиши      Backspace   Меню");
    Text(Legend,239,759,22,White,962);
}
