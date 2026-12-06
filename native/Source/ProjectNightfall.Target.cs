using UnrealBuildTool;
using System.Collections.Generic;

public class ProjectNightfallTarget : TargetRules
{
    public ProjectNightfallTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("NightfallNative");
    }
}
