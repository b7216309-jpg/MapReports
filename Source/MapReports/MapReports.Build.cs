using UnrealBuildTool;

public class MapReports : ModuleRules
{
    public MapReports(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PrivateDependencyModuleNames.AddRange(new[] {
            "Core", "CoreUObject", "Engine", "InputCore", "Slate", "SlateCore",
            "UnrealEd", "LevelEditor", "ToolMenus", "Json", "ApplicationCore", "RenderCore", "RHI"
        });
    }
}
