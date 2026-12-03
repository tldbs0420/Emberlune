// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class Emberlune : ModuleRules
{
	public Emberlune(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
	
		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"GameplayTags",
			"DeveloperSettings",
			"AIModule",
			"NavigationSystem",
			"UMG",
			"Slate",
			"SlateCore",
			"CommonUI",
			"CommonInput",
			"MoviePlayer",
			"PhysicsCore",
			"Landscape"
		});

		PrivateDependencyModuleNames.AddRange(new string[] {  });

		// Slate UI를 쓸 때 주석 해제
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });
		
		// 온라인 기능을 쓸 때 주석 해제
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// OnlineSubsystemSteam을 쓰려면 uproject의 plugins 항목에 Enabled = true로 추가
	}
}
