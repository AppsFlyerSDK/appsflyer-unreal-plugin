# Engine RPC bridge: called from C++ through JNI, so R8 must keep names and signatures.
-keep class com.appsflyer.engine.rpc.AppsFlyerEngineRpcBridge {
    public static *** executeRpcBlocking(java.lang.String);
    public static *** onActivityCreated(android.app.Activity);
    public static *** onActivityDestroyed();
    public static *** forwardViewIntentIfPresent(android.content.Intent);
    public static *** attachNativeEventSink();
    public static *** detachNativeEventSink();
}
-keepclasseswithmembers class com.appsflyer.engine.rpc.AppsFlyerEngineRpcBridge {
    native <methods>;
}
-dontwarn com.appsflyer.**
