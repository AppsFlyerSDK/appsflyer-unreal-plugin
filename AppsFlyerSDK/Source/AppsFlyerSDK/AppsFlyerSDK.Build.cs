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
			// SDK 7: AppsFlyerRPC (Swift) and AppsFlyerLib, dynamic vendor xcframework zips from
			// scripts/fetch-ios-frameworks.sh. UBT unpacks each zip, links the slice for the target
			// and, with bCopyFramework, embeds the framework in <App>.app/Frameworks, where Xcode
			// signs it. Embedding keeps each framework's PrivacyInfo.xcprivacy and vendor signature in
			// the app. AppsFlyerRPC loads AppsFlyerLib through @rpath; /usr/lib/swift resolves inside
			// the SDK and holds the OS Swift libraries.
			PublicAdditionalFrameworks.Add(new Framework("AppsFlyerRPC", "../ThirdParty/iOS/AppsFlyerRPC.xcframework.zip", null, bCopyFramework: true));
			PublicAdditionalFrameworks.Add(new Framework("AppsFlyerLib", "../ThirdParty/iOS/AppsFlyerLib.xcframework.zip", null, bCopyFramework: true));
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