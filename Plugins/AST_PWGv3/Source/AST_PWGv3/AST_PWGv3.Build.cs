using UnrealBuildTool;
public class AST_PWGv3 : ModuleRules
{
    public AST_PWGv3(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine" });
        PrivateDependencyModuleNames.AddRange(new[] { "Mover", "EnhancedInput", "Json", "InputCore" });
    }
}
