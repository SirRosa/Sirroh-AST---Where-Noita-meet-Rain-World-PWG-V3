using UnrealBuildTool;
public class CP06Oracle : ModuleRules
{
    public CP06Oracle(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PrivateDependencyModuleNames.AddRange(new string[] {"Core","CoreUObject","Engine","IKRig","UnrealEd"});
    }
}
