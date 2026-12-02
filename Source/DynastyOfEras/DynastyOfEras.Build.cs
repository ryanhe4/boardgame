using UnrealBuildTool;

public class DynastyOfEras : ModuleRules
{
	public DynastyOfEras(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "GameplayAbilities", "GameplayTags", "GameplayTasks", "UMG" });

		PrivateDependencyModuleNames.AddRange(new string[] { "EngineSettings", "Niagara", "OnlineSubsystem", "OnlineSubsystemUtils", "Slate", "SlateCore" });
	}
}
