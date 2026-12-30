#include "CoopGameplay.h"

#include "Engine/Engine.h"
#include "Engine/NetDriver.h"
#include "HAL/PlatformMemory.h"
#include "HAL/PlatformProcess.h"
#include "HAL/PlatformAtomics.h"
#include "Misc/Guid.h"

#include "Interfaces/OnlineSessionInterface.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Online/OnlineSessionNames.h"
#include "OnlineSessionSettings.h"
#include "OnlineSubsystemUtils.h"

#define LOCTEXT_NAMESPACE "TimeGapCoopSessions"

namespace
{
constexpr TCHAR Workshop[] = TEXT("/Game/TimeGap/City/L_City");
constexpr TCHAR Menu[] = TEXT("/Game/TimeGap/Coop/L_CoopMenu");
const FName CityRevision(TEXT("TG_CITY_46"));
constexpr int32 CityNetwork=14;
const FName SteamSubsystem(TEXT("STEAM"));
const FString SteamGameMode(TEXT("TimeGapCoopCpp"));

bool UseSteam()
{
    return FParse::Param(FCommandLine::Get(), TEXT("TimeGapSteam"));
}
}

// Private to this Windows desktop. A record exists only while a matching game is running.
// Windows loopback sockets can reach a listen server even on systems that drop local broadcast.
struct FCityMachineListing
{
    static constexpr int32 Capacity=8;
    FPlatformMemory::FSharedMemoryRegion* Region=nullptr;
    volatile int64* Records=nullptr;
    int32 Index=INDEX_NONE;
    int64 Published=0;
    FCityMachineListing()
    {
#if PLATFORM_WINDOWS
        const TCHAR* Args=FCommandLine::Get();
        FString Tag=TEXT("Local");
        if(FParse::Param(Args,TEXT("CitySuite"))){
            Tag=FPlatformMisc::GetEnvironmentVariable(TEXT("CITY_LOCAL_ROUND"));
            FGuid Round;
            if(!FGuid::ParseExact(Tag,EGuidFormats::Digits,Round)||!Round.IsValid())return;
        }
        const FString Id=FGuid::NewDeterministicGuid(FString::Printf(TEXT("TimeGapCity/Local/%d/%s"),CityNetwork,*Tag))
                .ToString(EGuidFormats::DigitsWithHyphensInBraces);
        const uint32 Access=FPlatformMemory::ESharedMemoryAccess::Read | FPlatformMemory::ESharedMemoryAccess::Write;
        Region=FPlatformMemory::MapNamedSharedMemoryRegion(Id,true,Access,Capacity*sizeof(int64));
        if(Region&&Region->GetSize()>=Capacity*sizeof(int64))Records=static_cast<volatile int64*>(Region->GetAddress());
#endif
    }
    FCityMachineListing(const FCityMachineListing&)=delete;
    FCityMachineListing& operator=(const FCityMachineListing&)=delete;
    ~FCityMachineListing()
    {
        if(Records&&Index>=0)FPlatformAtomics::InterlockedCompareExchange(Records+Index,0,Published);
        if(Region)FPlatformMemory::UnmapNamedSharedMemoryRegion(Region);
    }
    int64 Load(int32 Slot) const
    {
        return FPlatformAtomics::InterlockedCompareExchange(Records+Slot,0,0);
    }
    bool Publish(int32 Port,int32 Count)
    {
        if(!Records||Count<1||Count>4||Port<1024||Port>65535)return false;
        const uint32 Me=FPlatformProcess::GetCurrentProcessId();
        const int64 NewValue=(int64(0x43)<<56)|(int64(Count)<<48)|(int64(Port)<<32)|Me;
        if(Index==INDEX_NONE){
            for(int32 I=0;I<Capacity;++I){
                const int64 Prior=Load(I);
                if(Prior!=0&&FPlatformProcess::IsApplicationRunning(uint32(Prior)))continue;
                if(FPlatformAtomics::InterlockedCompareExchange(Records+I,NewValue,Prior)==Prior){Index=I;break;}
            }
        }else FPlatformAtomics::InterlockedExchange(Records+Index,NewValue);
        Published=NewValue;
        return Index!=INDEX_NONE;
    }
    int32 Find(uint32& Process,int32& Port) const
    {
        if(!Records)return 0;
        for(int32 I=0;I<Capacity;++I){
            const int64 Bits=Load(I);
            const uint32 Owner=uint32(Bits);
            const int32 Endpoint=int32((Bits>>32)&65535),Count=int32((Bits>>48)&255);
            if((Bits>>56)!=0x43||!Owner||Owner==FPlatformProcess::GetCurrentProcessId()||Endpoint<1024||Count<1||Count>3)continue;
            if(Process&&(Process!=Owner||Port!=Endpoint))continue;
            if(!FPlatformProcess::IsApplicationRunning(Owner))continue;
            Process=Owner;Port=Endpoint;
            return Count;
        }
        return 0;
    }
};
void UCoopGameInstance::UpdateLocalListing(int32 Occupied)
{
    if(!HostingCity||Occupied<1||Occupied==LocalOccupancy||!GetWorld()||GetWorld()->GetNetMode()!=NM_ListenServer)return;
    UNetDriver* Driver=GetWorld()->GetNetDriver();
    if(!Driver)return;
    FString HostPart,PortPart;
    if(!Driver->LowLevelGetNetworkNumber().Split(TEXT(":"),&HostPart,&PortPart,ESearchCase::CaseSensitive,ESearchDir::FromEnd))return;
    if(!HostPart.IsEmpty()&&HostPart!=TEXT("0.0.0.0")&&HostPart!=TEXT("127.0.0.1")&&HostPart!=TEXT("[::]"))return;
    const int32 Port=FCString::Atoi(*PortPart);
    if(!HostedListing)HostedListing=MakeShared<FCityMachineListing>();
    if(HostedListing->Publish(Port,Occupied))
        UE_LOG(LogTemp,Display,TEXT("CITY_DESKTOP_ADVERTISE port=%d seats=%d"),Port,Occupied);
    LocalOccupancy=Occupied;
}

TSharedPtr<IOnlineSession, ESPMode::ThreadSafe> UCoopGameInstance::Sessions() const
{
    IOnlineSubsystem* Online = Online::GetSubsystem(GetWorld());
    if (UseSteam() && (!Online || Online->GetSubsystemName() != SteamSubsystem))
    {
        return nullptr;
    }
    return Online ? Online->GetSessionInterface() : nullptr;
}

void UCoopGameInstance::Init()
{
    Super::Init();
    GEngine->OnNetworkFailure().AddWeakLambda(this,
        [this](UWorld* World, UNetDriver*, ENetworkFailure::Type, const FString&)
        {
            if (World != GetWorld()) return;
            ClearSessionCallbacks();
            ConnectionPhase = 4;
            ConnectionStatus = LOCTEXT("ConnectionLost", "Связь с хостом прервалась. Выбери способ подключения.");
        });
    GEngine->OnTravelFailure().AddWeakLambda(this,
        [this](UWorld* World, ETravelFailure::Type, const FString&)
        {
            if (World != GetWorld()) return;
            ClearSessionCallbacks();
            ConnectionPhase = 4;
            ConnectionStatus = LOCTEXT("TravelFailed", "Подключение завершилось ошибкой.");
        });
}

void UCoopGameInstance::Shutdown()
{
    ClearSessionCallbacks();
    GEngine->OnNetworkFailure().RemoveAll(this);
    GEngine->OnTravelFailure().RemoveAll(this);
    Super::Shutdown();
}

void UCoopGameInstance::ClearSessionCallbacks()
{
    if (const auto Session = Sessions())
    {
        Session->ClearOnCreateSessionCompleteDelegate_Handle(CreateHandle);
        Session->ClearOnFindSessionsCompleteDelegate_Handle(SearchHandle);
        Session->ClearOnJoinSessionCompleteDelegate_Handle(JoinHandle);
        Session->ClearOnDestroySessionCompleteDelegate_Handle(DestroyHandle);
    }
    CreateHandle.Reset();
    SearchHandle.Reset();
    JoinHandle.Reset();
    DestroyHandle.Reset();
    HostingCity=false;HostedListing.Reset();LocalOccupancy=0;
    LocalHostPid=0;LocalHostPort=0;
    SessionSearch.Reset();
}

void UCoopGameInstance::HostLan()
{
    const auto Session = Sessions();
    if (CreateHandle.IsValid() || SearchHandle.IsValid() || JoinHandle.IsValid()) return;
    if (!Session)
    {
        ConnectionPhase = 4;
        ConnectionStatus = LOCTEXT("SteamUnavailable", "Откройте Steam и перезапустите Time Gap.");
        return;
    }
    ConnectionPhase = 3;
    ConnectionStatus = LOCTEXT("Hosting", "Создаю сессию…");
    FOnlineSessionSettings Settings;
    const bool bSteam = UseSteam();
    Settings.bIsLANMatch = !bSteam;
    if (!bSteam) Settings.Set(CityRevision,CityNetwork,EOnlineDataAdvertisementType::ViaOnlineServiceAndPing);
#if WITH_EDITOR && !UE_BUILD_SHIPPING
    if(!bSteam&&FParse::Param(FCommandLine::Get(),TEXT("CityMenuHost"))){
        Settings.Set(FName(TEXT("CITY_LOCAL_ROUND")),FPlatformMisc::GetEnvironmentVariable(TEXT("CITY_LOCAL_ROUND")),EOnlineDataAdvertisementType::ViaOnlineServiceAndPing);
    }
#endif
    Settings.bUsesPresence = bSteam;
    Settings.bUseLobbiesIfAvailable = bSteam;
    Settings.bAllowJoinViaPresence = bSteam;
    if (bSteam)
    {
        Settings.Set(SETTING_GAMEMODE, SteamGameMode, EOnlineDataAdvertisementType::ViaOnlineService);
    }
    Settings.bShouldAdvertise = true;
    Settings.bAllowJoinInProgress = true;
    Settings.NumPublicConnections = 4;
    CreateHandle = Session->AddOnCreateSessionCompleteDelegate_Handle(FOnCreateSessionCompleteDelegate::CreateWeakLambda(
        this, [this](FName, bool Success)
        {
            if (const auto Active = Sessions()) Active->ClearOnCreateSessionCompleteDelegate_Handle(CreateHandle);
            CreateHandle.Reset();
            if (Success){
                HostingCity=!UseSteam();
                UGameplayStatics::OpenLevel(this, FName(Workshop), true, TEXT("listen"));
            }
            else
            {
                ConnectionPhase = 4;
                ConnectionStatus = LOCTEXT("HostFailed", "Создание сессии завершилось ошибкой.");
            }
        }));
    if (!Session->CreateSession(0, NAME_GameSession, Settings))
    {
        Session->ClearOnCreateSessionCompleteDelegate_Handle(CreateHandle);
        CreateHandle.Reset();
        ConnectionPhase = 4;
        ConnectionStatus = LOCTEXT("HostFailed", "Создание сессии завершилось ошибкой.");
    }
}

void UCoopGameInstance::JoinLan()
{
    const auto Session = Sessions();
    if (SearchHandle.IsValid() || CreateHandle.IsValid() || JoinHandle.IsValid()) return;
    if (!Session)
    {
        ConnectionPhase = 4;
        ConnectionStatus = LOCTEXT("SteamUnavailable", "Откройте Steam и перезапустите Time Gap.");
        return;
    }
    LocalHostPid=0;LocalHostPort=0;
    FoundSession=FText::GetEmpty();
    ConnectionPhase = 1;
    const bool bSteam = UseSteam();
    ConnectionStatus = bSteam ? LOCTEXT("SteamSearching", "Ищем лобби Time Gap в Steam.")
                              : LOCTEXT("Searching", "Ищем хосты в локальной сети.");
    SessionSearch = MakeShared<FOnlineSessionSearch>();
    SessionSearch->bIsLanQuery = !bSteam;
    SessionSearch->MaxSearchResults = bSteam ? 100 : 20;
    if (bSteam)
    {
        SessionSearch->QuerySettings.Set(SEARCH_LOBBIES, true, EOnlineComparisonOp::Equals);
        SessionSearch->QuerySettings.Set(SETTING_GAMEMODE, SteamGameMode, EOnlineComparisonOp::Equals);
    }
    SearchHandle = Session->AddOnFindSessionsCompleteDelegate_Handle(FOnFindSessionsCompleteDelegate::CreateWeakLambda(
        this, [this](bool Success)
        {
            const auto Active = Sessions();
            if (!Active) return;
            Active->ClearOnFindSessionsCompleteDelegate_Handle(SearchHandle);
            SearchHandle.Reset();
            if (!UseSteam()&&SessionSearch){
                auto& Matches=SessionSearch->SearchResults;
                const bool Fixture=FParse::Param(FCommandLine::Get(),TEXT("CityMenuGuest"));
                const int Seen=Matches.Num();
                Matches.RemoveAll([Fixture](const FOnlineSessionSearchResult& Candidate){
                    int32 Revision=0;
                    FString Trial;
                    const auto& Record=Candidate.Session.SessionSettings;
                    const bool IsTest=Record.Get(FName(TEXT("CITY_LOCAL_ROUND")),Trial);
                    return !Record.Get(CityRevision,Revision)||Revision!=CityNetwork||IsTest!=Fixture||Candidate.Session.NumOpenPublicConnections<1;
                });
                UE_LOG(LogTemp,Display,TEXT("CITY_LAN ready=%d total=%d revision=%d"),Matches.Num(),Seen,CityNetwork);
            }
#if WITH_EDITOR && !UE_BUILD_SHIPPING
            if(SessionSearch&&FParse::Param(FCommandLine::Get(),TEXT("CityMenuGuest"))){
                const FString Desired=FPlatformMisc::GetEnvironmentVariable(TEXT("CITY_LOCAL_ROUND"));
                SessionSearch->SearchResults.RemoveAll([&](const FOnlineSessionSearchResult& Item){
                    FString Local;
                    return Desired.IsEmpty()||!Item.Session.SessionSettings.Get(FName(TEXT("CITY_LOCAL_ROUND")),Local)||Local!=Desired;
                });
                UE_LOG(LogTemp,Display,TEXT("CITY_MENU_MATCHES %d"),SessionSearch->SearchResults.Num());
            }
#endif
            if (!Success || !SessionSearch || SessionSearch->SearchResults.IsEmpty())
            {
                SessionSearch.Reset();
                if(!UseSteam()){
                    FCityMachineListing Local;
                    const int32 Players=Local.Find(LocalHostPid,LocalHostPort);
                    if(Players>0){
                        FoundSession=FText::Format(LOCTEXT("LocalOccupants","Этот ПК · {0} из 4"),Players);
                        ConnectionStatus=LOCTEXT("LocalFound","Найден город на этом компьютере.");
                        ConnectionPhase=2;
                        UE_LOG(LogTemp,Display,TEXT("CITY_DESKTOP_FOUND port=%d seats=%d"),LocalHostPort,Players);
                        return;
                    }
                }
                ConnectionPhase = 4;
                ConnectionStatus = UseSteam() ? LOCTEXT("SteamSearchEmpty", "Откройте лобби Time Gap на компьютере хоста.")
                                              : LOCTEXT("SearchEmpty", "Повторите поиск или введите IP хоста.");
                return;
            }
            const auto& Match = SessionSearch->SearchResults[0].Session;
            const int32 Total = Match.SessionSettings.NumPublicConnections;
            FoundSession = FText::Format(LOCTEXT("SearchFound", "Город Time Gap · {0} / {1}"),
                Total - Match.NumOpenPublicConnections, Total);
            ConnectionPhase = 2;
            ConnectionStatus = LOCTEXT("Found", "Сессия найдена.");
        }));
    if (!Session->FindSessions(0, SessionSearch.ToSharedRef()))
    {
        Session->ClearOnFindSessionsCompleteDelegate_Handle(SearchHandle);
        SearchHandle.Reset();
        SessionSearch.Reset();
        ConnectionPhase = 4;
        ConnectionStatus = LOCTEXT("SearchFailed", "Поиск сессии завершился ошибкой.");
    }
}

void UCoopGameInstance::JoinFoundLan()
{
    const auto Session = Sessions();
    if(!Session||ConnectionPhase!=2)return;
    if(LocalHostPid){
        FCityMachineListing Local;
        const bool Available=Local.Find(LocalHostPid,LocalHostPort)>0;
        const int32 Port=LocalHostPort;
        LocalHostPid=0;LocalHostPort=0;
        if(!Available){
            ConnectionStatus=LOCTEXT("LocalGone","Состав команды изменился. Обновите список.");
            ConnectionPhase=4;return;
        }
        UE_LOG(LogTemp,Display,TEXT("CITY_DESKTOP_JOIN port=%d"),Port);
        ConnectAddress(FText::FromString(FString::Printf(TEXT("127.0.0.1:%d"),Port)));
        return;
    }
    if(!SessionSearch||SessionSearch->SearchResults.IsEmpty())return;
    UE_LOG(LogTemp,Display,TEXT("CITY_ADVERTISED_JOIN"));
    ConnectionPhase = 3;
    ConnectionStatus = LOCTEXT("Joining", "Входим в город Time Gap.");
    const FOnlineSessionSearchResult Result = SessionSearch->SearchResults[0];
    SessionSearch.Reset();
    JoinHandle = Session->AddOnJoinSessionCompleteDelegate_Handle(FOnJoinSessionCompleteDelegate::CreateWeakLambda(
        this, [this](FName SessionName, EOnJoinSessionCompleteResult::Type Outcome)
        {
            const auto Joined = Sessions();
            if (Joined) Joined->ClearOnJoinSessionCompleteDelegate_Handle(JoinHandle);
            JoinHandle.Reset();
            FString Address;
            if (Outcome == EOnJoinSessionCompleteResult::Success && Joined && Joined->GetResolvedConnectString(SessionName, Address))
            {
                ConnectAddress(FText::FromString(Address));
            }
            else
            {
                ConnectionPhase = 4;
                ConnectionStatus = LOCTEXT("JoinFailed", "Подключение завершилось ошибкой.");
            }
        }));
    if (!Session->JoinSession(0, NAME_GameSession, Result))
    {
        Session->ClearOnJoinSessionCompleteDelegate_Handle(JoinHandle);
        JoinHandle.Reset();
        ConnectionPhase = 4;
        ConnectionStatus = LOCTEXT("JoinFailed", "Подключение завершилось ошибкой.");
    }
}

void UCoopGameInstance::CancelConnection()
{
    if (ConnectionPhase == 3) return;
    const auto Session = Sessions();
    const bool Searching = SearchHandle.IsValid();
    ClearSessionCallbacks();
    if (Session && Searching) Session->CancelFindSessions();
    FoundSession = FText::GetEmpty();
    ConnectionStatus = FText::GetEmpty();
    ConnectionPhase = 0;
}

void UCoopGameInstance::ConnectAddress(const FText& Input)
{
    const FString Address = Input.ToString().TrimStartAndEnd();
    if (Address.IsEmpty())
    {
        ConnectionPhase = 4;
        ConnectionStatus = LOCTEXT("AddressRequired", "Введите IP-адрес хоста.");
        return;
    }
    if (APlayerController* Controller = GetFirstLocalPlayerController())
    {
        ConnectionPhase = 3;
        ConnectionStatus = LOCTEXT("Connecting", "Подключаюсь…");
        Controller->ClientTravel(Address, TRAVEL_Absolute);
    }
}

void UCoopGameInstance::LeaveSession()
{
    if (DestroyHandle.IsValid()) return;
    const auto Session = Sessions();
    ConnectionStatus = FText::GetEmpty();
    ConnectionPhase = 0;
    if (Session && Session->GetNamedSession(NAME_GameSession))
    {
        DestroyHandle = Session->AddOnDestroySessionCompleteDelegate_Handle(FOnDestroySessionCompleteDelegate::CreateWeakLambda(
            this, [this](FName, bool)
            {
                ClearSessionCallbacks();
                UGameplayStatics::OpenLevel(this, FName(Menu));
            }));
        if (Session->DestroySession(NAME_GameSession)) return;
    }
    ClearSessionCallbacks();
    UGameplayStatics::OpenLevel(this, FName(Menu));
}

#undef LOCTEXT_NAMESPACE
