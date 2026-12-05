using UnrealBuildTool;

public class ThenMann : ModuleRules
{
	public ThenMann(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		// Allow includes like "Characters/TMCharacter.h" relative to the module root.
		PublicIncludePaths.Add(ModuleDirectory);

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "UMG", "Slate", "SlateCore",
			"ChaosVehicles", "PhysicsCore", "Json", "ProceduralMeshComponent", "MediaAssets"
		});
	}
}
