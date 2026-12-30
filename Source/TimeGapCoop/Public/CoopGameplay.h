#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "GameFramework/Character.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/SaveGame.h"
#include "CoopGameplay.generated.h"

class UAnimationAsset;
class UAnimInstance;
class UCameraComponent;
class USkeletalMesh;
class USpringArmComponent;
class UStaticMeshComponent;
class UUserWidget;
class ACoopInteractable;
class IOnlineSession;
class FOnlineSessionSearch;

USTRUCT(BlueprintType)
struct FCoopAppearance
{
    GENERATED_BODY()

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Appearance") TObjectPtr<USkeletalMesh> Mesh;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Appearance") TObjectPtr<UAnimationAsset> Idle;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Appearance") TObjectPtr<UAnimationAsset> Walk;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Appearance") TObjectPtr<UAnimationAsset> Run;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Appearance") TSubclassOf<UAnimInstance> MotionGraph;
};

UCLASS(Blueprintable)
class TIMEGAPCOOP_API UCoopGameInstance : public UGameInstance
{
    GENERATED_BODY()

public:
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Coop") TArray<FCoopAppearance> Appearances;
    UPROPERTY(EditDefaultsOnly, Category="Coop") TSoftClassPtr<UUserWidget> MenuWidget;
    UPROPERTY(EditDefaultsOnly, Category="Coop") TSoftClassPtr<UUserWidget> HudWidget;

    virtual void Init() override;
    virtual void Shutdown() override;
    void UpdateLocalListing(int32 Occupied);
    UFUNCTION(BlueprintCallable, Category="Coop|Session") void HostLan();
    UFUNCTION(BlueprintCallable, Category="Coop|Session") void JoinLan();
    UFUNCTION(BlueprintCallable, Category="Coop|Session") void JoinFoundLan();
    UFUNCTION(BlueprintCallable, Category="Coop|Session") void CancelConnection();
    UPROPERTY(BlueprintReadOnly, Transient, Category="Coop|Session") int32 ConnectionPhase = 0;
    UPROPERTY(BlueprintReadOnly, Transient, Category="Coop|Session") FText FoundSession;
    UFUNCTION(BlueprintCallable, Category="Coop|Session") void ConnectAddress(const FText& Input);
    UFUNCTION(BlueprintCallable, Category="Coop|Session") void LeaveSession();
    UPROPERTY(BlueprintReadOnly, Transient, Category="Coop|Session") FText ConnectionStatus;

private:
    TSharedPtr<IOnlineSession, ESPMode::ThreadSafe> Sessions() const;
    void ClearSessionCallbacks();
    TSharedPtr<FOnlineSessionSearch> SessionSearch;
    TSharedPtr<struct FCityMachineListing> HostedListing;
    uint32 LocalHostPid=0;
    int32 LocalHostPort=0;
    int32 LocalOccupancy=0;
    bool HostingCity=false;
    FDelegateHandle CreateHandle;
    FDelegateHandle SearchHandle;
    FDelegateHandle JoinHandle;
    FDelegateHandle DestroyHandle;

};

UCLASS()
class TIMEGAPCOOP_API UCoopProfile : public USaveGame
{
    GENERATED_BODY()

public:
    UPROPERTY(SaveGame) int32 Version = 1;
    UPROPERTY(SaveGame) int32 LastPreset = 0;
};

UCLASS()
class TIMEGAPCOOP_API ACoopPlayerState : public APlayerState
{
    GENERATED_BODY()

public:
    UPROPERTY(Replicated, BlueprintReadOnly, Category="Coop") bool Ready = false;
    UPROPERTY(Replicated, BlueprintReadOnly, Category="Coop") bool CityHelmet = true;
    UPROPERTY(Replicated, BlueprintReadOnly, Category="Coop") int32 Preset = 0;
    UPROPERTY(Replicated, BlueprintReadOnly, Category="Coop") int32 Merit = 0;
    UPROPERTY(Replicated, BlueprintReadOnly, Category="Coop") bool Participates = false;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
};

UCLASS()
class TIMEGAPCOOP_API ACoopGameState : public AGameStateBase
{
    GENERATED_BODY()

public:
    UPROPERTY(Replicated, BlueprintReadOnly, Category="Coop") int32 Phase = 0;
    UPROPERTY(Replicated, BlueprintReadOnly, Category="Coop") int32 Objective = 0;
    UPROPERTY(Replicated, BlueprintReadOnly, Category="Coop") int32 ReadyCount = 0;
    UPROPERTY(Replicated, BlueprintReadOnly, Category="Coop") int32 PlayerCount = 0;
    UPROPERTY(Replicated, BlueprintReadOnly, Category="Coop") int32 ParticipantCount = 0;
    UPROPERTY(Replicated, BlueprintReadOnly, Category="Coop") double HoldEnd = 0;
    UPROPERTY(Replicated, BlueprintReadOnly, Category="Coop") bool PanelAActive = false;
    UPROPERTY(Replicated, BlueprintReadOnly, Category="Coop") bool PanelBActive = false;
    UPROPERTY(Replicated, BlueprintReadOnly, Category="Coop") TObjectPtr<APlayerState> Carrier;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
};

UCLASS(Blueprintable)
class TIMEGAPCOOP_API ACoopInteractable : public AActor
{
    GENERATED_BODY()

public:
    ACoopInteractable();
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Coop") int32 Kind = 0;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Coop") TObjectPtr<UStaticMeshComponent> ObjectMesh;
    virtual void BeginPlay() override;

private:
    void RefreshAppearance();
    FTimerHandle AppearanceTimer;
};

enum class ECoopMotion : uint8
{
    Idle, Walk, Run, CrouchIdle, CrouchWalk, JumpStart, InAir, Land,
    Pickup, Deposit, PanelHold, Exit
};

USTRUCT()
struct FStreetRest {
    GENERATED_BODY()
    // A positive epoch reserves a seat. On departure World is the checked landing point.
    UPROPERTY() int32 Epoch=0;
    UPROPERTY() FVector_NetQuantize10 World=FVector::ZeroVector;
    UPROPERTY() float Heading=0.f;
    UPROPERTY() float Drop=0.f;
    UPROPERTY() double Began=0.;
};

UCLASS()
class TIMEGAPCOOP_API ACoopCharacter : public ACharacter
{
    GENERATED_BODY()

public:
    ACoopCharacter();
    virtual void BeginPlay() override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    void ApplySprint(bool Sprint);
    void SetInVehicle(bool Riding);
    UPROPERTY(ReplicatedUsing=ApplyRest) FStreetRest Rest;
    UFUNCTION() void ApplyRest();
    bool AtBench()const{return Rest.Epoch>0;}
    bool AppliedSeat=false;
    void ShowInteraction(ECoopMotion Motion, double EndTime);
    double MotionEnd()const{return GestureEnd;}
    UPROPERTY(Transient, BlueprintReadOnly, Category="Coop|Animation") int32 MotionState = 0;
    UPROPERTY(Replicated, Transient, BlueprintReadOnly, Category="Coop|Animation") int32 GestureState = 0;

private:
    void RefreshAppearance();
    void UpdateSpectating(bool Spectating);
    void RefreshMotion(double Now);
    UPROPERTY(Replicated, Transient) double GestureEnd = 0;
    double LandEnd = 0;
    bool bWasFalling = false;
    bool bSpectating = false;
    UPROPERTY() TObjectPtr<USpringArmComponent> Boom;
    UPROPERTY() TObjectPtr<UCameraComponent> View;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> CarryCell;
    int32 LastPreset = INDEX_NONE;
    int32 LastGait = INDEX_NONE;
    FTimerHandle AppearanceTimer;
};

UCLASS()
class TIMEGAPCOOP_API ACoopPlayerController : public APlayerController
{
    GENERATED_BODY()

public:
    virtual void BeginPlay() override;
    virtual void SetupInputComponent() override;
    UFUNCTION(Server, Reliable, BlueprintCallable, Category="Coop") void ServerReady(bool NewReady);
    UFUNCTION(Server, Reliable, BlueprintCallable, Category="Coop") void ServerChoose(int32 NewPreset);
    UFUNCTION(Server, Reliable, BlueprintCallable, Category="Coop") void ServerStart();
    UFUNCTION(Server, Reliable, BlueprintCallable, Category="Coop") void ServerReset();
    UFUNCTION(Server, Reliable, BlueprintCallable, Category="Coop") void ServerUse(AActor* Target);
    UFUNCTION(Server, Reliable, BlueprintCallable, Category="Coop") void ServerRelease();
    UFUNCTION(Server, Reliable, BlueprintCallable, Category="Coop") void ServerSprint(bool NewSprint);
    UFUNCTION(BlueprintCallable, Category="Coop") void LocalChoose(int32 NewPreset);

private:
    void MoveForward(float Amount);
    void MoveRight(float Amount);
    void MoveAlong(EAxis::Type Direction, float Amount) const;
    void UsePressed();
    void ToggleReady();
    void ToggleCursor();
    void SetCursorMode(bool Visible);
    void SprintPressed();
    void SprintReleased();
    void JumpPressed();
    void JumpReleased();
    void CrouchPressed();
    void CrouchReleased();
    UFUNCTION(Client, Reliable) void StoreAppearance(int32 NewPreset);
    void RestoreProfile();
    void RefreshSpectatorView();
    bool bWatchingRound = false;
    UPROPERTY() TObjectPtr<UUserWidget> Screen;
    FTimerHandle ProfileTimer;
    FTimerHandle SpectatorViewTimer;
};

UCLASS()
class TIMEGAPCOOP_API ACoopGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    ACoopGameMode();
    virtual void BeginPlay() override;
    virtual void Logout(AController* Exiting) override;
    void RequestStart(APlayerController* Requester);
    void RequestReset(APlayerController* Requester);
    void ApplyUse(APlayerController* Requester, AActor* Target);
    void ReleaseUse(APlayerController* Requester);

private:
    struct FPanelHold
    {
        TWeakObjectPtr<APlayerController> User;
        TWeakObjectPtr<ACoopInteractable> Panel;
    };

    void UpdateRound();
    void ClearPanel(FPanelHold& Hold);
    void ClearMission(ACoopGameState& State);
    FPanelHold Panels[2];
    FTimerHandle RoundTimer;
    int32 LastParticipantCount = 0;
};
