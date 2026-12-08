using UnrealBuildTool;
using System.Collections.Generic;

public class DannyPhantomEditorTarget : TargetRules
{
	public DannyPhantomEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.V7;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_8;
		ExtraModuleNames.Add("DannyPhantom");
		ExtraModuleNames.Add("DannyPhantomEditor");
	}
}
