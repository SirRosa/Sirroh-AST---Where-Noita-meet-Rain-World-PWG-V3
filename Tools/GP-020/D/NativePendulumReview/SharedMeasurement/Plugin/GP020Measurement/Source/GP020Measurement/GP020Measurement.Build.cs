using UnrealBuildTool;
public class GP020Measurement : ModuleRules
{
    public GP020Measurement(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine" });
        PrivateDependencyModuleNames.AddRange(new[] { "PhysicsCore", "Chaos", "GameplayDebugger", "Json" });
        // No AST_PWGv3, Python, gameplay or editor input dependency.
    }
}
