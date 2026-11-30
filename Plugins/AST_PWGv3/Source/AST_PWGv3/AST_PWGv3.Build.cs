using UnrealBuildTool;
using System.IO;
public class AST_PWGv3 : ModuleRules
{
    public AST_PWGv3(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine" });
        if (Target.Platform == UnrealTargetPlatform.Win64) PublicSystemLibraries.Add("bcrypt.lib");
        // Optional locally built, pinned MIT dependency. Never auto-download or
        // change shared engine/project config during UBT. K-only builds remain valid.
        string BoxRoot = Path.Combine(ModuleDirectory, "..", "ThirdParty", "Box2D-3.1.1");
        string BoxLib = Path.Combine(BoxRoot, "lib", "Win64", "box2d.lib");
        bool WithBox = Target.Platform == UnrealTargetPlatform.Win64 &&
            File.Exists(BoxLib) && File.Exists(Path.Combine(BoxRoot, "include", "box2d", "collision.h")) &&
            File.Exists(Path.Combine(BoxRoot, "LICENSE.txt"));
        PrivateDefinitions.Add("PWGV3_WITH_BOX2D=" + (WithBox ? "1" : "0"));
        if (WithBox)
        {
            PublicSystemIncludePaths.Add(Path.Combine(BoxRoot, "include"));
            PublicAdditionalLibraries.Add(BoxLib);
        }
        PrivateDependencyModuleNames.AddRange(new[] { "Mover", "GameplayTags", "EnhancedInput", "Json", "InputCore", "RHI" });
        if (Target.bBuildEditor && Target.Platform == UnrealTargetPlatform.Win64)
            PrivateDependencyModuleNames.AddRange(new[] { "ApplicationCore", "Slate", "SlateCore", "RenderCore" });
    }
}
