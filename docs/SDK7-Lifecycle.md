# SDK 7 lifecycle and threading

When the plugin talks to the AppsFlyer SDK, in what order, and on which threads. Upgrading from plugin 6.x? See the [migration guide](Migration-Guide.md).

**Platforms:** Android and iOS. In the editor and on desktop, calls succeed and send nothing ([below](#editor-and-desktop)).

---

## 1. Startup

| When | What happens | Your part |
| --- | --- | --- |
| App launch, before the engine | The plugin hooks the app's launch and deep-link entry points (Android activity, iOS app delegate). A link that opened the app is kept for the SDK | None |
| Plugin module load | The plugin creates its RPC client. It does not start the SDK | None |
| After engine init (for example `UGameInstance::Init`) | Nothing until your game calls the SDK | Register the listeners, then `init` ([Integration](BasicIntegration.md)) |
| Session ready | The SDK is ready to report the install or session | Call `start` here |

The plugin also reports its own name and version, and the engine version, to the SDK before the first `init`. You don't call anything for that.

### Recommended order

On the game thread, once per launch, after engine init (for example in your game instance's `Init`):

1. **`registerConversionListener`** and **`registerDeepLinkListener`**, so no callback is missed.
2. Settings that must reach the first request: `setCustomerUserId`, `setConsentData` or `enableTCFDataCollection`, `setAdditionalData`, ...
3. **`init`** with the dev key (and the Apple app ID on iOS).
4. From the `init` completion, **`registerSessionReadyListener`**, and **`start`** in its callback, after consent or the ATT prompt if you need them. Then check **`isSessionReady`**, in case the session became ready before the listener was in place. On iOS the SDK stops the app if this listener is registered before `init` has set the dev key and the Apple app ID.

[API: Start the SDK](API.md#start-the-sdk) has the code.

---

## 2. Threads and order

- **Calls**: from any thread. A call returns at once and runs in the background, never on the game thread, so a slow native call cannot cause a hitch.
- **Completions and listener callbacks**: always on the game thread, so they can touch actors and UObjects. `Then()` on a task that has already finished runs on a later tick, never inside `Then()`.
- **Order**: calls start in the order they were made, and a call starts only after the earlier calls have finished. A setter made before `start` therefore reaches the SDK before it.
- **Calls that wait for the server**: `validateAndLogInAppPurchase`, `generateInviteLink`, and `start` and `logEvent` with `awaitResponse` set to true. They complete only when the server answers, and the calls made after them wait until then.

---

## 3. Events

| Event | Arrives | Delivered to |
| --- | --- | --- |
| Conversion data | Once per launch, after `start` | Your `registerConversionListener` callback |
| Deep link (Unified Deep Linking) | When a link opens the app (cold or warm start), and for deferred links on the first launch | Your `registerDeepLinkListener` callback |
| Session ready | After `init`, and on each return to the foreground | Your `registerSessionReadyListener` callback |

Registering a listener again replaces its earlier callbacks.

---

## 4. Foreground and background

The session-ready listener fires after `init`, and again on each return to the foreground. Call `start` from that listener, so that sessions after the first one are reported too.

---

## 5. Shutdown

When the engine exits, a running call finishes. Calls still waiting, and calls made afterwards, complete with `shutdown` or `not_started`. No callback runs after shutdown.

---

## 6. Limitations

- Android SDK 7.0.4 and 7.1.0 send an event logged while the SDK is stopped (`stop(true)`) once it is resumed. This needs a fix in the Android SDK.
- A call made right after a call that waits for the server completes only after the server answers ([Threads and order](#2-threads-and-order)).
- Developed and tested on Unreal Engine 5.7. Other 5.x versions are not verified yet.

### Editor and desktop

In the editor (including Play In Editor) and on desktop platforms, the plugin does not talk to an AppsFlyer SDK. Calls complete with success and send nothing, so game code runs unchanged. Test attribution and deep links on an Android or iOS device.
