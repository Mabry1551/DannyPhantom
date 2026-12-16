using UnrealBuildTool;

public class DannyPhantomEditor : ModuleRules
{
	public DannyPhantomEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine" });
		PrivateDependencyModuleNames.AddRange(new string[] { "UnrealEd", "BlueprintGraph", "Kismet", "DannyPhantom", "UMG", "UMGEditor", "SlateCore", "Landscape", "Niagara", "NiagaraEditor", "AssetTools" });
	}
}
