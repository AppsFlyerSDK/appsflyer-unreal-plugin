// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class Demo : ModuleRules
{
	public Demo(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
	
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "UMG", "AppsFlyerSDK" });

		PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore", "Json" });

		if (Target.Platform == UnrealTargetPlatform.IOS)
		{
			// ATT prompt before the SDK start (DemoAppsFlyerStart.cpp).
			PublicFrameworks.Add("AppTrackingTransparency");
			// FIOSCoreDelegates::OnOpenURL: the QA auto-run forwards a -deepLinkURL launch argument.
			PrivateDependencyModuleNames.Add("ApplicationCore");
		}

		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
