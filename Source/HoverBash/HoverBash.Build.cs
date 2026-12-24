using UnrealBuildTool;

public class HoverBash : ModuleRules
{
    public HoverBash(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

        PublicDependencyModuleNames.AddRange(new string[] {
            "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput",
            "ProceduralMeshComponent", "PhysicsCore", "Slate", "SlateCore"
        });

        PrivateDependencyModuleNames.AddRange(new string[] { });
    }
}