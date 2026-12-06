using UnrealBuildTool;

public class ProjectNightfallEditorTarget : TargetRules
{
    public ProjectNightfallEditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("NightfallNative");
    }
}
