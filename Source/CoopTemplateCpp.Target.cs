using UnrealBuildTool;

public class CoopTemplateCppTarget : TargetRules
{
    public CoopTemplateCppTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.V8;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
        ExtraModuleNames.Add("TimeGapCoop");
    }
}
