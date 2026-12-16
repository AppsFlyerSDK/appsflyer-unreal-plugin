---
title: SDK 7 lifecycle and threading
category: 5f9705393c689a065c409b23
parentDoc: 651333ca92aa30003d84d423
order: 6
hidden: true
slug: ue-sdk7-lifecycle
---

# SDK 7 lifecycle and threading

When the plugin talks to the AppsFlyer SDK, in what order, and on which threads. Upgrading from plugin 6.x? See the [migration guide](Migration-Guide.md).

**Platforms:** Android and iOS. In the editor and on desktop, calls succeed and send nothing ([below](#editor-and-desktop)).

---

## 1. Startup

| When | What happens | Your part |
| --- | --- | --- |
| App launch, before the engine | The plugin hooks the app's launch and deep-link entry points (Android activity, iOS app delegate). A link that opened the app is kept for the SDK | None |
| Plugin module load | With a dev key in the settings, the plugin registers the conversion and deep-link listeners, applies the settings, initializes the SDK and registers the session-ready listener ([Integration](BasicIntegration.md#what-the-plugin-does-at-launch)) | None, or leave the dev key empty and [start from code](API.md#start-the-sdk) |
| Session ready | With auto start on, the plugin calls `start`: the install or session is reported | With auto start off, call `start` here ([Integration](BasicIntegration.md#automatic-start)) |
| First level begins play | `UAppsFlyerSDKCallbacks` components start receiving events. Events that arrived earlier are held and delivered once, to the first component | Add the component to an actor in the level |

The plugin also reports its own name and version, and the engine version, to the SDK before the first `init`. You don't call anything for that.

### Recommended order when you start from code

On the game thread, as early as possible (for example in your game instance's `Init`):

1. **`registerConversionListener`** and **`registerDeepLinkListener`**, so no callback is missed.
2. Settings that must reach the first request: `setCustomerUserId`, `setConsentData` or `enableTCFDataCollection`, `setAdditionalData`, ...
3. **`init`** with the dev key (and the Apple app ID on iOS).
4. **`registerSessionReadyListener`**, and **`start`** in its callback, after consent or the ATT prompt if you need them.

[API: Start the SDK](API.md#start-the-sdk) has the code.

---

## 2. Threads and order

- **Calls**: from any thread. A call returns at once and runs in the background, never on the game thread, so a slow native call cannot cause a hitch.
- **Completions and listener callbacks**: always on the game thread, so they can touch actors and UObjects. `Then()` on a task that has already finished runs on a later tick, never inside `Then()`.
- **Order**: calls start in the order they were made, and a call starts only after the earlier calls have finished. A setter made before `start` therefore reaches the SDK before it. The one exception is below.
- **Calls that wait for the server**: `validateAndLogInAppPurchase`, `generateInviteLink`, and `start` and `logEvent` with `awaitResponse` set to true. They complete only when the server answers, but they do not hold up the calls made after them. A quick call made right after one of them can therefore reach the SDK first. If the order matters, make the later call from the slow call's completion.

---

## 3. Events

| Event | Arrives | Delivered to |
| --- | --- | --- |
| Conversion data | Once per launch, after `start` | `OnConversionDataReceived`, or your `registerConversionListener` callback |
| Deep link (Unified Deep Linking) | When a link opens the app (cold or warm start), and for deferred links on the first launch | `OnDeepLinking`, or your `registerDeepLinkListener` callback |
| Session ready | After `init`, and on each return to the foreground | The plugin (auto start), or your `registerSessionReadyListener` callback |

A listener you register yourself replaces the plugin's listener for that event: the component no longer receives it.

---

## 4. Foreground and background

The session-ready listener fires after `init`, and again on each return to the foreground. With auto start on, the plugin calls `start` each time, which reports the session. With auto start off, call `start` from that listener, so that sessions after the first one are reported too.

---

## 5. Shutdown

When the engine exits, a running call finishes. Calls still waiting, and calls made afterwards, complete with `shutdown` or `not_started`. No callback runs after shutdown.

---

## 6. Limitations

- Android SDK 7.0.4 and 7.1.0 send an event logged while the SDK is stopped (`stop(true)`) once it is resumed (DELIVERY-139540, needs an Android SDK fix).
- A quick call made right after a call that waits for the server can reach the SDK before it ([Threads and order](#2-threads-and-order)).
- Developed and tested on Unreal Engine 5.7. Other 5.x versions are not verified yet.

### Editor and desktop

In the editor (including Play In Editor) and on desktop platforms, the plugin does not talk to an AppsFlyer SDK. Calls complete with success and send nothing, so game code runs unchanged. Test attribution and deep links on an Android or iOS device.
