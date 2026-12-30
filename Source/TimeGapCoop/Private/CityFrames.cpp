#include "CityFrames.h"
#if WITH_EDITOR && !UE_BUILD_SHIPPING
#include "Engine/GameViewportClient.h"
#include "UnrealClient.h"
#include "ImageCore.h"
#include "IImageWrapperModule.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "Async/Async.h"

namespace CityFrames {
    static FString Pending;
    static FDelegateHandle Hook;
    static TArray<TFuture<bool>> Encoders;
    static IImageWrapperModule* Codec=nullptr;
    static void Collect(bool Wait){
        for(int I=Encoders.Num()-1;I>=0;--I){
            if(!Wait&&!Encoders[I].IsReady())continue;
            if(!Encoders[I].Get())UE_LOG(LogTemp,Error,TEXT("CITY_FRAME_WRITE_FAILED"));
            Encoders.RemoveAtSwap(I);
        }
    }
    static void OnFrame(int32 W,int32 H,const TArray<FColor>& Frame){
        if(Pending.IsEmpty()||Frame.Num()!=W*H)return;
        Collect(Encoders.Num()>=12);
        UE_LOG(LogTemp,Display,TEXT("CITY_RAW_FRAME %s %d %d"),*FPaths::GetBaseFilename(Pending),W,H);
        Encoders.Emplace(Async(EAsyncExecution::ThreadPool,[File=Pending,Pixels=Frame,W,H](){
            TArray64<uint8> Bytes;
            const FImageView View(Pixels.GetData(),W,H);
            const bool Still=File.EndsWith(TEXT(".png"));
            const auto Name=FPaths::GetCleanFilename(File);
            const int Quality=Name.StartsWith(TEXT("Bus"))?93:Name.StartsWith(TEXT("Bay"))?95:97;
            return Codec->CompressImage(Bytes,Still?EImageFormat::PNG:EImageFormat::JPEG,View,Still?0:Quality)&&FFileHelper::SaveArrayToFile(Bytes,*File);
        }));
        Pending.Reset();
    }
    void Capture(const FString& Name,bool IncludeHUD,bool Still){
        if(!Hook.IsValid()){
            Codec=&FModuleManager::LoadModuleChecked<IImageWrapperModule>(TEXT("ImageWrapper"));
            Hook=UGameViewportClient::OnScreenshotCaptured().AddStatic(&OnFrame);
        }
        if(!Pending.IsEmpty())UE_LOG(LogTemp,Warning,TEXT("CITY_FRAME_PENDING %s"),*Pending);
        Pending=FPaths::ChangeExtension(Name,Still?TEXT("png"):TEXT("jpg"));
        FScreenshotRequest::RequestScreenshot(Name,IncludeHUD,false);
    }
    void Flush(){
        Collect(true);
        if(Hook.IsValid()){
            UGameViewportClient::OnScreenshotCaptured().Remove(Hook);
            Hook.Reset();
        }
    }
}
#endif
