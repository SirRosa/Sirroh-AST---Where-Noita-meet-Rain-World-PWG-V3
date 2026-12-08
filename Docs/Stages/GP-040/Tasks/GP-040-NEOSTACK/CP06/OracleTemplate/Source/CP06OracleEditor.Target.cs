using UnrealBuildTool;
using System.Collections.Generic;
public class CP06OracleEditorTarget : TargetRules
{
    public CP06OracleEditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("CP06Oracle");
    }
}
