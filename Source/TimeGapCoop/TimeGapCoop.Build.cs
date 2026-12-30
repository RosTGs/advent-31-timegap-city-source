using UnrealBuildTool;

public class TimeGapCoop : ModuleRules
{
    public TimeGapCoop(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PrivateDependencyModuleNames.AddRange(new[] { "OnlineSubsystem", "OnlineSubsystemUtils", "Voice", "AudioMixer", "ImageWrapper", "ImageCore", "AnimGraphRuntime", "RHI", "RenderCore", "Slate", "SlateCore" });
        if (Target.bBuildEditor)
        {
            PrivateDependencyModuleNames.AddRange(new[] { "EditorConfig", "EditorSubsystem", "UnrealEd" });
        }
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "InputCore", "UMG" });
    }
}
