using UnrealBuildTool;
using System.IO;
using System;
public class AST_PWGv3 : ModuleRules
{
    public AST_PWGv3(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine" });
        if (Target.Platform == UnrealTargetPlatform.Win64) PublicSystemLibraries.AddRange(new[] { "bcrypt.lib", "advapi32.lib", "runtimeobject.lib", "wtsapi32.lib", "user32.lib" });
        // Optional locally built, pinned MIT dependency. Never auto-download or
        // change shared engine/project config during UBT. K-only builds remain valid.
        // The GP040 branch requires the pinned 3.2.0 native implementation (CP70 compile guard).
        // Keep explicit legacy selection available, but never silently build the obsolete default
        // after UBT regenerates its cached rules due to a new source file.
        string Selection = Environment.GetEnvironmentVariable("PWGV3_BOX2D_VERSION") ?? "3.2.0";
        Console.WriteLine("AST_PWGv3: Box2D selection " + Selection);
        if (Selection != "3.1.1" && Selection != "3.2.0") throw new BuildException("Invalid PWGV3_BOX2D_VERSION");
        bool Select32 = Selection == "3.2.0";
        string BoxRoot = Path.Combine(ModuleDirectory, "..", "ThirdParty", "Box2D-" + Selection);
        string BoxLib = Path.Combine(BoxRoot, "lib", "Win64", "box2d.lib");
        bool WithBox = Target.Platform == UnrealTargetPlatform.Win64 &&
            File.Exists(BoxLib) && File.Exists(Path.Combine(BoxRoot, "include", "box2d", "collision.h")) &&
            File.Exists(Path.Combine(BoxRoot, "LICENSE.txt"));
        if (Select32 && (!WithBox || !File.Exists(Path.Combine(BoxRoot,"PIN.txt")) ||
            File.ReadAllText(Path.Combine(BoxRoot,"PIN.txt")).Trim() != "178495ba35695aefe9c321e569d2277f06db3b90"))
            throw new BuildException("Explicit Box2D 3.2 selection requires the verified separate Win64 library");
        PrivateDefinitions.Add("PWGV3_WITH_BOX2D=" + (WithBox && !Select32 ? "1" : "0"));
        PrivateDefinitions.Add("PWGV3_WITH_BOX2D32=" + (WithBox && Select32 ? "1" : "0"));
        if (Select32) { CppStandard = CppStandardVersion.Cpp20; bEnableExceptions = true; PrivateDependencyModuleNames.AddRange(new[] { "NetworkPrediction", "RenderCore", "NetCore", "PhysicsCore", "Chaos", "Niagara", "MeshDescription", "StaticMeshDescription", "MeshConversion" }); }
        if (WithBox)
        {
            PublicSystemIncludePaths.Add(Path.Combine(BoxRoot, "include"));
            PublicAdditionalLibraries.Add(BoxLib);
        }
        PrivateDependencyModuleNames.AddRange(new[] { "Mover", "GameplayTags", "EnhancedInput", "Json", "Sockets", "InputCore", "RHI", "MotionWarping", "Chooser", "PoseSearch" });
    }
}
