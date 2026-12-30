#include "CrewBook.h"
#include "Facility.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Crc.h"
#include "Misc/Paths.h"

namespace {
enum { Practice=0,NewBook=1,Resumed=2,Verified=3,Backup=4,Protected=5,Failed=6 };
FString BookName(const AFacilityState* S){
    if(!S->HasAuthority()||S->GetNetMode()==NM_DedicatedServer)return {};
#if WITH_EDITOR && !UE_BUILD_SHIPPING
    const TCHAR* Args=FCommandLine::Get();
    if(S->GetWorld()->WorldType==EWorldType::PIE||FParse::Param(Args,TEXT("CitySuite"))){
        FString Test=FPlatformMisc::GetEnvironmentVariable(TEXT("CITY_JOURNAL_TEST"));
        if(Test.Len()>=5&&Test.Len()<=32&&Test.StartsWith(TEXT("Trial"))){
            for(TCHAR Letter:Test)if(!FChar::IsAlnum(Letter))return {};
            return TEXT("CityQA_")+Test;
        }
        return {};
    }
    for(const auto* Param:{TEXT("CityWalk"),TEXT("CityRide"),TEXT("CitySmoke"),TEXT("CityScene"),TEXT("CityTour"),TEXT("ArcCheck"),TEXT("ArcPair"),TEXT("ArcTour"),TEXT("ArcMenu"),TEXT("CityMenuHost"),TEXT("CityMenuGuest")})
        if(FParse::Param(Args,Param))return {};
#endif
    return TEXT("TimeGapCity_Team");
}
FString Slot(const FString& Root,int N){return Root+(N?TEXT("_B"):TEXT("_A"));}
bool Valid(const UCrewBook* Book,const UFacilityCatalog* Library,uint64& Bits){
    Bits=0;
    if(!Book||!Library||Book->Version<1||Book->Version>2||Book->Revision<=0||Book->Revision>=MAX_int64-1)return false;
    if(Book->Tokens<0||Book->Tokens>999999999||Book->BestLoad<0||Book->BestLoad>3||Book->Upgrades<0||Book->Upgrades>3||Book->Deliveries<0||Book->Deliveries>10000000||Book->Showcase<0||Book->Showcase>3)return false;
    for(const FString& Code:Book->Addresses){
        const auto* Room=Library->Bays.FindByPredicate([&](const FFacilityBay& R){return R.Code==Code;});
        if(!Room||Room->Number<1||Room->Number>46)return false;
        const uint64 Bit=uint64(1)<<(Room->Number-1);
        if(Bit&Bits)return false;
        Bits|=Bit;
    }
    if(Book->Version==2&&Book->Showcase>=AFacilityState::FleetChoices(Book->Tokens))return false;
    if(Book->Upgrades&&!(Bits&(uint64(1)<<24)))return false;
    if(Book->BestLoad&&!(Bits&(uint64(1)<<22)))return false;
    return true;
}
bool Match(const UCrewBook* L,const UCrewBook* R){
    return L&&R&&L->Version==R->Version&&L->Addresses==R->Addresses&&L->Tokens==R->Tokens&&L->BestLoad==R->BestLoad
        &&L->Upgrades==R->Upgrades&&L->Deliveries==R->Deliveries&&L->Lighthouse==R->Lighthouse&&L->Showcase==R->Showcase;
}
// The CRC protects the local file against interrupted writes and bit errors before object deserialization.
constexpr uint8 CrewEnd[]={'T','G','C','J'};
bool Record(UCrewBook* Book,const FString& Label){
    TArray<uint8> Data;
    if(!UGameplayStatics::SaveGameToMemory(Book,Data)||Data.Num()>65528)return false;
    const uint32 Check=FCrc::MemCrc32(Data.GetData(),Data.Num());
    for(int I=0;I<4;I++)Data.Add(uint8(Check>>(8*I)));
    Data.Append(CrewEnd,4);
    return UGameplayStatics::SaveDataToSlot(Data,Label,0);
}
UCrewBook* Read(const FString& Label){
    const auto Path=FPaths::ProjectSavedDir()/TEXT("SaveGames")/(Label+TEXT(".sav"));
    const auto Bytes=IFileManager::Get().FileSize(*Path);
    if(Bytes<48||Bytes>65536)return nullptr;
    TArray<uint8> Data;
    if(!UGameplayStatics::LoadDataFromSlot(Data,Label,0)||Data.Num()!=Bytes)return nullptr;
    if(FMemory::Memcmp(Data.GetData()+Data.Num()-4,CrewEnd,4)!=0)return nullptr;
    const int32 Count=Data.Num()-8;
    uint32 Stamp=0;
    for(int I=0;I<4;I++)Stamp|=uint32(Data[Count+I])<<(8*I);
    if(Stamp!=FCrc::MemCrc32(Data.GetData(),Count))return nullptr;
    Data.SetNum(Count,EAllowShrinking::No);
    return Cast<UCrewBook>(UGameplayStatics::LoadGameFromMemory(Data));
}
}

int32 AFacilityState::NextChallenge(int32 StartingAt)const{
    int32 First=FMath::Clamp(StartingAt,2,46);
    for(int j=0;j<45;j++){
        const int32 K=(First-2+j)%45+2;
        if((Completed&(uint64(1)<<(K-1)))==0)return K;
    }
    return 1;
}
void AFacilityState::EnteredCity(){
    if(!HasAuthority())return;
    Completed|=1;StoreCrew();
}
void AFacilityState::LoadCrew(){
    if(!HasAuthority()||!Library||RecentBook)return;
    JournalName=BookName(this);
    if(JournalName.IsEmpty())return;
    bool Future=false,Found=false,Fault=false;
    uint64 BestBits=0;
    for(int J=0;J<2;J++){
        const auto Path=Slot(JournalName,J);
        if(!UGameplayStatics::DoesSaveGameExist(Path,0))continue;
        Found=true;
        auto* Book=Read(Path);
        if(Book&&Book->Version>2){Future=true;continue;}
        uint64 Bits=0;
        if(!Valid(Book,Library,Bits)){Fault=true;continue;}
        if(Book->Revision>Revision){RecentBook=Book;Revision=Book->Revision;LatestSlot=J;BestBits=Bits;}
    }
    if(RecentBook){
        Completed=BestBits;
        Earnings=RecentBook->Tokens;
        Improvements=RecentBook->Upgrades;
        BestCargo=RecentBook->BestLoad;
        // Version 1 covers the main rooms. Version 2 adds the lighthouse, local delivery book and showroom.
        Mail.Count=RecentBook->Version>=2?RecentBook->Deliveries:0;
        Beacon.Paid=RecentBook->Version>=2&&RecentBook->Lighthouse;
        Showcase=RecentBook->Version>=2?RecentBook->Showcase:0;
        Target=NextChallenge(2);
        JournalState=Fault?Backup:Resumed;
    }else JournalState=NewBook;
    if(Future||(Found&&!RecentBook))JournalState=Protected;
    ForceNetUpdate();
    UE_LOG(LogTemp,Display,TEXT("CITY_JOURNAL open=%d rev=%lld active=%d done=%llu tokens=%d upgrades=%d cargo=%d posts=%d beacon=%d display=%d"),
        JournalState,Revision,LatestSlot,Completed,Earnings,Improvements,BestCargo,Mail.Count,Beacon.Paid,Showcase);
}
void AFacilityState::StoreCrew(){
    if(!HasAuthority()||!Library||JournalName.IsEmpty()||JournalState==Protected)return;
    auto* Book=NewObject<UCrewBook>(this);
    for(const auto& Room:Library->Bays)if(Room.Number>=1&&Room.Number<=46&&(Completed&(uint64(1)<<(Room.Number-1))))Book->Addresses.Add(Room.Code);
    Book->Addresses.Sort();
    Book->Version=2;
    Book->Tokens=Earnings;Book->BestLoad=BestCargo;Book->Upgrades=Improvements;
    Book->Deliveries=Mail.Count;Book->Lighthouse=Beacon.Paid;Book->Showcase=Showcase;
    if(Match(RecentBook,Book)&&JournalState!=Backup&&JournalState!=Failed)return;
    Book->Revision=Revision+1;
    const int Next=LatestSlot==0?1:0;
    const FString Label=Slot(JournalName,Next);
    uint64 Bits=0;
    bool Ready=Valid(Book,Library,Bits)&&Bits==Completed;
    // Retain the last verified snapshot. Two simultaneously running hosts keep independent runtime state.
    if(Ready){
        for(int I=0;I<2;I++){
            const auto F=Slot(JournalName,I);
            if(!UGameplayStatics::DoesSaveGameExist(F,0))continue;
            auto* Remote=Read(F);
            if(Remote&&(Remote->Version>Book->Version||Remote->Revision>Revision||(Remote->Revision==Revision&&RecentBook&&!Match(RecentBook,Remote)))){
                JournalState=Protected;ForceNetUpdate();UE_LOG(LogTemp,Warning,TEXT("CITY_JOURNAL newer owner, progress remains in this session"));return;
            }
        }
    }
    Ready=Ready&&Record(Book,Label);
    auto* Check=Ready?Read(Label):nullptr;
    if(Check&&Match(Check,Book)&&Check->Revision==Book->Revision&&Valid(Check,Library,Bits)&&Bits==Completed){
        JournalState=Verified;LatestSlot=Next;Revision=Book->Revision;RecentBook=Book;
        UE_LOG(LogTemp,Display,TEXT("CITY_JOURNAL saved=%d rev=%lld slot=%d done=%llu tokens=%d upgrades=%d cargo=%d posts=%d beacon=%d display=%d"),
            JournalState,Revision,LatestSlot,Completed,Earnings,Improvements,BestCargo,Mail.Count,Beacon.Paid,Showcase);
    }else{
        JournalState=Failed;
        UE_LOG(LogTemp,Warning,TEXT("CITY_JOURNAL save deferred rev=%lld slot=%d"),Revision,Next);
    }
    ForceNetUpdate();
}
