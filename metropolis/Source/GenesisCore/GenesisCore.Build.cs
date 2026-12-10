// GenesisCore: engine-independent simulation kernel (time, sun, weather, traffic signals,
// transit timetables, population, economy, save format, graphics profiles, district layout).
using UnrealBuildTool;

public class GenesisCore : ModuleRules
{
	public GenesisCore(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		CppStandard = CppStandardVersion.Cpp20;
		// The kernel uses only the C++ standard library; Core is needed for the module boilerplate.
		PublicDependencyModuleNames.AddRange(new string[] { "Core" });
		// Same code is compiled standalone with -fno-exceptions -fno-rtti -Wshadow -Werror (Tests/Core).
		bEnableExceptions = false;
		bUseRTTI = false;
	}
}
