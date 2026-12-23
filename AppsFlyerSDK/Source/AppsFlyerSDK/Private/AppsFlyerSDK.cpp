// Copyright 1998-2018 Epic Games, Inc. All Rights Reserved.

#include "AppsFlyerSDK.h"

#include "RpcUnreal/AppsFlyerRpcUnreal.h"

DEFINE_LOG_CATEGORY(LogAppsFlyerSDK);


/**
 * Module implementation boilerplate for regular modules.
 *
 * This macro is used to expose a module's main class to the rest of the engine.
 * You must use this macro in one of your modules C++ modules, in order for the 'InitializeModule'
 * function to be declared in such a way that the engine can find it. Also, this macro will handle
 * the case where a module is statically linked with the engine instead of dynamically loaded.
 *
 * This macro is intended for modules that do NOT contain gameplay code.
 * If your module does contain game classes, use IMPLEMENT_GAME_MODULE instead.
 *
 * Usage:   IMPLEMENT_MODULE(<My Module Class>, <Module name string>)
 */
IMPLEMENT_MODULE(FAppsFlyerSDK, AppsFlyerSDK)

void FAppsFlyerSDK::StartupModule()
{
    // SDK 7 RPC client: JNI transport on Android, Swift bridge on iOS, stub transport elsewhere.
    // The plugin does not start the SDK: the game registers its listeners and calls init and start.
    AppsFlyerRpcUnreal::Startup();
}

void FAppsFlyerSDK::ShutdownModule()
{
    AppsFlyerRpcUnreal::Shutdown();
    UE_LOG(LogAppsFlyerSDK, Warning, TEXT("AppsFlyerSDK stopped"));
}

