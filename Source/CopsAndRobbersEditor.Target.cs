using UnrealBuildTool;

public class CopsAndRobbersEditorTarget : TargetRules
{
	public CopsAndRobbersEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.AddRange(new string[] { "CopsCore", "CopsAndRobbers" });
	}
}
