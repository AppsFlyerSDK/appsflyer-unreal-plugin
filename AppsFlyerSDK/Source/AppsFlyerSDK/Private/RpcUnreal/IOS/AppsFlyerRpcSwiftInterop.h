// Objective-C declarations that AppsFlyerUnrealRpcBridge.swift needs (ModuleRules.SwiftInteropHeader).
//
// UnrealBuildTool compiles a module's Swift files without framework search paths, so the Swift
// bridge cannot `import AppsFlyerRPC`. This header declares the one class it uses, under the
// runtime name the framework exports; the linker resolves it from AppsFlyerRPC.xcframework.
// Keep it in step with AppsFlyerRPC-Swift.h in the framework when the framework is updated.

#pragma once

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

__attribute__((objc_runtime_name("_TtC12AppsFlyerRPC18AppsFlyerRPCBridge")))
__attribute__((objc_subclassing_restricted))
@interface AppsFlyerRPCBridge : NSObject
@property (class, nonatomic, readonly, strong) AppsFlyerRPCBridge* shared;
- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)new NS_UNAVAILABLE;
- (void)executeJson:(NSString*)jsonRequest completion:(void (^)(NSString*))completion;
- (void)setEventHandler:(void (^)(NSString*))handler;
- (void)removeEventHandler;
@end

NS_ASSUME_NONNULL_END
