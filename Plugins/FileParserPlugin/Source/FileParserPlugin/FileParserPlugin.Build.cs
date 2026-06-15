using UnrealBuildTool;

public class FileParserPlugin : ModuleRules
{
    public FileParserPlugin(ReadOnlyTargetRules Target) : base(Target)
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
            "XmlParser",
            "Json",
            "Sockets",
            "Networking",
        });
    }
}
