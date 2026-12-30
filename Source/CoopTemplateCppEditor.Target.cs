using UnrealBuildTool;

public class CoopTemplateCppEditorTarget : TargetRules
{
    public CoopTemplateCppEditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.V8;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
        ExtraModuleNames.Add("TimeGapCoop");
    }
}
