using UnrealBuildTool;

public class DataProcessorPlugin : ModuleRules
{
    public DataProcessorPlugin(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;

        PublicDependencyModuleNames.AddRange(new string[]
        {
            "Core",
            "CoreUObject",
            "Engine",
            "DeveloperSettings",
        });

        PrivateDependencyModuleNames.AddRange(new string[]
        {
            "Json",
            "Sockets",
            "Networking",
            "SQLiteCore",
        });
    }
}
