using UnrealBuildTool;

public class DannyPhantom : ModuleRules
{
	public DannyPhantom(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		// Several .cpp files share private helper names (HealthStat, ReadBool, EnemyTag ...), which collide
		// when Unreal bundles files together on a clean build. Compile each file on its own.
		bUseUnity = false;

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
			"Json",
			"EngineSettings"
		});

		PublicIncludePaths.Add("DannyPhantom");
	}
}
