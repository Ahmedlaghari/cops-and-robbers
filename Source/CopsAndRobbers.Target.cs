using UnrealBuildTool;

public class CopsAndRobbersTarget : TargetRules
{
	public CopsAndRobbersTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.AddRange(new string[] { "CopsCore", "CopsAndRobbers" });
	}
}
