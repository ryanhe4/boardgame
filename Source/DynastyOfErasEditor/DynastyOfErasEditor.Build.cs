using UnrealBuildTool;

public class DynastyOfErasEditor : ModuleRules
{
	public DynastyOfErasEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine" });

		PrivateDependencyModuleNames.AddRange(new string[] { "UnrealEd", "DynastyOfEras" });
	}
}
