using UnrealBuildTool;

public class MetropolisTarget : TargetRules
{
	public MetropolisTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.AddRange(new string[] { "GenesisCore", "MetropolisGame" });
	}
}
