#include "CoopGameplay.h"
#include "CityRig.h"
#include "CityFront.h"
#include "CityVista.h"
#include "Facility.h"

#include "Animation/AnimationAsset.h"
#include "Animation/AnimInstance.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Image.h"
#include "UnrealClient.h"
#include "Components/Button.h"
#include "Components/EditableTextBox.h"
#include "Camera/CameraComponent.h"
#include "Camera/CameraActor.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Modules/ModuleManager.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

#if WITH_EDITOR
#include "EditorConfigSubsystem.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "Misc/Paths.h"
#endif

// Keep this project's editor records and content browser layout with the project.
// The ordinary user profile remains a read-only source of defaults for this layer.
class FTimeGapCityGameModule final : public FDefaultGameModuleImpl
{
public:
    virtual void StartupModule() override
    {
        FDefaultGameModuleImpl::StartupModule();
#if WITH_EDITOR
        if (IsRunningGame()) return;
        const FString Folder = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("CityEditor"));
        if (IFileManager::Get().MakeDirectory(*Folder, true))
        {
            UEditorConfigSubsystem::EarlyAddSearchDirectory(UEditorConfigSubsystem::ESearchDirectoryType::User, Folder);
            if (IConsoleVariable* Records = IConsoleManager::Get().FindConsoleVariable(TEXT("r.Editor.ProjectEditorRecordsFile")))
            {
                const FString File = Folder / TEXT("ProjectEditorRecords.json");
                Records->Set(*File, ECVF_SetByCode);
                UE_LOG(LogTemp, Display, TEXT("CITY_EDITOR_PATH JSON=%s record=%s"), *Folder, *Records->GetString());
            }
        }
#endif
    }
};

IMPLEMENT_PRIMARY_GAME_MODULE(FTimeGapCityGameModule, TimeGapCoop, "TimeGapCoop");

namespace
{
constexpr float WalkSpeed = 300.f;
constexpr float RunSpeed = 550.f;
constexpr float UseDistance = 250.f;
constexpr double HoldSeconds = 2.0;
const FString ProfileSlot = TEXT("TimeGapProfileV1");

bool CanReach(const APlayerController* Controller, const AActor* Target)
{
    return IsValid(Controller) && IsValid(Target) && IsValid(Controller->GetPawn()) &&
        FVector::DistSquared(Controller->GetPawn()->GetActorLocation(), Target->GetActorLocation()) <= FMath::Square(UseDistance);
}
}

void ACoopPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ACoopPlayerState, Ready);
    DOREPLIFETIME(ACoopPlayerState, CityHelmet);
    DOREPLIFETIME(ACoopPlayerState, Preset);
    DOREPLIFETIME_CONDITION(ACoopPlayerState, Merit, COND_OwnerOnly);
    DOREPLIFETIME(ACoopPlayerState, Participates);
}

void ACoopGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ACoopGameState, Phase);
    DOREPLIFETIME(ACoopGameState, Objective);
    DOREPLIFETIME(ACoopGameState, ReadyCount);
    DOREPLIFETIME(ACoopGameState, PlayerCount);
    DOREPLIFETIME(ACoopGameState, ParticipantCount);
    DOREPLIFETIME(ACoopGameState, HoldEnd);
    DOREPLIFETIME(ACoopGameState, PanelAActive);
    DOREPLIFETIME(ACoopGameState, PanelBActive);
    DOREPLIFETIME(ACoopGameState, Carrier);
}

ACoopInteractable::ACoopInteractable()
{
    bReplicates = true;
    ObjectMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ObjectMesh"));
    SetRootComponent(ObjectMesh);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube"));
    if (Cube.Succeeded()) ObjectMesh->SetStaticMesh(Cube.Object);
}

void ACoopInteractable::BeginPlay()
{
    Super::BeginPlay();
    GetWorldTimerManager().SetTimer(AppearanceTimer, this, &ThisClass::RefreshAppearance, .15f, true);
}

void ACoopInteractable::RefreshAppearance()
{
    const auto* State = GetWorld()->GetGameState<ACoopGameState>();
    if (!State || (Kind != 0 && Kind != 5)) return;
    const bool Hidden = State->Objective >= (Kind == 0 ? 1 : 3);
    SetActorHiddenInGame(Hidden);
    SetActorEnableCollision(!Hidden);
}

ACoopCharacter::ACoopCharacter()
{
    // The island is longer than the default relevancy radius. Observers track up to three active robots.
    bAlwaysRelevant = true;
    bUseControllerRotationYaw = false;
    GetCharacterMovement()->bOrientRotationToMovement = true;
    GetCharacterMovement()->RotationRate = FRotator(0, 600, 0);
    GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;
    GetCharacterMovement()->GetNavAgentPropertiesRef().bCanCrouch = true;
    GetCharacterMovement()->SetCrouchedHalfHeight(60.f);
    GetCharacterMovement()->MaxWalkSpeedCrouched = 125.f;
    GetMesh()->SetRelativeLocation(FVector(0,0,-88));
    GetMesh()->SetRelativeRotation(FRotator(0,-90,0));
    GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
    Boom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CoopCameraBoom"));
    Boom->SetupAttachment(GetCapsuleComponent());
    Boom->SetRelativeLocation(FVector(0,0,72));
    Boom->TargetArmLength = 310;
    Boom->bUsePawnControlRotation = true;
    View = CreateDefaultSubobject<UCameraComponent>(TEXT("CoopCamera"));
    View->SetupAttachment(Boom, USpringArmComponent::SocketName);
    CarryCell = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CarryCell"));
    CarryCell->SetupAttachment(GetCapsuleComponent());
    CarryCell->SetRelativeLocation(FVector(38,0,29));
    CarryCell->SetRelativeScale3D(FVector(.16,.16,.26));
    CarryCell->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    CarryCell->SetVisibility(false);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder"));
    if (Cylinder.Succeeded()) CarryCell->SetStaticMesh(Cylinder.Object);
}

void ACoopCharacter::BeginPlay()
{
    Super::BeginPlay();
    GetWorldTimerManager().SetTimer(AppearanceTimer, this, &ThisClass::RefreshAppearance, .04f, true);
}

void ACoopCharacter::SetInVehicle(bool Riding)
{
    auto* Movement = GetCharacterMovement();
    if (Riding) {
        SetBase(static_cast<FMovementBaseInterfaceData*>(nullptr));
        Movement->StopMovementImmediately();
        Movement->DisableMovement();
        UnCrouch();
    } else {
        if(GetAttachParentActor())DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
        Movement->SetMovementMode(MOVE_Walking);
    }
    SetActorEnableCollision(!Riding);
    SetActorHiddenInGame(Riding);
}

void ACoopCharacter::ApplySprint(bool Sprint)
{
    GetCharacterMovement()->MaxWalkSpeed = Sprint ? RunSpeed : WalkSpeed;
}

void ACoopCharacter::RefreshAppearance()
{
    const auto* Player = GetPlayerState<ACoopPlayerState>();
    const auto* State = GetWorld()->GetGameState<ACoopGameState>();
    const auto* Instance = GetGameInstance<UCoopGameInstance>();
    if (!Player || !Instance || !Instance->Appearances.IsValidIndex(Player->Preset)) return;
    if (State) UpdateSpectating(State->Phase != 0 && !Player->Participates);
    const FCoopAppearance& Definition = Instance->Appearances[Player->Preset];
    if (Player->Preset != LastPreset)
    {
        GetMesh()->SetSkeletalMeshAsset(Definition.Mesh);
        if (Definition.MotionGraph) GetMesh()->SetAnimInstanceClass(Definition.MotionGraph);
        if(State && State->IsA<AFacilityState>())UCityRig::Fit(GetMesh(),Player->Preset);
        LastPreset = Player->Preset;
        LastGait = INDEX_NONE;
    }
    if (Definition.MotionGraph)
        RefreshMotion(State ? State->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds());
    const double Speed = GetVelocity().Size2D();
    const int32 Gait = Speed > 330 ? 2 : Speed > 8 ? 1 : 0;
    if (!Definition.MotionGraph && Gait != LastGait)
    {
        UAnimationAsset* Clip = Gait == 2 ? Definition.Run.Get() : Gait == 1 ? Definition.Walk.Get() : Definition.Idle.Get();
        if (Clip) GetMesh()->PlayAnimation(Clip, true);
        LastGait = Gait;
    }
    CarryCell->SetVisibility(State && !State->IsA<AFacilityState>() && State->Carrier == Player);
}

void ACoopCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ACoopCharacter, GestureState);
    DOREPLIFETIME(ACoopCharacter, GestureEnd);
    DOREPLIFETIME(ACoopCharacter, Rest);
}

void ACoopCharacter::ShowInteraction(ECoopMotion Motion, double EndTime)
{
    GestureState = static_cast<int32>(Motion);
    GestureEnd = EndTime;
    ForceNetUpdate();
}

void ACoopCharacter::RefreshMotion(double Now)
{
    const bool Falling = GetCharacterMovement()->IsFalling();
    if (bWasFalling && !Falling) LandEnd = Now + .34;
    bWasFalling = Falling;

    const FVector Velocity = GetVelocity();
    const double Speed = Velocity.Size2D();
    ECoopMotion Motion = ECoopMotion::Idle;
    if (Falling)
        Motion = Velocity.Z > 80 ? ECoopMotion::JumpStart : ECoopMotion::InAir;
    else if (Now < LandEnd && Speed < 180)
        Motion = ECoopMotion::Land;
    else if (GestureState > 0 && Now < GestureEnd && Speed < 80)
        Motion = static_cast<ECoopMotion>(GestureState);
    else if (bIsCrouched)
        Motion = Speed > 8 ? ECoopMotion::CrouchWalk : ECoopMotion::CrouchIdle;
    else if (Speed > 8)
        Motion = Speed > 330 ? ECoopMotion::Run : ECoopMotion::Walk;
    MotionState = static_cast<int32>(Motion);
    GetMesh()->GlobalAnimRateScale = 1.f; // No clip-specific stride data.
    if (const auto* City=GetWorld()->GetGameState<AFacilityState>()) {
        const float Seconds=GetWorld()->GetDeltaSeconds();
        const auto& Challenge=City->D;
        const int Me=GetPlayerState()?GetPlayerState()->GetPlayerId():-3;
        if(City->PortRole(Me)>=0){
            MotionState=static_cast<int32>(ECoopMotion::PanelHold);
            SetActorRotation(FRotator(0.,FPortLift::Heading+90.,0.));
        }
        const bool Terminal=(Challenge.Id==6||Challenge.Id==7)&&City->Library&&(Me==Challenge.Owner||Me==Challenge.Partner);
        const bool Sharing=(((Challenge.Id==5||Challenge.Id==7)&&Challenge.Stage==1)||Challenge.MailOrDrive())&&Challenge.Third>=0&&City->Carrier;
        if((Terminal||Sharing)&&Speed<22.){
            FVector Aim=FVector::ZeroVector;
            if(Terminal)Aim=City->Bay().World(City->Station(Me==Challenge.Owner?2:3))-GetActorLocation();
            else if(Sharing){
                int Other=Me==Challenge.Third?City->Carrier->GetPlayerId():City->Carrier.Get()==GetPlayerState()?Challenge.Third:-1;
                for(APlayerState* Peer:City->PlayerArray)if(Peer&&Peer->GetPlayerId()==Other&&Peer->GetPawn())Aim=Peer->GetPawn()->GetActorLocation()-GetActorLocation();
            }
            if(Aim.Size2D()>9.)SetActorRotation(FMath::RInterpTo(GetActorRotation(),FRotator(0,Aim.Rotation().Yaw-(Terminal?20.:0.),0),Seconds,16.));
        }
        if(Challenge.Id==17&&Challenge.Stage==2&&Challenge.Partner==Me&&Speed<21.){
            FVector Focus=City->Bay().World(Challenge.Rig)-GetActorLocation();
            SetActorRotation(FMath::RInterpTo(GetActorRotation(),FRotator(0,Focus.Rotation().Yaw,0),Seconds,16.));
        }
        const bool TeamDeck=Challenge.Id==10&&(Me==Challenge.Owner||Me==Challenge.Partner||Me==Challenge.Third);
        const bool Tug=Challenge.Id==11&&Me==Challenge.Third;
        const bool Riding=(TeamDeck||Tug)&&!Challenge.Won;
        const bool Pier=Challenge.Id==46&&City->Phase&&City->Library&&City->Bay().Local(GetActorLocation()).X>685.;
        const bool Terrace=City->InTown()&&City->Vista&&FVector::DistSquared2D(GetActorLocation(),ACityVista::Centre())<FMath::Square(2330.)&&GetActorLocation().Z>10480.;
        const bool Cabin=City->InTown()&&City->Vista&&FVector::DistSquared2D(GetActorLocation(),ACityVista::Origin())<FMath::Square(324.)&&
            FMath::Abs(GetActorLocation().Z-City->Vista->CabinZ()-91.)<169.;
        const bool Relax=AtBench()&&City->InTown();
        const float Reach=Relax?310.f:Cabin?132.f:Terrace?197.f:Riding?546.f:Pier?408.f:bIsCrouched?237.f:355.f;
        const double Offset=Relax?0.:Terminal?106.:Sharing||(Challenge.Tool>0&&Challenge.Stage==1&&Challenge.Next+.41>Now&&(Challenge.Id==5||Challenge.Id==7))?91.:Cabin?51.:Terrace?56.:Pier?-73.:Challenge.Won?0.:TeamDeck?(Me==Challenge.Owner?118.:Me==Challenge.Third?-118.:36.):Tug?-44.:0.;
        const double Elevation=Relax?-3.:Cabin?74.:Terrace?92.:Riding?123.:bIsCrouched?20.:Pier?114.:89.;
        Boom->TargetArmLength=FMath::FInterpTo(Boom->TargetArmLength,Reach,Seconds,10.f);
        Boom->SetRelativeLocation(FMath::VInterpTo(Boom->GetRelativeLocation(),FVector(0,0,Elevation),Seconds,14.f));
        Boom->SocketOffset=FMath::VInterpTo(Boom->SocketOffset,bIsCrouched?FVector(0,67,-16):FVector(0,Offset,0),Seconds,15.f);
    }
}

void ACoopCharacter::UpdateSpectating(bool Spectating)
{
    if (bSpectating == Spectating && (!Spectating || (IsHidden() && !GetActorEnableCollision()))) return;
    bSpectating = Spectating;
    SetActorHiddenInGame(Spectating);
    SetActorEnableCollision(!Spectating);
    if (Spectating)
    {
        GetCharacterMovement()->DisableMovement();
    }
    else
    {
        GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    }
}

void ACoopPlayerController::BeginPlay()
{
    Super::BeginPlay();
    if (!IsLocalController()) return;
    auto* Instance = GetGameInstance<UCoopGameInstance>();
    if (!Instance) return;
    const bool Menu = UGameplayStatics::GetCurrentLevelName(this) == TEXT("L_CoopMenu");
    auto* WidgetClass = (Menu ? Instance->MenuWidget : Instance->HudWidget).LoadSynchronous();
    if (WidgetClass && !IsA<AFacilityController>())
    {
        Screen = CreateWidget<UUserWidget>(this, WidgetClass);
        if (Screen){
            if(Menu)CityFront::Install(Screen);
            Screen->AddToViewport();
        }
    }
    SetCursorMode(!IsA<AFacilityController>());
#if !UE_BUILD_SHIPPING
    if(Menu&&Screen&&FParse::Param(FCommandLine::Get(),TEXT("CitySuite"))&&
       (FParse::Param(FCommandLine::Get(),TEXT("CityMenuHost"))||FParse::Param(FCommandLine::Get(),TEXT("CityMenuGuest")))){
        // Exercise the project's menu buttons. The QA guest accepts only the paired local session.
        auto Timer=MakeShared<FTimerHandle>();
        auto Phase=MakeShared<int32>(0);
        const bool Hosting=FParse::Param(FCommandLine::Get(),TEXT("CityMenuHost"));
        const double Began=FPlatformTime::Seconds();
        GetWorldTimerManager().SetTimer(*Timer,FTimerDelegate::CreateWeakLambda(this,[this,Timer,Phase,Hosting,Began](){
            auto* Instance=GetGameInstance<UCoopGameInstance>();
            if(!Instance||!Screen)return;
            auto Touch=[this](FName Key){
                auto* Button=Cast<UButton>(Screen->GetWidgetFromName(Key));
                if(!Button||!Button->GetIsEnabled())return false;
                UE_LOG(LogTemp,Display,TEXT("CITY_MENU_BUTTON %s"),*Key.ToString());
                Button->OnClicked.Broadcast();
                return true;
            };
            const double Elapsed=FPlatformTime::Seconds()-Began;
            if(!*Phase&&Elapsed>1.35){
                int Port=0;
                if(!Hosting&&FParse::Value(FCommandLine::Get(),TEXT("CityLoopback="),Port)&&Port>=17849&&Port<=17859){
                    if(auto* Address=Cast<UEditableTextBox>(Screen->GetWidgetFromName("Address"))){
                        Address->SetText(FText::FromString(FString::Printf(TEXT("127.0.0.1:%d"),Port)));
                        if(Touch(TEXT("Connect"))){
                            UE_LOG(LogTemp,Display,TEXT("CITY_DIRECT_FIELD port=%d clicked=1"),Port);
                            *Phase=2;
                        }
                    }
                }else if(Touch(Hosting?TEXT("Host"):TEXT("Find")))*Phase=1;
            }else if(!Hosting&&*Phase==1&&Instance->ConnectionPhase==2){
                if(Touch(TEXT("Join")))*Phase=2;
            }
            if(Elapsed>35.){
                UE_LOG(LogTemp,Error,TEXT("CITY_MENU_TIMEOUT host=%d clicked=%d phase=%d"),Hosting,*Phase,Instance->ConnectionPhase);
                GetWorldTimerManager().ClearTimer(*Timer);FPlatformMisc::RequestExit(false);
            }
        }),.25f,true);
    }
    if(Menu&&Screen&&FParse::Param(FCommandLine::Get(),TEXT("ArcMenu"))){
        FTimerHandle Review,MenuTimer;
        GetWorldTimerManager().SetTimer(Review,FTimerDelegate::CreateWeakLambda(this,[this](){
            if(!Screen||!Screen->WidgetTree)return;
            Screen->WidgetTree->ForEachWidget([](UWidget* W){
                const FVector2D P=W->GetCachedGeometry().GetAbsolutePosition(),Box=W->GetCachedGeometry().GetLocalSize();
                UImage* Photo=Cast<UImage>(W);
                FString Art=Photo?GetNameSafe(Photo->GetBrush().GetResourceObject()):FString();
                UE_LOG(LogTemp,Display,TEXT("CITY_FRONT widget=%s cls=%s pos=%.0fx%.0f size=%.0fx%.0f asset=%s"),*W->GetName(),*W->GetClass()->GetName(),P.X,P.Y,Box.X,Box.Y,*Art);
            });
            FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()/TEXT("Proof/Views/CityFrontDoor.png")),true,false);
        }),1.65f,false);
        GetWorldTimerManager().SetTimer(MenuTimer,FTimerDelegate::CreateWeakLambda(this,[this](){
            if(auto* Button=Cast<UButton>(Screen->GetWidgetFromName(TEXT("Host")))){
                UE_LOG(LogTemp,Display,TEXT("ARC_MENU_HOST_CLICK"));
                Button->OnClicked.Broadcast();
            }else {UE_LOG(LogTemp,Error,TEXT("ARC_MISSING_HOST")); FPlatformMisc::RequestExit(false);}
        }),3.f,false);
    }
#endif
    if (!Menu)
    {
        GetWorldTimerManager().SetTimer(ProfileTimer, this, &ThisClass::RestoreProfile, .15f, true);
        GetWorldTimerManager().SetTimer(SpectatorViewTimer, this, &ThisClass::RefreshSpectatorView, .15f, true);
    }
}

void ACoopPlayerController::RefreshSpectatorView()
{
    const auto* State = GetWorld()->GetGameState<ACoopGameState>();
    const auto* CoopState = GetPlayerState<ACoopPlayerState>();
    if (!State || !CoopState || !GetPawn()) return;
    if (State->Phase != 0 && !CoopState->Participates)
    {
        if (!GetViewTarget() || !GetViewTarget()->IsA<ACameraActor>())
        {
            if (AActor* Overview = UGameplayStatics::GetActorOfClass(this, ACameraActor::StaticClass()))
            {
                SetViewTargetWithBlend(Overview);
                bWatchingRound = true;
            }
        }
    }
    else if (bWatchingRound)
    {
        SetViewTargetWithBlend(GetPawn());
        bWatchingRound = false;
    }
}

void ACoopPlayerController::RestoreProfile()
{
    if (!PlayerState || !GetWorld()->GetGameState<ACoopGameState>()) return;
    GetWorldTimerManager().ClearTimer(ProfileTimer);
    if (FParse::Param(FCommandLine::Get(),TEXT("ArcPair"))||FParse::Param(FCommandLine::Get(),TEXT("ArcTour"))||FParse::Param(FCommandLine::Get(),TEXT("ArcCheck"))||FParse::Param(FCommandLine::Get(),TEXT("CitySuite"))||FParse::Param(FCommandLine::Get(),TEXT("CityWalk"))||FParse::Param(FCommandLine::Get(),TEXT("CityTour"))) return;
    if (!UGameplayStatics::DoesSaveGameExist(ProfileSlot, 0)) return;
    const auto* Profile = Cast<UCoopProfile>(UGameplayStatics::LoadGameFromSlot(ProfileSlot, 0));
    if (Profile && Profile->Version == 1) ServerChoose(Profile->LastPreset);
}

void ACoopPlayerController::SetupInputComponent()
{
    Super::SetupInputComponent();
    InputComponent->BindAxis(TEXT("CoopForward"), this, &ThisClass::MoveForward);
    InputComponent->BindAxis(TEXT("CoopRight"), this, &ThisClass::MoveRight);
    InputComponent->BindAxis(TEXT("CoopYaw"), this, &APlayerController::AddYawInput);
    InputComponent->BindAxis(TEXT("CoopPitch"), this, &APlayerController::AddPitchInput);
    InputComponent->BindKey(EKeys::E, IE_Pressed, this, &ThisClass::UsePressed);
    InputComponent->BindKey(EKeys::E, IE_Released, this, &ThisClass::ServerRelease);
    InputComponent->BindKey(EKeys::F, IE_Pressed, this, &ThisClass::ToggleReady);
    {
        FInputKeyBinding StartKey(FInputChord(EKeys::Enter),IE_Pressed);
        StartKey.KeyDelegate.GetDelegateForManualSet().BindLambda([this](){
            if(auto* C=Cast<AFacilityController>(this);C&&C->MapOpen&&C->OrdersOpen){C->PostAccept();return;}
            ServerStart();
        });
        InputComponent->KeyBindings.Add(MoveTemp(StartKey));
    }
    InputComponent->BindKey(EKeys::R, IE_Pressed, this, &ThisClass::ServerReset);
    InputComponent->BindKey(EKeys::Tab, IE_Pressed, this, &ThisClass::ToggleCursor);
    InputComponent->BindKey(EKeys::LeftShift, IE_Pressed, this, &ThisClass::SprintPressed);
    InputComponent->BindKey(EKeys::LeftShift, IE_Released, this, &ThisClass::SprintReleased);
    InputComponent->BindKey(EKeys::SpaceBar, IE_Pressed, this, &ThisClass::JumpPressed);
    InputComponent->BindKey(EKeys::SpaceBar, IE_Released, this, &ThisClass::JumpReleased);
    InputComponent->BindKey(EKeys::LeftControl, IE_Pressed, this, &ThisClass::CrouchPressed);
    InputComponent->BindKey(EKeys::LeftControl, IE_Released, this, &ThisClass::CrouchReleased);
    const FKey Numbers[] = {EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six,EKeys::Seven,EKeys::Eight,EKeys::Nine,EKeys::Zero};
    for (int32 Index=0; Index<UE_ARRAY_COUNT(Numbers); ++Index)
    {
        FInputKeyBinding Binding(FInputChord(Numbers[Index]), IE_Pressed);
        Binding.KeyDelegate.GetDelegateForManualSet().BindLambda([this, Index] { LocalChoose(Index); });
        InputComponent->KeyBindings.Add(MoveTemp(Binding));
    }
}

void ACoopPlayerController::SetCursorMode(bool Visible)
{
    bShowMouseCursor = Visible;
    if (Visible)
    {
        FInputModeGameAndUI Mode;
        Mode.SetHideCursorDuringCapture(false);
        SetInputMode(Mode);
    }
    else SetInputMode(FInputModeGameOnly());
}

void ACoopPlayerController::ToggleCursor() { SetCursorMode(!bShowMouseCursor); }
void ACoopPlayerController::MoveForward(float Amount) { MoveAlong(EAxis::X, Amount); }
void ACoopPlayerController::MoveRight(float Amount) { MoveAlong(EAxis::Y, Amount); }
static bool AtFreightControls(const ACoopPlayerController* C){
    const auto* S=C->GetWorld()->GetGameState<AFacilityState>();
    const auto* PS=C->GetPlayerState<ACoopPlayerState>();
    return PS&&S&&S->PortRole(PS->GetPlayerId())>=0;
}
void ACoopPlayerController::MoveAlong(EAxis::Type Axis, float Amount) const
{
    if(Amount==0.||AtFreightControls(this))return;
    if (APawn* ControlledPawn = GetPawn()) ControlledPawn->AddMovementInput(FRotationMatrix(FRotator(0,GetControlRotation().Yaw,0)).GetUnitAxis(Axis), Amount);
}
void ACoopPlayerController::JumpPressed() { if(AtFreightControls(this))return; if (ACharacter* ControlledCharacter = GetCharacter()) ControlledCharacter->Jump(); }
void ACoopPlayerController::JumpReleased() { if (ACharacter* ControlledCharacter = GetCharacter()) ControlledCharacter->StopJumping(); }
void ACoopPlayerController::CrouchPressed() { if(AtFreightControls(this))return; if (ACharacter* ControlledCharacter = GetCharacter()) ControlledCharacter->Crouch(); }
void ACoopPlayerController::CrouchReleased() { if (ACharacter* ControlledCharacter = GetCharacter()) ControlledCharacter->UnCrouch(); }
void ACoopPlayerController::SprintPressed() { if (auto* ControlledCharacter = Cast<ACoopCharacter>(GetPawn())) ControlledCharacter->ApplySprint(true); ServerSprint(true); }
void ACoopPlayerController::SprintReleased() { if (auto* ControlledCharacter = Cast<ACoopCharacter>(GetPawn())) ControlledCharacter->ApplySprint(false); ServerSprint(false); }
void ACoopPlayerController::ServerSprint_Implementation(bool NewSprint) { if (auto* ControlledCharacter = Cast<ACoopCharacter>(GetPawn())) ControlledCharacter->ApplySprint(NewSprint); }

void ACoopPlayerController::ToggleReady()
{
    if (const auto* Person = GetPlayerState<ACoopPlayerState>()) {
        if (auto* City = Cast<AFacilityController>(this)) {
            if (const auto* S = GetWorld()->GetGameState<AFacilityState>(); S && S->Phase) {
                if (!Person->Participates && S->InTown() && !City->MapOpen) City->StreetAction(16);
                return;
            }
        }
        ServerReady(!Person->Ready);
    }
}

void ACoopPlayerController::UsePressed()
{
    if (auto* C=Cast<AFacilityController>(this)) { C->InputArc(0); return; }
    FVector Origin;
    FRotator Rotation;
    GetPlayerViewPoint(Origin, Rotation);
    FHitResult Hit;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(CoopUse), false, GetPawn());
    if (GetWorld()->LineTraceSingleByChannel(Hit, Origin, Origin+Rotation.Vector()*900, ECC_Visibility, Query)) ServerUse(Hit.GetActor());
}

void ACoopPlayerController::LocalChoose(int32 NewPreset)
{
    if(auto* C=Cast<AFacilityController>(this);C&&C->MapOpen&&C->OrdersOpen&&NewPreset>=0&&NewPreset<10){
        C->PostType((NewPreset+1)%10);return;
    }
    const auto* State = GetWorld()->GetGameState<ACoopGameState>();
    const auto* PS=GetPlayerState<ACoopPlayerState>();
    if (!State || !PS || (State->Phase!=0 && (!State->IsA<AFacilityState>()||PS->Participates)) || NewPreset<0 || NewPreset>=10) return;
    ServerChoose(NewPreset);
}

void ACoopPlayerController::StoreAppearance_Implementation(int32 NewPreset)
{
    if (GetWorld()->WorldType==EWorldType::PIE||FParse::Param(FCommandLine::Get(),TEXT("ArcPair"))||FParse::Param(FCommandLine::Get(),TEXT("CityRide"))||FParse::Param(FCommandLine::Get(),TEXT("CitySuite"))||FParse::Param(FCommandLine::Get(),TEXT("CityWalk"))||FParse::Param(FCommandLine::Get(),TEXT("CityTour"))) return;
    auto* Profile = CastChecked<UCoopProfile>(UGameplayStatics::CreateSaveGameObject(UCoopProfile::StaticClass()));
    Profile->LastPreset = NewPreset;
    UGameplayStatics::SaveGameToSlot(Profile, ProfileSlot, 0);
}

void ACoopPlayerController::ServerReady_Implementation(bool NewReady)
{
    const auto* State = GetWorld()->GetGameState<ACoopGameState>();
    if (auto* CoopState = GetPlayerState<ACoopPlayerState>(); CoopState && State && State->Phase == 0) {CoopState->Ready=NewReady;CoopState->ForceNetUpdate();}
}

void ACoopPlayerController::ServerChoose_Implementation(int32 NewPreset)
{
    const auto* State = GetWorld()->GetGameState<ACoopGameState>();
    if (auto* CoopState = GetPlayerState<ACoopPlayerState>(); CoopState && State && (State->Phase==0 || (State->IsA<AFacilityState>()&&!CoopState->Participates)) && NewPreset >= 0 && NewPreset < 10) {
        if(CoopState->Preset!=NewPreset){
            CoopState->Preset=NewPreset;
            CoopState->ForceNetUpdate();
            StoreAppearance(NewPreset);
        }
    }
}

void ACoopPlayerController::ServerStart_Implementation() { if (auto* Mode=GetWorld()->GetAuthGameMode<AFacilityMode>()) {Mode->StartArc(this);return;} if (auto* Mode=GetWorld()->GetAuthGameMode<ACoopGameMode>()) Mode->RequestStart(this); }
void ACoopPlayerController::ServerReset_Implementation() { if(auto* S=GetWorld()->GetGameState<AFacilityState>()){if(IsLocalController()){S->ResetBay(S->D.Id);if(S->D.Id==1)S->StationCars();}return;} if (auto* Mode=GetWorld()->GetAuthGameMode<ACoopGameMode>()) Mode->RequestReset(this); }
void ACoopPlayerController::ServerUse_Implementation(AActor* Target) { if (auto* Mode=GetWorld()->GetAuthGameMode<ACoopGameMode>()) Mode->ApplyUse(this,Target); }
void ACoopPlayerController::ServerRelease_Implementation() { if(auto* S=GetWorld()->GetGameState<AFacilityState>()){S->Act(Cast<AFacilityController>(this),-1,1);return;} if (auto* Mode=GetWorld()->GetAuthGameMode<ACoopGameMode>()) Mode->ReleaseUse(this); }

ACoopGameMode::ACoopGameMode()
{
    GameStateClass = ACoopGameState::StaticClass();
    PlayerStateClass = ACoopPlayerState::StaticClass();
    PlayerControllerClass = ACoopPlayerController::StaticClass();
    DefaultPawnClass = ACoopCharacter::StaticClass();
}

void ACoopGameMode::BeginPlay()
{
    Super::BeginPlay();
    GetWorldTimerManager().SetTimer(RoundTimer,this,&ThisClass::UpdateRound,.1f,true);
}

void ACoopGameMode::ClearMission(ACoopGameState& State)
{
    for (auto& Hold : Panels) ClearPanel(Hold);
    State.Carrier = nullptr;
    State.Objective = 0;
    State.HoldEnd = 0;
    State.PanelAActive = State.PanelBActive = false;
}

void ACoopGameMode::RequestStart(APlayerController* Requester)
{
    auto* State = GetGameState<ACoopGameState>();
    if (!State || State->Phase!=0 || !Requester || !Requester->IsLocalController()) return;
    UpdateRound();
    if (State->PlayerCount==0 || State->ReadyCount!=State->PlayerCount) return;
    ClearMission(*State);
    for (APlayerState* Member : State->PlayerArray)
        if (auto* Player=Cast<ACoopPlayerState>(Member)) Player->Participates=true;
    State->Phase=1;
}

void ACoopGameMode::RequestReset(APlayerController* Requester)
{
    auto* State=GetGameState<ACoopGameState>();
    if (!State || State->Phase!=2 || !Requester || !Requester->IsLocalController()) return;
    State->Phase=0;
    ClearMission(*State);
    for (FConstPlayerControllerIterator It=GetWorld()->GetPlayerControllerIterator(); It; ++It)
    {
        APlayerController* Controller=It->Get();
        if (!Controller) continue;
        if (auto* Player=Controller->GetPlayerState<ACoopPlayerState>())
        {
            Player->Ready=false;
            Player->Participates=false;
        }
        if (APawn* Pawn=Controller->GetPawn()) Pawn->Destroy();
        RestartPlayer(Controller);
    }
}

void ACoopGameMode::ApplyUse(APlayerController* Requester, AActor* Target)
{
    auto* State=GetGameState<ACoopGameState>();
    auto* Player=Requester ? Requester->GetPlayerState<ACoopPlayerState>() : nullptr;
    auto* Object=Cast<ACoopInteractable>(Target);
    if (!State || State->Phase!=1 || !Player || !Player->Participates || !Object ||
        !CanReach(Requester,Object) || !Requester->LineOfSightTo(Object)) return;
    const double Now = State->GetServerWorldTimeSeconds();
    ECoopMotion Gesture = ECoopMotion::Idle;
    double Duration = 0;
    switch (Object->Kind)
    {
        case 0:
            if (State->Objective == 0)
            {
                State->Carrier = Player;
                State->Objective = 1;
                Gesture = ECoopMotion::Pickup;
                Duration = .74;
            }
            break;
        case 1:
            if (State->Objective == 1 && State->Carrier == Player)
            {
                State->Carrier = nullptr;
                State->Objective = 2;
                Gesture = ECoopMotion::Deposit;
                Duration = .60;
            }
            break;
        case 2:
        case 3:
        {
            const int32 Slot = Object->Kind - 2;
            if (State->Objective == 2 && !Panels[Slot].User.IsValid() && Panels[1 - Slot].User.Get() != Requester)
            {
                Panels[Slot] = { Requester, Object };
                Gesture = ECoopMotion::PanelHold;
                Duration = .30;
            }
            break;
        }
        case 4:
            if (State->Objective == 3)
            {
                State->Objective = 4;
                State->Phase = 2;
                Gesture = ECoopMotion::Exit;
                Duration = .50;
            }
            break;
        default:
            break;
    }
    if (Gesture != ECoopMotion::Idle)
        if (auto* Robot = Cast<ACoopCharacter>(Requester->GetPawn()))
            Robot->ShowInteraction(Gesture, Now + Duration);
}

void ACoopGameMode::ClearPanel(FPanelHold& Hold)
{
    if (const APlayerController* Controller = Hold.User.Get())
        if (auto* Robot = Cast<ACoopCharacter>(Controller->GetPawn()))
            Robot->ShowInteraction(ECoopMotion::Idle, 0);
    Hold = {};
}

void ACoopGameMode::ReleaseUse(APlayerController* Requester)
{
    auto* State=GetGameState<ACoopGameState>();
    for (auto& Hold : Panels)
        if (Hold.User.Get()==Requester)
        {
            ClearPanel(Hold);
            if (State) State->HoldEnd=0;
        }
}

void ACoopGameMode::Logout(AController* Exiting)
{
    auto* State=GetGameState<ACoopGameState>();
    if (auto* Player=Cast<APlayerController>(Exiting))
    {
        ReleaseUse(Player);
        if (State && State->Carrier && State->Carrier==Player->PlayerState)
        {
            State->Carrier=nullptr;
            State->Objective=0;
        }
    }
    Super::Logout(Exiting);
}

void ACoopGameMode::UpdateRound()
{
    auto* State=GetGameState<ACoopGameState>();
    if (!State) return;
    int32 Total=0, Ready=0, Participants=0;
    for (FConstPlayerControllerIterator It=GetWorld()->GetPlayerControllerIterator(); It; ++It)
    {
        auto* Controller=It->Get();
        const auto* Player=Controller ? Controller->GetPlayerState<ACoopPlayerState>() : nullptr;
        if (!Player) continue;
        ++Total;
        Ready+=Player->Ready;
        Participants+=Player->Participates;
    }
    State->PlayerCount=Total;
    State->ReadyCount=Ready;
    State->ParticipantCount=Participants;
    if (State->Phase!=1) return;
    if (Participants==0) { ClearMission(*State); State->Phase=0; return; }
    if (State->Objective!=2) return;
    if (Participants!=LastParticipantCount) { State->HoldEnd=0; LastParticipantCount=Participants; }
    const double Now = State->GetServerWorldTimeSeconds();
    int32 Held = 0;
    for (auto& Hold : Panels)
    {
        if (CanReach(Hold.User.Get(), Hold.Panel.Get()) && Hold.User->LineOfSightTo(Hold.Panel.Get()))
        {
            ++Held;
            if (auto* Robot = Cast<ACoopCharacter>(Hold.User->GetPawn()))
                Robot->ShowInteraction(ECoopMotion::PanelHold, Now + .30);
        }
        else ClearPanel(Hold);
    }
    State->PanelAActive = Panels[0].User.IsValid();
    State->PanelBActive = Panels[1].User.IsValid();
    if (Held<FMath::Min(Participants,2)) { State->HoldEnd=0; return; }
    if (State->HoldEnd<=0) State->HoldEnd=Now+HoldSeconds;
    else if (Now >= State->HoldEnd)
    {
        State->Objective = 3;
        State->HoldEnd = 0;
        for (auto& Hold : Panels) ClearPanel(Hold);
        State->PanelAActive = State->PanelBActive = false;
    }
}
