// C++ side of the iOS transport: adapts AppsFlyerUnrealRpcBridge.swift to IRpcTransport, as
// AppsFlyerCocosRpcBridge.mm does in Cocos. All RPC logic lives in the Swift bridge.
//
// Compiled as Objective-C++ (UnrealBuildTool passes -x objective-c++ for .cpp on Apple
// platforms), without ARC.

#include "RpcUnreal/IOS/AppsFlyerIOSTransport.h"

#if PLATFORM_IOS

#include "HAL/CriticalSection.h"
#include "IOS/IOSAppDelegate.h"
#include "Misc/ScopeLock.h"

#import <Foundation/Foundation.h>
#import <UIKit/UIKit.h>
#import <objc/runtime.h>
#include "RpcUnreal/IOS/AppsFlyerRpcSwiftInterop.h"

// The class in AppsFlyerUnrealRpcBridge.swift, declared by hand instead of including the
// UBT-generated AppsFlyerSDK-Swift.h: UE 5.7 UBT never regenerates that header once it exists,
// so a changed Swift API would not compile over an old Intermediate folder. @objc(...) in Swift
// gives the class this runtime name. Keep it in step with the Swift file; AfCheckSwiftBridge
// below catches a mismatch at startup outside Shipping.
NS_ASSUME_NONNULL_BEGIN
@interface AppsFlyerUnrealRpcBridge : NSObject
+ (NSString*)executeRpcBlocking:(NSString*)requestJson;
+ (void)setEventHandler:(void (^)(NSString*))handler;
+ (void)removeEventHandler;
+ (void)handleOpen:(NSURL*)url;
+ (void)continueUserActivity:(NSURL*)url activityType:(NSString*)activityType;
@end
NS_ASSUME_NONNULL_END

namespace
{
	// The Swift event handler has no transport pointer, so the sink lives here.
	FCriticalSection GAfEventSinkMutex;
	std::function<void(const std::string&)> GAfEventSink;

	std::string AfToStd(NSString* Text)
	{
		const char* Utf8 = Text ? [Text UTF8String] : nullptr;
		return Utf8 ? std::string(Utf8) : std::string();
	}

	// UIKit calls this on the main thread for a warm start; for a cold start IOSAppDelegate
	// replays saved links from the game thread. The Swift bridge hops to the main queue itself.
	// Link resolution logs use NSLog with an [AF_DeepLink] prefix: a cold-start link arrives before
	// the engine log is up. Filter the device console on AF_DeepLink.
	void AfOnOpenUrl(UIApplication*, NSURL* Url, NSString*, id)
	{
		NSLog(@"[AF_DeepLink] openURL received: %@", Url.absoluteString);
		if (Url)
		{
			[AppsFlyerUnrealRpcBridge handleOpen:Url];
		}
	}

	// Universal links. A launcher build of the engine compiles IOSAppDelegate's
	// continueUserActivity out (WITH_IOS_UNIVERSAL_LINKS is 0) and has no core delegate for it,
	// so AfUniversalLinksHook below adds the method; on an engine built with the flag on, it
	// wraps the engine's method instead.
#if !UE_BUILD_SHIPPING
	void AfCheckSwiftBridge()
	{
		const SEL Selectors[] = {
			@selector(executeRpcBlocking:),
			@selector(setEventHandler:),
			@selector(removeEventHandler),
			@selector(handleOpen:),
			@selector(continueUserActivity:activityType:),
		};
		for (SEL Selector : Selectors)
		{
			ensureMsgf([AppsFlyerUnrealRpcBridge respondsToSelector:Selector],
			           TEXT("AppsFlyerUnrealRpcBridge (Swift) has no +%s: update the declaration in AppsFlyerIOSTransport.cpp"),
			           UTF8_TO_TCHAR(sel_getName(Selector)));
		}
	}
#endif

	using FAfContinueUserActivityFn = BOOL (*)(id, SEL, UIApplication*, NSUserActivity*, id);
	FAfContinueUserActivityFn GAfPreviousContinueUserActivity = nullptr;

	BOOL AfContinueUserActivity(id Self, SEL Cmd, UIApplication* Application, NSUserActivity* Activity,
	                            id RestorationHandler)
	{
		BOOL bHandled = GAfPreviousContinueUserActivity
			? GAfPreviousContinueUserActivity(Self, Cmd, Application, Activity, RestorationHandler)
			: NO;
		NSLog(@"[AF_DeepLink] continueUserActivity received: type=%@ url=%@", Activity.activityType,
		      Activity.webpageURL.absoluteString);
		if ([Activity.activityType isEqualToString:NSUserActivityTypeBrowsingWeb] && Activity.webpageURL)
		{
			[AppsFlyerUnrealRpcBridge continueUserActivity:Activity.webpageURL activityType:Activity.activityType];
			bHandled = YES;
		}
		return bHandled;
	}
}

// +load runs before main, so the method is in place before UIKit delivers a cold-start universal
// link; the module itself loads too late for that. It lives in this file so the linker keeps it.
@interface AfUniversalLinksHook : NSObject
@end

@implementation AfUniversalLinksHook

+ (void)load
{
	Class DelegateClass = [IOSAppDelegate class];
	SEL Selector = @selector(application:continueUserActivity:restorationHandler:);
	IMP Hook = (IMP)&AfContinueUserActivity;

	// Read before class_addMethod: a superclass implementation still has to run.
	Method Inherited = class_getInstanceMethod(DelegateClass, Selector);
	const char* Types = protocol_getMethodDescription(@protocol(UIApplicationDelegate), Selector, NO, YES).types;
	if (!Types)
	{
		Types = "B@:@@@?";
	}

	if (class_addMethod(DelegateClass, Selector, Hook, Types))
	{
		GAfPreviousContinueUserActivity = Inherited ? (FAfContinueUserActivityFn)method_getImplementation(Inherited) : nullptr;
		NSLog(@"[AF_DeepLink] continueUserActivity hook added to IOSAppDelegate");
	}
	else
	{
		// IOSAppDelegate implements it itself (engine built with WITH_IOS_UNIVERSAL_LINKS=1).
		GAfPreviousContinueUserActivity = (FAfContinueUserActivityFn)method_setImplementation(
			class_getInstanceMethod(DelegateClass, Selector), Hook);
		NSLog(@"[AF_DeepLink] continueUserActivity hook wraps the engine's implementation");
	}
}

@end

FAppsFlyerIOSTransport::FAppsFlyerIOSTransport()
{
#if !UE_BUILD_SHIPPING
	AfCheckSwiftBridge();
#endif
	OpenUrlHandle = FIOSCoreDelegates::OnOpenURL.AddStatic(&AfOnOpenUrl);
}

FAppsFlyerIOSTransport::~FAppsFlyerIOSTransport()
{
	FIOSCoreDelegates::OnOpenURL.Remove(OpenUrlHandle);
	setEventSink(nullptr);
}

AppsFlyerRpc::Platform FAppsFlyerIOSTransport::platform() const
{
	return AppsFlyerRpc::Platform::Ios;
}

bool FAppsFlyerIOSTransport::executeBlocking(const std::string& requestJson, std::string& responseJson,
                                             AppsFlyerRpc::RpcError& error)
{
	@autoreleasepool
	{
		NSString* Request = [NSString stringWithUTF8String:requestJson.c_str()];
		if (!Request)
		{
			error = {AppsFlyerRpc::ErrorCode::kTransportError, "RPC request is not valid UTF-8"};
			return false;
		}
		// The Swift bridge always answers: timeouts and bridge failures come back as error JSON.
		responseJson = AfToStd([AppsFlyerUnrealRpcBridge executeRpcBlocking:Request]);
	}
	if (responseJson.empty())
	{
		error = {AppsFlyerRpc::ErrorCode::kTransportError, "AppsFlyer iOS bridge returned no response"};
		return false;
	}
	return true;
}

void FAppsFlyerIOSTransport::setEventSink(std::function<void(const std::string& eventJson)> sink)
{
	FScopeLock Lock(&GAfEventSinkMutex);
	GAfEventSink = std::move(sink);
}

void FAppsFlyerIOSTransport::AttachEventSink()
{
	[AppsFlyerUnrealRpcBridge setEventHandler:^(NSString* EventJson) {
		@autoreleasepool
		{
			const std::string Event = AfToStd(EventJson);
			if (Event.empty())
			{
				return;
			}
			std::function<void(const std::string&)> Sink;
			{
				FScopeLock Lock(&GAfEventSinkMutex);
				Sink = GAfEventSink;
			}
			if (Sink)
			{
				Sink(Event);
			}
		}
	}];
}

void FAppsFlyerIOSTransport::DetachEventSink()
{
	[AppsFlyerUnrealRpcBridge removeEventHandler];
}

#endif // PLATFORM_IOS
