using UnrealBuildTool;

public class DannyPhantom : ModuleRules
{
	public DannyPhantom(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"AIModule",
			"GameplayTasks",
			"NavigationSystem",
			"UMG",
			"Slate",
			"SlateCore",
			"Niagara",
			"LevelSequence",
			"MovieScene",
			"AssetRegistry",
			"Json"
		});

		PublicIncludePaths.Add("DannyPhantom");
	}
}
