package com.appsflyer.engine.rpc

import android.app.Activity
import android.content.Context
import android.content.Intent
import android.os.Handler
import android.os.Looper
import android.util.Log
import com.appsflyer.AppsFlyerLib
import com.appsflyer.pluginbridge.handler.AppsFlyerRpcHandler
import com.appsflyer.pluginbridge.model.RpcResponse
import com.appsflyer.pluginbridge.parser.JsonRpcRequestParser
import org.json.JSONObject
import java.util.concurrent.Callable
import java.util.concurrent.ExecutionException
import java.util.concurrent.ExecutorService
import java.util.concurrent.Executors
import java.util.concurrent.RejectedExecutionException
import java.util.concurrent.ThreadFactory
import java.util.concurrent.TimeUnit
import java.util.concurrent.TimeoutException
import java.util.concurrent.atomic.AtomicInteger

private const val TAG = "AppsFlyer_RPC_Bridge"
// One tag for every step of link resolution: `adb logcat -s AF_DeepLink`.
private const val DEEP_LINK_TAG = "AF_DeepLink"
private const val RPC_METHOD_INIT = "init"
private const val RPC_PARAM_AWAIT_RESPONSE = "awaitResponse"
private const val RPC_TIMEOUT_MS = 30_000L
private const val RPC_EVENT_BUFFER_MAX = 64
// The SDK skips a VIEW intent that carries this extra when it reads the Activity intent on resume.
private const val AF_CONSUMED_EXTRA = "af_consumed"

/**
 * JNI entry between a game engine's C++ RPC core and af-android-plugin-bridge.
 *
 * Engine-neutral: the engine calls [onActivityCreated], [forwardViewIntentIfPresent] and
 * [onActivityDestroyed] from its Activity, calls [executeRpcBlocking] from its RPC worker thread,
 * and calls [attachNativeEventSink] once its core can take events. Events go back through the
 * native method [nativeDeliverRpcEvent], which the engine implements in C++.
 *
 * Ported from the Cocos2d-x `AppsFlyerCocosRpcBridge` (branch DELIVERY-135393-sdk7-rpc-phase3).
 * Differences: blocking calls run on their own threads, so a call that times out does not hold up
 * the next one; events stay buffered until the engine attaches its sink.
 */
object AppsFlyerEngineRpcBridge {

    // Fast calls keep their order on one thread. Blocking calls get a thread each: the engine core
    // already sends one call at a time, and a timed-out call must not block the calls after it.
    private val rpcExecutor: ExecutorService =
        Executors.newSingleThreadExecutor(daemonThreads("AppsFlyerRpc"))
    private val blockingRpcExecutor: ExecutorService =
        Executors.newCachedThreadPool(daemonThreads("AppsFlyerRpcBlocking"))

    private val handlerLock = Any()
    private var rpcHandler: AppsFlyerRpcHandler? = null

    private val mainHandler by lazy { Handler(Looper.getMainLooper()) }

    // Seams for JVM tests.
    @Volatile
    internal var timeoutMs: Long = RPC_TIMEOUT_MS

    @Volatile
    internal var dispatcher: (String, JSONObject) -> String = ::dispatchToHandler

    @Volatile
    internal var isMainThread: () -> Boolean = {
        Looper.getMainLooper()?.let { it == Looper.myLooper() } ?: false
    }

    internal var events = RpcEventBuffer(RPC_EVENT_BUFFER_MAX) { task -> mainHandler.post(task) }

    // Set once the SDK has accepted init. Before that the SDK drops performDeepLinking and reads the
    // link from the Activity intent itself, so the intent must stay unmarked.
    @Volatile
    internal var isSdkInitialized = false

    @JvmStatic
    fun onActivityCreated(activity: Activity) {
        ContextHolder.setAppContext(activity)
        ContextHolder.attachActivity(activity)
    }

    /**
     * Forgets only this Activity. A recreated Activity can get onCreate before the old one gets
     * onDestroy, so a call for the old one must not drop the new one.
     */
    @JvmStatic
    fun onActivityDestroyed(activity: Activity) {
        ContextHolder.detachActivity(activity)
    }

    /**
     * Warm start: hands a VIEW intent to the SDK so the deep-link listener fires. Call it from
     * onNewIntent on the main thread, after the Activity has called setIntent(intent).
     *
     * The SDK also reads the Activity intent on resume. Marking the intent as consumed keeps it
     * from delivering the same link a second time.
     */
    @JvmStatic
    fun forwardViewIntentIfPresent(intent: Intent?) {
        if (intent?.action != Intent.ACTION_VIEW) {
            return
        }
        val url = intent.dataString
        if (url == null) {
            Log.i(DEEP_LINK_TAG, "VIEW intent without data, nothing to resolve")
            return
        }
        if (!isSdkInitialized) {
            Log.i(DEEP_LINK_TAG, "Intent received before init, the SDK reads it after init: $url")
            return
        }
        Log.i(DEEP_LINK_TAG, "Intent received: $url")
        intent.putExtra(AF_CONSUMED_EXTRA, System.currentTimeMillis())
        val params = JSONObject().put("url", url)
        try {
            rpcExecutor.execute {
                try {
                    val response = dispatcher("performDeepLinking", params)
                    Log.i(DEEP_LINK_TAG, "performDeepLinking sent to SDK: $response")
                } catch (t: Throwable) {
                    Log.w(DEEP_LINK_TAG, "performDeepLinking from intent failed", t)
                }
            }
        } catch (e: RejectedExecutionException) {
            Log.w(DEEP_LINK_TAG, "Dropped deep link: RPC executor shut down")
        }
    }

    /**
     * Runs one RPC and returns the normalised response JSON:
     * `{"success":true,"data":...}` or `{"success":false,"error":{"code":..,"message":..}}`.
     * Blocks the caller. Call it from a worker thread, never from the main thread.
     */
    @JvmStatic
    fun executeRpcBlocking(requestJson: String): String = try {
        execute(requestJson)
    } catch (t: Throwable) {
        Log.e(TAG, "executeRpcBlocking failed", t)
        rpcError(500, t.message ?: "Unexpected RPC failure")
    }

    /** The engine calls this once its core can take events; buffered events are replayed in order. */
    @JvmStatic
    fun attachNativeEventSink() {
        events.attach { eventJson -> nativeDeliverRpcEvent(eventJson) }
    }

    /**
     * The engine calls this before its core goes away. Takes effect at once: no event is handed to
     * the native sink after it returns, except one already being delivered on the main thread, which
     * the engine's own sink must ignore. Later events are buffered again.
     */
    @JvmStatic
    fun detachNativeEventSink() {
        events.detach()
    }

    internal fun execute(requestJson: String): String {
        val request = JSONObject(requestJson)
        val method = request.getString("method")
        val params = request.optJSONObject("params") ?: JSONObject()
        // Every call waits on a future, and a fast call can still queue behind a slow one, so none may
        // block the main thread. The engine calls from its RPC worker thread only.
        if (isMainThread()) {
            return rpcError(503, "RPC not allowed on main thread")
        }
        val blocking = isBlockingRpc(method, params)
        val executor = if (blocking) blockingRpcExecutor else rpcExecutor
        val future = try {
            executor.submit(Callable { dispatcher(method, params).also { trackInit(method, it) } })
        } catch (e: RejectedExecutionException) {
            return rpcError(503, "RPC executor shut down")
        }
        return try {
            future.get(timeoutMs, TimeUnit.MILLISECONDS)
        } catch (e: TimeoutException) {
            // No interrupt: the SDK may be midway through work it must finish. The late reply is dropped.
            future.cancel(false)
            rpcError(504, "RPC timed out waiting for native handler")
        } catch (e: ExecutionException) {
            val cause = e.cause ?: e
            Log.e(TAG, "RPC $method failed", cause)
            rpcError(500, cause.message ?: "Native RPC failure")
        } catch (e: InterruptedException) {
            Thread.currentThread().interrupt()
            rpcError(500, "RPC interrupted")
        }
    }

    // Runs on the RPC thread, so a late init reply that timed out for the caller still counts.
    private fun trackInit(method: String, response: String) {
        if (method == RPC_METHOD_INIT && runCatching { JSONObject(response).optBoolean("success") }.getOrDefault(false)) {
            isSdkInitialized = true
        }
    }

    private fun dispatchToHandler(method: String, params: JSONObject): String {
        if (!ContextHolder.hasContext()) {
            return rpcError(503, "AppsFlyer RPC context not ready (attach Activity before calling SDK)")
        }
        return try {
            normalizeRpcResponse(handler().execute(rpcRequest(method, params)))
        } catch (e: Exception) {
            Log.e(TAG, "RPC dispatch error for $method", e)
            rpcError(500, e.message ?: "Native RPC failure")
        }
    }

    private fun handler(): AppsFlyerRpcHandler = synchronized(handlerLock) {
        rpcHandler ?: AppsFlyerRpcHandler(
            contextProvider = ContextHolder::current,
            pluginNotifier = { raw -> events.publish(raw) },
            appsFlyerLib = AppsFlyerLib.getInstance(),
            requestParser = JsonRpcRequestParser(),
        ).also { rpcHandler = it }
    }

    @JvmStatic
    private external fun nativeDeliverRpcEvent(eventJson: String)
}

/**
 * Holds RPC events until a sink is attached, then delivers them in order.
 * The queue is touched only on the thread [post] runs on (the main looper). The sink is set and
 * cleared at once from any thread, and read again before each event, so [detach] stops delivery
 * without waiting for that thread.
 */
internal class RpcEventBuffer(
    private val maxSize: Int,
    private val post: (Runnable) -> Unit,
) {
    private val buffer = ArrayDeque<String>()

    @Volatile
    private var sink: ((String) -> Unit)? = null

    fun attach(newSink: (String) -> Unit) {
        sink = newSink
        post(Runnable { drain() })
    }

    fun detach() {
        sink = null
    }

    fun publish(eventJson: String) = post(Runnable {
        if (buffer.size >= maxSize) {
            buffer.removeFirst()
            Log.w(TAG, "RPC event buffer full; dropped the oldest event")
        }
        buffer.addLast(eventJson)
        drain()
    })

    // Every event goes through the queue, so events buffered before attach go out before newer ones.
    private fun drain() {
        while (buffer.isNotEmpty()) {
            val current = sink ?: return
            current(buffer.removeFirst())
        }
    }

    internal fun bufferedCount(): Int = buffer.size
}

/** Activity or application context for [AppsFlyerRpcHandler]. The latest live Activity wins. */
internal object ContextHolder {

    private val lock = Any()

    @Volatile
    private var appContext: Context? = null

    private val activities = ArrayList<Activity>()

    fun current(): Context = synchronized(lock) {
        activities.lastOrNull()
            ?: appContext
            ?: throw IllegalStateException("AppsFlyer RPC: no context (attach an Activity first)")
    }

    fun hasContext(): Boolean = synchronized(lock) {
        activities.isNotEmpty() || appContext != null
    }

    fun setAppContext(context: Context) {
        appContext = context.applicationContext
    }

    fun attachActivity(activity: Activity) {
        synchronized(lock) {
            activities.remove(activity)
            activities.add(activity)
        }
    }

    fun detachActivity(activity: Activity) {
        synchronized(lock) {
            activities.remove(activity)
        }
    }
}

private fun daemonThreads(prefix: String): ThreadFactory {
    val counter = AtomicInteger()
    return ThreadFactory { task ->
        Thread(task, "$prefix-${counter.incrementAndGet()}").apply { isDaemon = true }
    }
}

private fun normalizeRpcResponse(response: RpcResponse): String = when (response) {
    is RpcResponse.Success<*> -> JSONObject()
        .put("success", true)
        .put("data", JSONObject.wrap(response.result) ?: JSONObject.NULL)
        .toString()
    is RpcResponse.VoidSuccess -> JSONObject()
        .put("success", true)
        .put("data", JSONObject.NULL)
        .toString()
    is RpcResponse.Error -> rpcError(response.code, response.message)
}

internal fun rpcError(code: Int, message: String): String = JSONObject()
    .put("success", false)
    .put("error", JSONObject().put("code", code).put("message", message))
    .toString()

private fun rpcRequest(method: String, params: JSONObject): String =
    JSONObject().put("method", method).put("params", params).toString()

/** Calls that can wait on the network. They never run on the main thread. */
internal fun isBlockingRpc(method: String, params: JSONObject): Boolean = when (method) {
    RPC_METHOD_INIT -> true
    "validateAndLogInAppPurchase" -> true
    "start", "logEvent" -> params.optBoolean(RPC_PARAM_AWAIT_RESPONSE, false)
    "generateInviteLink" -> params.optBoolean(RPC_PARAM_AWAIT_RESPONSE, true)
    else -> false
}
