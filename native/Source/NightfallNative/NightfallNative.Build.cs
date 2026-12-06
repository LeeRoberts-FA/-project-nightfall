using System.IO;
using UnrealBuildTool;

public class NightfallNative : ModuleRules
{
    public NightfallNative(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput" });
        PrivateDependencyModuleNames.AddRange(new[] { "AIModule", "Json", "RHI" });

        string Plugins = Path.Combine(ModuleDirectory, "..", "..", "Plugins");
        bool WithDlss = Target.Platform == UnrealTargetPlatform.Win64 && Target.Type != TargetType.Server
            && File.Exists(Path.Combine(Plugins, "DLSS", "DLSS.uplugin"))
            && File.Exists(Path.Combine(Plugins, "StreamlineNGXCommon", "StreamlineNGXCommon.uplugin"));
        PrivateDefinitions.Add("NIGHTFALL_WITH_DLSS=" + (WithDlss ? "1" : "0"));
        if (WithDlss)
        {
            PrivateDependencyModuleNames.Add("DLSSBlueprint");
        }
    }
}
