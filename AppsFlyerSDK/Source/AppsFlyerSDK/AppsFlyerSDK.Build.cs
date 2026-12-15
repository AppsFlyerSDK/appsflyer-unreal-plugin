// Copyright 1998-2018 Epic Games, Inc. All Rights Reserved.

using System.IO;
using System;

namespace UnrealBuildTool.Rules
{
public class AppsFlyerSDK : ModuleRules
{
	public AppsFlyerSDK(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		MinFilesUsingPrecompiledHeaderOverride = 1;

		PrivateIncludePaths.Add("AppsFlyerSDK/Private");

		PublicDependencyModuleNames.AddRange(new string[] { "Engine", "Core", "CoreUObject", "Projects" });
		// SDK 7: public generated headers use FJsonObject (Dom/JsonObject.h).
		PublicDependencyModuleNames.Add("Json");
		PrivateIncludePathModuleNames.AddRange(new string[] { "Settings" });

		if (Target.Platform == UnrealTargetPlatform.IOS)
		{
			// SDK 7: AppsFlyerRPC (Swift, static) and AppsFlyerLib-Static, as vendor xcframework zips.
			// scripts/fetch-ios-frameworks.sh downloads them; UBT unpacks each zip and links the
			// slice for the target. The iOS toolchain already adds the Swift runtime search path;
			// /usr/lib/swift resolves inside the SDK and holds the OS Swift libraries.
			PublicAdditionalFrameworks.Add(new Framework("AppsFlyerRPC", "../ThirdParty/iOS/AppsFlyerRPC.xcframework.zip"));
			PublicAdditionalFrameworks.Add(new Framework("AppsFlyerLib", "../ThirdParty/iOS/AppsFlyerLib.xcframework.zip"));
			PublicSystemLibraryPaths.Add("/usr/lib/swift");
			// FIOSCoreDelegates::OnOpenURL for deep links.
			PrivateDependencyModuleNames.Add("ApplicationCore");
			// Private/RpcUnreal/IOS/AppsFlyerUnrealRpcBridge.swift sees AppsFlyerRPCBridge through
			// this header. C++ declares the Swift class by hand (AppsFlyerIOSTransport.cpp) rather
			// than including the UBT-generated AppsFlyerSDK-Swift.h, which UE 5.7 never regenerates.
			SwiftInteropHeader = Path.Combine(ModuleDirectory, "Private/RpcUnreal/IOS/AppsFlyerRpcSwiftInterop.h");

			PublicFrameworks.AddRange(
				new string[]
				{
					"AdSupport",
					"AdServices",
					"AppTrackingTransparency",
					"CoreTelephony",
					"Security",
					"StoreKit",
					"SystemConfiguration",
					"CFNetwork"
				}
			);

			// Unreal Plugin Language
			string PluginPath = Utils.MakePathRelativeTo(ModuleDirectory, Target.RelativeEnginePath);
			AdditionalPropertiesForReceipt.Add("IOSPlugin", Path.Combine(PluginPath, "AppsFlyer_UPL_IOS.xml"));
		}
		else if (Target.Platform == UnrealTargetPlatform.Android)
		{
			// Unreal Plugin Language
			string PluginPath = Utils.MakePathRelativeTo(ModuleDirectory, Target.RelativeEnginePath);
			AdditionalPropertiesForReceipt.Add("AndroidPlugin", System.IO.Path.Combine(PluginPath, "AppsFlyer_UPL_Android.xml"));
			// JNI
			PublicIncludePathModuleNames.Add("Launch");
		}
	}
}
}