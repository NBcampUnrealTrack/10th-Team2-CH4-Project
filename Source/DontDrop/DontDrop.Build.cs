// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class DontDrop : ModuleRules
{
	public DontDrop(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Niagara",
            "ProceduralMeshComponent",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"AssetRegistry",
			"AIModule",
			"StateTreeModule",
			"GameplayStateTreeModule",
			"UMG",
			"Slate",
            "SlateCore",
            "AdvancedSessions",       // AdvancedFriendsGameInstance
			"OnlineSubsystem",
			"OnlineSubsystemUtils",    // FBlueprintSessionResult
            "MediaAssets",
    });

        PrivateDependencyModuleNames.AddRange(new string[] { "AssetRegistry", "CoreOnline", "LevelSequence", "MovieScene", "DeveloperSettings" });
		if (Target.bBuildEditor)
		{
			PrivateDependencyModuleNames.Add("UnrealEd");
		}

		PublicIncludePaths.AddRange(new string[] {
			"DontDrop",
			"DontDrop/Variant_Platforming",
			"DontDrop/Variant_Platforming/Animation",
			"DontDrop/Variant_Combat",
			"DontDrop/Variant_Combat/AI",
			"DontDrop/Variant_Combat/Animation",
			"DontDrop/Variant_Combat/Gameplay",
			"DontDrop/Variant_Combat/Interfaces",
			"DontDrop/Variant_Combat/UI",
			"DontDrop/Variant_SideScrolling",
			"DontDrop/Variant_SideScrolling/AI",
			"DontDrop/Variant_SideScrolling/Gameplay",
			"DontDrop/Variant_SideScrolling/Interfaces",
			"DontDrop/Variant_SideScrolling/UI"
		});

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });

		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
