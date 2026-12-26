// MetropolisGame: Unreal gameplay layer on top of GenesisCore.
using UnrealBuildTool;

public class MetropolisGame : ModuleRules
{
	public MetropolisGame(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		CppStandard = CppStandardVersion.Cpp20;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput",
			"ChaosVehicles", "PhysicsCore", "Niagara", "DeveloperSettings",
			"Slate", "SlateCore", "RHI", "RenderCore", "ProceduralMeshComponent",
			"GenesisCore"
		});
	}
}
