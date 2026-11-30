using UnrealBuildTool;
public class AST_PWGv3 : ModuleRules
{
    public AST_PWGv3(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine" });
        if (Target.Platform == UnrealTargetPlatform.Win64) PublicSystemLibraries.Add("bcrypt.lib");
        PrivateDependencyModuleNames.AddRange(new[] { "Mover", "GameplayTags", "EnhancedInput", "Json", "InputCore", "RHI" });
    }
}
