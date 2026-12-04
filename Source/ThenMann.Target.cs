using UnrealBuildTool;
using System.Collections.Generic;

public class ThenMannTarget : TargetRules
{
	public ThenMannTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("ThenMann");
	}
}
