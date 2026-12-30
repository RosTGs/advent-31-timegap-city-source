#pragma once
#if WITH_EDITOR && !UE_BUILD_SHIPPING
#include "CoreMinimal.h"
#include "RenderTimer.h"
#include "DynamicRHI.h"
#include "RHIStats.h"
#include "HAL/PlatformMemory.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

// Costs come from the rendered frame, before any PNG capture. Warm-up is in wall-clock seconds.
struct FCityFrameStudy {
    FString Path,Rows;
    double Start=0,Prev=0,MemorySample=0;
    double UsedMB=0;
    int32 Samples=0;
    FCityFrameStudy(){
        FString Tag;
        if(!FParse::Value(FCommandLine::Get(),TEXT("CityBench="),Tag))return;
        for(TCHAR C:Tag)if(!FChar::IsAlnum(C))return;
        if(Tag.IsEmpty()||Tag.Len()>32)return;
        const FString Folder=FPaths::ProjectDir()/TEXT("Proof/Performance");
        IFileManager::Get().MakeDirectory(*Folder,true);
        Path=Folder/(Tag+TEXT(".csv"));
        Rows=TEXT("scene,elapsed,frame_ms,game_ms,render_ms,gpu_ms,draws,triangles,rss_mb\n");
    }
    void Begin(){
        if(Path.IsEmpty())return;
        Start=Prev=FPlatformTime::Seconds();
        MemorySample=0;Samples=0;
    }
    void Record(const FString& Name){
        if(Path.IsEmpty())return;
        const double Now=FPlatformTime::Seconds();
        const double Dt=Now-Prev;
        Prev=Now;
        if(Now-Start<2.5||Now-Start>=7.8)return;
        if(Now>=MemorySample){
            UsedMB=double(FPlatformMemory::GetStats().UsedPhysical)/1048576.;
            MemorySample=Now+.25;
        }
        Rows+=FString::Printf(TEXT("%s,%.6f,%.4f,%.4f,%.4f,%.4f,%d,%d,%.2f\n"),
            *Name,Now-Start,Dt*1000.,FPlatformTime::ToMilliseconds(GGameThreadTime),
            FPlatformTime::ToMilliseconds(GRenderThreadTime),FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()),
            GNumDrawCallsRHI[0],GNumPrimitivesDrawnRHI[0],UsedMB);
        ++Samples;
    }
    void End(const FString& Name){
        if(Path.IsEmpty())return;
        UE_LOG(LogTemp,Display,TEXT("CITY_FRAME_STUDY %s samples=%d"),*Name,Samples);
        FFileHelper::SaveStringToFile(Rows,*Path,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    }
};
#endif
