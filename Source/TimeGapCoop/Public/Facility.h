#pragma once
#include "CoreMinimal.h"
#include "CoopGameplay.h"
#include "Engine/DataAsset.h"
#include "GameFramework/HUD.h"
#include "Facility.generated.h"

class UInstancedStaticMeshComponent;
class UAudioComponent;
class USoundWaveProcedural;
class IVoiceCapture;

USTRUCT(BlueprintType)
struct FFacilityBay {
    GENERATED_BODY()
    UPROPERTY(EditAnywhere,BlueprintReadOnly) int32 Number=1;
    UPROPERTY(EditAnywhere,BlueprintReadOnly) FString Code;
    UPROPERTY(EditAnywhere,BlueprintReadOnly) FString Title;
    UPROPERTY(EditAnywhere,BlueprintReadOnly) FString Task;
    UPROPERTY(EditAnywhere,BlueprintReadOnly) FVector Size=FVector::ZeroVector;
    UPROPERTY(EditAnywhere,BlueprintReadOnly) FVector Entry=FVector::ZeroVector;
    UPROPERTY(EditAnywhere,BlueprintReadOnly) float Heading=0;
    UPROPERTY(EditAnywhere,BlueprintReadOnly) FVector Parking=FVector::ZeroVector;
    UPROPERTY(EditAnywhere,BlueprintReadOnly) int32 Stop=0;
    FVector World(FVector P) const {return Entry+FRotator(0,Heading,0).RotateVector(P);}
    FVector Local(FVector P) const {return FRotator(0,Heading,0).UnrotateVector(P-Entry);}
    FVector Spawn(int i) const {return World({305.+(i/2)*145.,i%2?105.:-105.,96});}
};
USTRUCT(BlueprintType)
struct FCityAddress{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere,BlueprintReadOnly) FString Label;
    UPROPERTY(EditAnywhere,BlueprintReadOnly) int32 Number=1;
    UPROPERTY(EditAnywhere,BlueprintReadOnly) int32 Stop=0;
    UPROPERTY(EditAnywhere,BlueprintReadOnly) int32 Other=0;
    UPROPERTY(EditAnywhere,BlueprintReadOnly) FVector Road=FVector::ZeroVector;
    UPROPERTY(EditAnywhere,BlueprintReadOnly) FVector Counter=FVector::ZeroVector;
    UPROPERTY(EditAnywhere,BlueprintReadOnly) FVector Stand=FVector::ZeroVector;
    UPROPERTY(EditAnywhere,BlueprintReadOnly) float Heading=0;
    UPROPERTY(EditAnywhere,BlueprintReadOnly) TArray<FVector> Trail;
};
USTRUCT(BlueprintType)
struct FCityDelivery{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) int32 Collect=-1;
    UPROPERTY(BlueprintReadOnly) int32 Deliver=-1;
    UPROPERTY(BlueprintReadOnly) int32 Keeper=-1;
    UPROPERTY(BlueprintReadOnly) int32 Count=0;
    UPROPERTY(BlueprintReadOnly) int32 Passed=0;
    UPROPERTY(BlueprintReadOnly) int32 LastOffice=-1;
    UPROPERTY(BlueprintReadOnly) int32 LastReward=0;
    UPROPERTY(BlueprintReadOnly) double ReceiptEnd=0.;
    int32 Goal()const{return Keeper<0?Collect:Deliver;}
    void Clear(){Collect=Deliver=Keeper=-1;Passed=0;}
};
USTRUCT()
struct FPortLift{
    GENERATED_BODY()
    UPROPERTY() int32 Slide=-1;
    UPROPERTY() int32 Reach=-1;
    UPROPERTY() int32 Loaded=0;
    UPROPERTY() int32 Dispatch=0;
    UPROPERTY() int32 Control=0;
    UPROPERTY() FVector_NetQuantize10 Crate=FVector(1100.,-706.,0.);
    UPROPERTY() double Still=0.;
    UPROPERTY() double Down=0.;
    UPROPERTY() double Land=0.;
    UPROPERTY() float TiltX=0.f;
    UPROPERTY() float TiltY=0.f;
    static constexpr double Pickup=3.48;
    static constexpr double Heading=8.404;
    static constexpr double Hold=1.06;
    static constexpr double Duration=1.68;
    static constexpr double Tolerance=77.;
    static FVector Origin(int Dock);
    static FVector Point(int Dock,double X,double Y,double Z);
    static FVector Pad(int Slot);
    static int Station(FVector Pos);
    static FCityAddress Address(int Dock);
    static FVector Goal(int Dock,int Step);
    static FVector Start(int Dock,int Step);
    bool Together()const{return Slide>=0&&Reach>=0&&Slide!=Reach;}
    int32 Occupant(int Side)const{return Side?Reach:Slide;}
    bool Finished()const{return Loaded>=3;}
    bool Collecting(double Time)const{return Land>0.&&!Finished()&&Time<Land+Pickup;}
    FRotator Tilt(int Side)const{return Side?FRotator(0.,0.,TiltY):FRotator(-TiltX,0.,0.);}
    FVector BaseOfStick(int Slot,int Hand)const{return Point(Slot/2,(Slot%2?-380.:380.)-Hand*31.4,557.8,136.7);}
    FVector Grip(int Slot,int Hand)const{
        return BaseOfStick(Slot,Hand)+FRotator(0.,Heading,0.).RotateVector(Tilt(Slot%2).RotateVector(FVector(0.,-8.8,9.4)));
    }
    double Lowered(double T)const{return Down>0.?FMath::SmoothStep(0.,1.,(T-Down)/Duration):0.;}
};
USTRUCT()
struct FHarbourWatch {
    GENERATED_BODY()
    UPROPERTY() bool Visit=false;
    UPROPERTY() bool Paid=false;
    UPROPERTY() int32 Step=0;
    UPROPERTY() int32 Lower=-1;
    UPROPERTY() int32 Upper=-1;
    UPROPERTY() int32 Flash=-1;
    UPROPERTY() double FlashEnd=0.;
    UPROPERTY() double Close=0.;
    UPROPERTY() double Sync=0.;
    UPROPERTY() double Last=0.;
    int Bearing()const{return (Step+2)%4;}
    bool Ready()const{return Step>=4;}
    static FVector Centre(){return {-67300.,46100.,0.};}
    static FVector Road(){return {-71500.,46100.,0.};}
    static FVector Pad(int32 Index);
    static int32 StationAt(FVector P);
    static FCityAddress Address();
    static FString Compass(int32 Bearing);
    FString Guide(FVector P,double Time)const;
    bool OnFoot(FVector P,TArray<FVector>& Path)const;
    void Clear(){Lower=Upper=-1;Sync=Close=0.;}
};
UCLASS(BlueprintType)
class TIMEGAPCOOP_API UFacilityCatalog : public UDataAsset {
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TArray<FFacilityBay> Bays;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TArray<FVector> Streets;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TArray<int32> Roads;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 OneWayIndex=-1;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TArray<FVector> Promenades;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TArray<FCityAddress> Counters;
    TArray<FVector> Route(FVector Start,int32 Destination) const;
};

UCLASS()
class TIMEGAPCOOP_API AFacilityRoom : public AActor {
    GENERATED_BODY()
public:
    AFacilityRoom();
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<UFacilityCatalog> Catalog;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 Index=0;
    UFUNCTION(BlueprintCallable,CallInEditor) void Bake();
};

USTRUCT(BlueprintType)
struct FWashStroke {
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) int32 User=-1;
    UPROPERTY(BlueprintReadOnly) FVector Impact=FVector::ZeroVector;
    UPROPERTY(BlueprintReadOnly) double End=0.;
    UPROPERTY(BlueprintReadOnly) bool Wide=false;
    // One delta must carry the target and its payload together. An array can still contain
    // a freshly allocated, default slot during a correction, before the payload is available.
    bool Complete() const {
        return User>=0&&End>0.&&FMath::IsFinite(End)&&!Impact.ContainsNaN();
    }
    bool AtSlot(int32 Count) const {return Complete()&&User<Count;}
    bool NetSerialize(FArchive& Ar,UPackageMap*,bool& Success) {
        uint8 Mode=Wide?1:0;
        Ar<<User<<Impact<<End;
        Ar.SerializeBits(&Mode,1);
        if(Ar.IsLoading())Wide=Mode!=0;
        Success=!Ar.IsError();
        return true;
    }
};
template<> struct TStructOpsTypeTraits<FWashStroke>:TStructOpsTypeTraitsBase2<FWashStroke>{
    enum {WithNetSerializer=true};
};

USTRUCT(BlueprintType)
struct FMaterialPickup {
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) int32 User=-1;
    UPROPERTY(BlueprintReadOnly) int32 Key=-1;
    UPROPERTY(BlueprintReadOnly) FVector Point=FVector::ZeroVector;
    UPROPERTY(BlueprintReadOnly) double End=0.;
    bool AtSlot(int32 Count) const {
        return User>=0&&Key>=0&&Key<Count&&End>0.&&FMath::IsFinite(End)&&!Point.ContainsNaN();
    }
    bool NetSerialize(FArchive& Ar,UPackageMap*,bool& Success) {
        Ar<<User<<Key<<Point<<End;
        Success=!Ar.IsError();
        return true;
    }
};
template<> struct TStructOpsTypeTraits<FMaterialPickup>:TStructOpsTypeTraitsBase2<FMaterialPickup>{
    enum {WithNetSerializer=true};
};

USTRUCT(BlueprintType)
struct FRunData {
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) int32 Id=1;
    UPROPERTY(BlueprintReadOnly) int32 Epoch=0;
    UPROPERTY(BlueprintReadOnly) int32 Stage=0;
    UPROPERTY(BlueprintReadOnly) int32 Score=0;
    UPROPERTY(BlueprintReadOnly) int32 Reward=0;
    UPROPERTY(BlueprintReadOnly) int32 Stock=0;
    UPROPERTY(BlueprintReadOnly) int32 Tool=0;
    UPROPERTY(BlueprintReadOnly) int32 Item=-1;
    UPROPERTY(BlueprintReadOnly) int32 Seed=0;
    UPROPERTY(BlueprintReadOnly) int32 Owner=-1;
    UPROPERTY(BlueprintReadOnly) int32 Partner=-1;
    UPROPERTY(BlueprintReadOnly) int32 Third=-1;
    UPROPERTY(BlueprintReadOnly) int32 Consents=0;
    UPROPERTY(BlueprintReadOnly) double Until=0;
    UPROPERTY(BlueprintReadOnly) double Next=0;
    UPROPERTY(BlueprintReadOnly) double DoorTime=0;
    UPROPERTY(BlueprintReadOnly) FVector Rig=FVector::ZeroVector;
    UPROPERTY(BlueprintReadOnly) float Speed=0;
    UPROPERTY(BlueprintReadOnly) float Turn=0;
    UPROPERTY(BlueprintReadOnly) bool Won=false;
    UPROPERTY(BlueprintReadOnly) bool Expired=false;
    UPROPERTY(BlueprintReadOnly) FString Notice;
    UPROPERTY(BlueprintReadOnly) TArray<uint8> Marks;
    UPROPERTY(BlueprintReadOnly) TArray<int32> Holders;
    UPROPERTY(BlueprintReadOnly) TArray<FWashStroke> Streams;
    UPROPERTY(BlueprintReadOnly) TArray<FMaterialPickup> Pickups;
    bool ReadyForView() const {
        return Id>=1&&Id<=46&&Marks.Num()==96&&Holders.Num()==24;
    }
    bool MailOrDrive() const {
        return Item>=0&&((Id==43&&Stage==3)||(Id==44&&Stage>0&&Stage<5));
    }
    bool OnTug(int32 User) const {return Id==11&&User>=0&&Partner==User&&Tool==1;}
    bool WorkerTarget(int32 Key,int32 User) const {
        if(Id==11){
            if(Key==1)return User!=Owner&&User!=Third&&(Partner<0||Partner==User)&&!Tool;
            if(Key==2)return User!=Partner;
            if(Key==3)return User==Partner&&User>=0;
        }
        if(Id==41)return (Key>=6)==Holders.Contains(User);
        if(Id==43||Id==44){
            if(Key==15)return MailOrDrive()&&User==Third;
            if(MailOrDrive()&&User==Third)return false;
        }
        return true;
    }
    bool IsToolTarget(int32 Key) const {
        if(Key<0||Won||Expired)return false;
        switch(Id){
        case 32:return Key<16&&Stock<4+4*Tool;
        case 33:return Key<24&&!Tool;
        case 34:return Key==0;
        case 35:return Key==14&&Score==6;
        case 36:return Key<24;
        case 38:return Key<10;
        case 39:return Key<6;
        case 40:return Stage&&Key<12;
        case 41:return Key<4;
        case 42:return Key<24;
        case 43:return (Stage==0&&Key>=8&&Key<=10)||(Stage==1&&Key<4);
        case 45:return Key>0&&Key<=12&&Speed==0;
        default:return false;
        }
    }
};

struct FPoint46 {
    FVector P;
    FString Name, Prop;
    float Range=215;
    bool Active=true;
    int32 Key=0;
};
UCLASS()
class TIMEGAPCOOP_API AArcBody : public AActor {
    GENERATED_BODY()
public:
    AArcBody();
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Body;
    UPROPERTY(ReplicatedUsing=ApplyStyle) int32 Style=-1;
    UFUNCTION() void ApplyStyle();
    void Drop(FVector Impulse);
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
    double Peak=0;
    bool Thrown=false;
};

USTRUCT()
struct FStreetHello{
    GENERATED_BODY()
    UPROPERTY() int32 Player=-1;
    UPROPERTY() int32 Walk=-1;
    UPROPERTY() int32 Epoch=0;
    UPROPERTY() double Start=0.;
    UPROPERTY() FVector_NetQuantize10 Origin;
};
UCLASS()
class TIMEGAPCOOP_API AFacilityState : public ACoopGameState {
    GENERATED_BODY()
public:
    AFacilityState();
    virtual void BeginPlay() override;
    virtual void Tick(float Delta) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
    UPROPERTY(BlueprintReadOnly,Replicated) FRunData D;
    UPROPERTY(BlueprintReadOnly) TObjectPtr<UFacilityCatalog> Library;
    UPROPERTY(Replicated) TArray<TObjectPtr<AArcBody>> Bodies;
    UPROPERTY(Replicated) TArray<FStreetHello> Greetings;
    void Greet(ACoopCharacter* Robot);
    bool BenchNear(FVector P,FStreetRest& Result) const;
    void StreetSeat(class AFacilityController* C);
    mutable TArray<FTransform> CityBenches;
    mutable double BenchScan=-10.;
    const FFacilityBay& Bay() const;
    void ResetBay(int Id);
    void Disconnect(APlayerController* User);
    void StartCity();
    void ReturnToRoad();
    void TravelGuard();
    void StationCars();
    void CityQA(float Dt);
    void DriveQA(float Dt);
    void WalkQA(float Dt);
    void FilmQA(float Dt);
    void LightCity();
    struct FCitizen{
        TWeakObjectPtr<class USkeletalMeshComponent> Body;
        TWeakObjectPtr<class UCityRig> Suit;
        int32 Type=0;
        bool InMotion=false,FirstFrame=true;
        float Ground=5.f;
        double Progress=0.,Face=0.,Stamp=-100.,YieldUntil=-100.;
        int YieldSide=0;
        bool Running=false;
    };
    TMap<int32,FCitizen> Strollers;
    double CrowdPoll=-1;
    void PopulateWalks();
    void UpdateWaySigns();
    UPROPERTY(Transient) TObjectPtr<UInstancedStaticMeshComponent> RoadMarks[3];
    UPROPERTY(Transient) TObjectPtr<UInstancedStaticMeshComponent> MeridianMarks[3];
    int32 MeridianTotals[3]={};
    uint64 MarkedRooms=0;
    int32 MarkedGoal=INDEX_NONE;
    int32 StreetFlagTotals[3]={};
    TWeakObjectPtr<class UDirectionalLightComponent> Sun;
    int32 Sunset=-1,ShadowLimit=-1;
    void CooperativeQA(float Dt);
    class ACityCar* InCar(const APlayerState* PS)const;
    class ACityCar* Closest(APawn* Pawn,float Range=354)const;
    UPROPERTY(Replicated,BlueprintReadOnly) TArray<TObjectPtr<class ACityCar>> Fleet;
    UPROPERTY(Replicated) TObjectPtr<class ACityVista> Vista;
    UPROPERTY(Replicated) bool VisitTower=false;
    UPROPERTY(Replicated) bool VisitGallery=false;
    UPROPERTY(Replicated) FHarbourWatch Beacon;
    UPROPERTY(Replicated) FPortLift WestLift;
    UPROPERTY(Replicated) FPortLift EastLift;
    UPROPERTY(Replicated) int32 VisitPort=-1;
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> DockParts;
    FPortLift& Lift(int Dock){return Dock?EastLift:WestLift;}
    const FPortLift& Lift(int Dock)const{return Dock?EastLift:WestLift;}
    int32 PortRole(int32 User)const;
    bool PortUse(class AFacilityController* C,int Op);
    void ResetLifts();
    void ReleasePilot(int Slot);
    void PortStep(float Dt);
    void PortView(float Dt);
    struct FPortStick{
        int32 Direction=0,Seq=-1;
        double Time=0.,Speed=0.;
    };
    FPortStick Stick[4];
    FVector PortDisplay[2]={FVector::ZeroVector,FVector::ZeroVector};
    int32 PortDisplayPhase[2]={-1,-1};
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> LampDrum;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> LampBeam;
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> CompassMarks;
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMesh>> PilotColors;
    void BeaconView();
    void BeaconStep();
    bool BeaconUse(class AFacilityController* C,int32 Op);
    UPROPERTY(Replicated) uint64 Completed=0;
    UPROPERTY(Replicated,BlueprintReadOnly) FCityDelivery Mail;
    UPROPERTY(Transient) TObjectPtr<class UStaticMeshComponent> PostBox;
    UPROPERTY(Transient) TObjectPtr<class UStaticMeshComponent> PostMark;
    void PostalView();
    int32 CounterNear(FVector Point,float Radius=240)const;
    bool PostAction(class AFacilityController* C,int Command);
    int32 TownTarget()const{return InTown()&&Mail.Goal()>=0?-1-Mail.Goal():(InTown()&&VisitTower?47:InTown()&&Beacon.Visit?48:InTown()&&VisitGallery?49:InTown()&&VisitPort>=0?50+VisitPort:Target);}
    UPROPERTY(Replicated,BlueprintReadOnly) int32 Target=2;
    UPROPERTY(Replicated,BlueprintReadOnly) int32 Previous=1;
    UPROPERTY(Replicated,BlueprintReadOnly) int32 Earnings=0;
    UPROPERTY(Replicated,BlueprintReadOnly) int32 Improvements=0;
    UPROPERTY(Replicated,BlueprintReadOnly) int32 JournalState=0;
    UPROPERTY(Replicated,BlueprintReadOnly) int32 Showcase=0;
    static int32 FleetChoices(int32 Tokens){return 1+int32(Tokens>=100)+int32(Tokens>=300)+int32(Tokens>=1000);}
    int32 NextChallenge(int32 StartingAt)const;
    void EnteredCity();
    void LoadCrew();
    void StoreCrew();
    bool InTown()const{return Phase==1&&D.Id==1;}
    void Act(class AFacilityController* User,int Key,int Cmd);
    void Step(float Dt);
    void Work(AFacilityController* User,int Key,int Cmd);
    void Win(const FString& Text=TEXT("Испытание пройдено"));
    UFUNCTION(BlueprintPure) FVector Station(int Key) const;
    UFUNCTION(BlueprintPure) int32 ActionAt(APawn* Pawn) const { return Nearest(Pawn); }
    bool Line(APawn* Pawn,FVector Target) const;
    TArray<FPoint46> Points() const;
    int Nearest(APawn* Pawn,FPoint46* Found=nullptr) const;
    TWeakObjectPtr<AActor> HeldPassenger;
    TWeakObjectPtr<AActor> HeldBody;
    void Render();
    void Scenario(float Dt);
    UPROPERTY(Replicated,BlueprintReadOnly) int32 BestCargo=0;
    int Secret=0, Agent=-1;
    double LastSignal=-10,DrivePulse=-10;
    double WheelAngle=0;
    bool CastAssist=false;
    TMap<int32,FVector> Anchors;
    TMap<int32,double> Jumps;
    TSet<int32> Accepted;
    FVector OriginA,OriginB;
    double Clock=0;
    int Frame=0;
private:
    FString JournalName;
    int64 Revision=0;
    int32 LatestSlot=-1;
    UPROPERTY(Transient) TObjectPtr<class UCrewBook> RecentBook;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> LiftDeck;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> PlotFloor[6];
    UPROPERTY() TArray<TObjectPtr<USceneComponent>> Props;
    int RenderSign=-1;
    friend struct FRoomView;
    friend class UCityRig;
    void AnimateProps(float Delta);
    ACoopPlayerState* ExchangePeer(int32 Requested=-1)const;
    struct FTerminalDisplay {
        UStaticMeshComponent* Cell=nullptr;
        UStaticMeshComponent* Palm[2]={};
        UStaticMeshComponent* Arm[2]={};
        UStaticMeshComponent* Charge[2][10]={};
        FVector Contact[2]={};
        FRotator Facing[2]={};
        int32 Session=-1;
        void Release(){
            Cell=nullptr;
            for(int j=0;j<2;++j){Palm[j]=Arm[j]=nullptr;for(auto& Strip:Charge[j])Strip=nullptr;}
        }
    } Terminals;
    void AnimateTerminal(float Delta);
    struct FPortDisplay {
        UStaticMeshComponent* Head=nullptr;
        UStaticMeshComponent* Chips[11]={};
        UStaticMeshComponent* Pack=nullptr;
        UStaticMeshComponent* Lever[2]={};
    } PortParts;
    void AnimatePort(float Delta);
    void AnimateWharf(float Delta);
    void AnimateWorkshop(float Delta);
    void AnimateDome(float Delta);
    // Runtime references for additional animated fixtures. Props owns the components for each epoch.
    TMap<FName,UStaticMeshComponent*> Fixtures;
    UPROPERTY(Transient) TObjectPtr<class USceneCaptureComponent2D> QuayView;
    UPROPERTY(Transient) TObjectPtr<class UTextureRenderTarget2D> QuayTarget;
    UPROPERTY(Transient) TObjectPtr<class UStaticMeshComponent> QuayPane;
    int32 QuaySite=0;
    double QuayTime=-1;
    void HarbourWindow();
    bool Aboard(const FVector& P)const;
    void StartLift(int32 Delta);
    double DeckHeight()const;
    void UpdateLift(bool Finish);
    TMap<UStaticMeshComponent*,FRotator> Rotors;
    TMap<UStaticMeshComponent*,int32> Inflight;
    TMap<UStaticMeshComponent*,FTransform> FixedHolds;
    TMap<UStaticMeshComponent*,FTransform> Implements;
    TMap<UStaticMeshComponent*,int32> Shutters;
    UStaticMeshComponent* Chassis=nullptr;
    UStaticMeshComponent* LightBeam=nullptr;
    TMap<UStaticMeshComponent*,UStaticMeshComponent*> Nozzles;
    UStaticMeshComponent* DispatchBox=nullptr;
    struct FTideDisplay {
        UStaticMeshComponent* Rod=nullptr;
        UStaticMeshComponent* Net=nullptr;
        UStaticMeshComponent* Prism=nullptr;
        UStaticMeshComponent* Line[9]={};
    } TideDisplay;
    void UpdateTide();
    UStaticMeshComponent* HandClock=nullptr;
    TArray<UStaticMeshComponent*> RunningWheels;
    UStaticMeshComponent* DeckGear[3] = {nullptr,nullptr,nullptr};
    void AlignCrew();
    UStaticMeshComponent* Mowers[2]={nullptr,nullptr};
    struct FTurfState {
        UStaticMeshComponent* Row=nullptr;
        UStaticMeshComponent* Swath=nullptr;
        int8 Prior=-1;
    };
    TArray<FTurfState> Turf;
    TArray<UStaticMeshComponent*> Tyres[2],Brushes[2];
    double RollDistance[2]={0.,0.};
    double RollAngle[2]={0.,0.};
};

UCLASS()
class TIMEGAPCOOP_API AFacilityMode : public ACoopGameMode {
    GENERATED_BODY()
public:
    AFacilityMode();
    virtual void BeginPlay() override;
    virtual void Logout(AController* Exiting) override;
    void StartArc(APlayerController* PC);
};

USTRUCT()
struct FCityVoiceFeed {
    GENERATED_BODY()
    UPROPERTY(Transient) TObjectPtr<USoundWaveProcedural> Audio;
    UPROPERTY(Transient) TObjectPtr<UAudioComponent> Output;
    double LastSample=0.;
    float Gain=0.f;
    int32 Preset=0;
    bool IsTest=false;
    TWeakObjectPtr<class UStaticMeshComponent> Badge;
    void Paint(APawn* Source,const FRotator& Camera,double Now);
    void Close();
};

UCLASS()
class TIMEGAPCOOP_API AFacilityController : public ACoopPlayerController {
    GENERATED_BODY()
public:
    virtual void SetupInputComponent() override;
    virtual void PlayerTick(float Dt) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    UFUNCTION(Server,Reliable,BlueprintCallable) void Command(int Epoch,int Key,int Cmd);
    UFUNCTION(Client,Reliable) void Whisper(const FString& Info);
    UFUNCTION(Client,Reliable) void PersonalPanel(FIntVector Symbols);
    FIntVector GlyphOrder=FIntVector::ZeroValue;
    UFUNCTION(Server,Unreliable) void Transmit(int32 Epoch,const TArray<uint8>& Audio, bool Radio,bool Synthetic);
    UFUNCTION(Client,Unreliable) void Hear(int32 Epoch,int32 Sender,const TArray<uint8>& Audio,float Gain,bool Synthetic);
    UPROPERTY(Transient,BlueprintReadOnly) int32 StreamsLive=0;
    UPROPERTY(Transient,BlueprintReadOnly) int32 StreamsPeak=0;
    UPROPERTY(Transient,BlueprintReadOnly) int32 StreamsPlayed=0;
    UPROPERTY(Transient,BlueprintReadOnly) int32 StreamsMuted=0;
    UPROPERTY(Transient,BlueprintReadOnly) int32 ProbeOld=0;
    UPROPERTY(Transient,BlueprintReadOnly) int32 ProbeDrops=0;
    UPROPERTY(Transient) TMap<int32,FCityVoiceFeed> Feeds;
    FCityVoiceFeed Outgoing;
    void Indicate(int32 Epoch,bool IsTest);
    void Reception();
    bool CanTalk()const;
    void TapRadio();
    void TapMute();
    UPROPERTY(BlueprintReadOnly) int32 ProbeCount=0;
    UPROPERTY(BlueprintReadOnly) float ProbeGain=0;
    UPROPERTY(BlueprintReadOnly) int32 ProbeMuted=0;
    void SendProbe();
    double ProbeAt=0;
    UFUNCTION(BlueprintCallable) void InputArc(int Cmd);
    UFUNCTION(BlueprintCallable) void DriveKey(FName Key,bool Down);
    UFUNCTION(Server,Unreliable) void Steering(class ACityCar* Car,float Gas,float Wheel,bool Brake);
    UFUNCTION(Server,Reliable) void RoadAction(int32 Epoch,int32 Operation,int32 Destination);
    UFUNCTION(BlueprintCallable) void StreetAction(int32 Operation,int32 Destination=0);
    void CityInput(float Dt);
    void WatchCrew(AFacilityState* S,float Dt);
    void JoinAtGarage(AFacilityState* S);
    int32 Following=INDEX_NONE,SeenRobot=INDEX_NONE;
    bool FocusNext=false;
    int32 FocusEpoch=INDEX_NONE;
    TWeakObjectPtr<AActor> FollowCar;
    UFUNCTION(Server,Unreliable) void DockAxis(int32 Epoch,int32 Slot,int32 Session,int32 Serial,int32 Direction);
    void CraneInput(class AFacilityState* S,int Slot);
    TWeakObjectPtr<class ACameraActor> PortCamera;
    int32 PortViewSlot=-1,SteerSequence=0;
    FRotator ShoreLook=FRotator::ZeroRotator;
    double NextCrane=0.;
    bool ToggleLens(bool Close=false);
    TWeakObjectPtr<class ACameraActor> Optics;
    int32 Lookout=-1;
    FRotator BeforeLens=FRotator::ZeroRotator,LensOrigin=FRotator::ZeroRotator;
    bool EffectsMuted=false;
    TSharedPtr<class FCityFoley> Effects;
    UPROPERTY(Transient) TObjectPtr<USoundWaveProcedural> Mechanisms;
    UPROPERTY(Transient) TObjectPtr<UAudioComponent> MachineBus;
    void Listen();
    void Pulse(int32 Epoch);
    void Samples(int32 Epoch,const uint8* PCM,uint32 Read,bool Synthetic);
#if WITH_EDITOR
    void StartTestFrames(int32 Frames,int32 Peak);
    void StreamTestFrames();
    double NextTestFrame=0.;
    int32 FramesLeft=0,TestVolume=0,TestRound=INDEX_NONE;
    int32 TestSent=0,TestReceived=0,TestPeak=0,TestSignals=0;
    float TestRatio=0.f;
#endif
    double NextDrive=0,NextRoute=0,NextUse=0,RecallAt=0;
    TWeakObjectPtr<class ACityCar> LastCar;
    TArray<FVector> Route;
    int32 RouteTarget=0;
    void Quiet();
    void PTT(bool Start);
    UPROPERTY(BlueprintReadWrite) int32 Cursor=2;
    UPROPERTY(BlueprintReadWrite) bool MapOpen=false;
    UPROPERTY(BlueprintReadOnly) int32 DriverCamera=0;
    bool MapFocus=false,RestoreCursor=false;
    // Local route preview. Only the final ordered pair goes to the server.
    static constexpr int32 PostPage=15;
    int32 PostCursor=INDEX_NONE;
    int32 PostSender=INDEX_NONE;
    FString PostDigits;
    double PostTypedUntil=0.;
    int32 PostEpoch=INDEX_NONE;
    bool OrdersOpen=false;
    void TogglePostDirectory();
    void PostSelect(int32 Index);
    void PostStep(int32 Amount);
    void PostType(int32 Digit);
    void PostAccept();
    void PostBack();
    void MapClick();
    void ApplyMapClick(FVector2D Position);
    int32 CheckCounterPins();
    int32 MapChoice(FVector2D P)const;
    FVector2D AtlasPointer() const;
    bool RadioOn=false, Speaking=false;
    UPROPERTY(BlueprintReadOnly) bool Muted=false;
    UPROPERTY(BlueprintReadOnly) FString PrivateNote;
    double Throttle=0,VoiceAt=0,NextMotion=0;
    double RepeatWork=0.;
    int32 ToolEpoch=INDEX_NONE;
    float Axis=0;
    int SampleStep=0;
private:
    TSharedPtr<IVoiceCapture> Mic;
    int32 FeedEpoch=INDEX_NONE;
    int32 InputEpoch=INDEX_NONE;
    int32 SentEpoch=INDEX_NONE;
    double LightNext=0;
};
UCLASS()
class TIMEGAPCOOP_API AFacilityHUD : public AHUD {
    GENERATED_BODY()
public:
    virtual void DrawHUD() override;
    void DrawTown(AFacilityState* S,AFacilityController* C);
    UPROPERTY(Transient) TObjectPtr<class UTexture2D> AtlasImage;
    bool RequestedMap=false;
};
