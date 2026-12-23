using UnrealBuildTool;

public class CopsCore : ModuleRules
{
	public CopsCore(ReadOnlyTargetRules Target) : base(Target)
	{
		// Compile each file on its own, so a missing #include shows up here
		// the same way it does in the standalone test build.
		PCHUsage = PCHUsageMode.NoPCHs;
		bUseUnity = false;

		// Needed only by CopsCoreModule.cpp.
		PrivateDependencyModuleNames.Add("Core");

		// See CoreApi.h.
		if (Target.LinkType != TargetLinkType.Monolithic)
		{
			PublicDefinitions.Add("COPSCORE_SHARED=1");
			PrivateDefinitions.Add("COPSCORE_BUILDING=1");
		}
	}
}
