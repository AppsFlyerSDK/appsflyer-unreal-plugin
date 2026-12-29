package com.appsflyer.engine.rpc

import org.json.JSONObject
import org.junit.After
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Before
import org.junit.Test
import java.util.concurrent.CountDownLatch
import java.util.concurrent.TimeUnit
import java.util.concurrent.atomic.AtomicBoolean

/** T2-JVM-01: which calls go to the blocking lane (port of the Cocos test, plus the other cases). */
class BlockingRpcClassificationTest {

    @Test
    fun initIsBlocking() {
        assertTrue(isBlockingRpc("init", JSONObject()))
    }

    @Test
    fun validateAndLogInAppPurchaseIsBlocking() {
        assertTrue(isBlockingRpc("validateAndLogInAppPurchase", JSONObject()))
    }

    @Test
    fun startRespectsAwaitResponse() {
        assertFalse(isBlockingRpc("start", JSONObject().put("awaitResponse", false)))
        assertTrue(isBlockingRpc("start", JSONObject().put("awaitResponse", true)))
        assertFalse(isBlockingRpc("start", JSONObject()))
    }

    @Test
    fun logEventFireAndForgetIsFastLane() {
        assertFalse(isBlockingRpc("logEvent", JSONObject().put("awaitResponse", false)))
        assertTrue(isBlockingRpc("logEvent", JSONObject().put("awaitResponse", true)))
    }

    @Test
    fun generateInviteLinkBlocksByDefault() {
        assertTrue(isBlockingRpc("generateInviteLink", JSONObject()))
        assertFalse(isBlockingRpc("generateInviteLink", JSONObject().put("awaitResponse", false)))
    }

    @Test
    fun otherMethodsAreFastLane() {
        assertFalse(isBlockingRpc("setCustomerUserId", JSONObject()))
    }
}

class ExecuteRpcTest {

    private val bridge = AppsFlyerEngineRpcBridge

    @Before
    fun setUp() {
        bridge.isMainThread = { false }
    }

    @After
    fun tearDown() {
        bridge.timeoutMs = 30_000L
        bridge.dispatcher = { _, _ -> rpcError(500, "no dispatcher in test") }
        bridge.isMainThread = { false }
        bridge.isSdkInitialized = false
    }

    private fun request(method: String, params: JSONObject = JSONObject()) =
        JSONObject().put("method", method).put("params", params).toString()

    private fun ok(data: Any?) =
        JSONObject().put("success", true).put("data", data ?: JSONObject.NULL).toString()

    @Test
    fun returnsDispatcherResponseWithMethodAndParams() {
        bridge.dispatcher = { method, params -> ok("$method:${params.getString("id")}") }
        val response = JSONObject(bridge.executeRpcBlocking(request("setCustomerUserId", JSONObject().put("id", "u1"))))
        assertTrue(response.getBoolean("success"))
        assertEquals("setCustomerUserId:u1", response.getString("data"))
    }

    /** T2-JVM-02: a timed-out blocking call does not hold up the next blocking call. */
    @Test
    fun timeoutDoesNotBlockNextBlockingCall() {
        val release = CountDownLatch(1)
        bridge.timeoutMs = 200
        bridge.dispatcher = { method, _ ->
            if (method == "init") release.await(5, TimeUnit.SECONDS)
            ok(method)
        }

        val timedOut = JSONObject(bridge.executeRpcBlocking(request("init")))
        assertFalse(timedOut.getBoolean("success"))
        assertEquals(504, timedOut.getJSONObject("error").getInt("code"))

        val started = System.nanoTime()
        val next = JSONObject(bridge.executeRpcBlocking(request("validateAndLogInAppPurchase")))
        val elapsedMs = TimeUnit.NANOSECONDS.toMillis(System.nanoTime() - started)
        assertTrue(next.getBoolean("success"))
        assertTrue("next blocking call waited $elapsedMs ms", elapsedMs < 150)
        release.countDown()
    }

    /** T2-JVM-03: a response that arrives after the timeout is not returned to a later call. */
    @Test
    fun lateResponseIsDropped() {
        val release = CountDownLatch(1)
        val finished = CountDownLatch(1)
        bridge.timeoutMs = 100
        bridge.dispatcher = { method, _ ->
            if (method == "init") {
                release.await(5, TimeUnit.SECONDS)
                finished.countDown()
                ok("late")
            } else {
                ok(method)
            }
        }

        val timedOut = JSONObject(bridge.executeRpcBlocking(request("init")))
        assertEquals(504, timedOut.getJSONObject("error").getInt("code"))
        release.countDown()
        finished.await(5, TimeUnit.SECONDS)

        val next = JSONObject(bridge.executeRpcBlocking(request("start", JSONObject().put("awaitResponse", true))))
        assertEquals("start", next.getString("data"))
    }

    /** A timed-out call keeps running: the SDK thread is not interrupted. */
    @Test
    fun timeoutDoesNotInterruptTheCall() {
        val release = CountDownLatch(1)
        val finished = CountDownLatch(1)
        val interrupted = AtomicBoolean(false)
        bridge.timeoutMs = 100
        bridge.dispatcher = { method, _ ->
            try {
                release.await(5, TimeUnit.SECONDS)
            } catch (e: InterruptedException) {
                interrupted.set(true)
            }
            finished.countDown()
            ok(method)
        }

        val timedOut = JSONObject(bridge.executeRpcBlocking(request("init")))
        assertEquals(504, timedOut.getJSONObject("error").getInt("code"))
        release.countDown()
        assertTrue(finished.await(5, TimeUnit.SECONDS))
        assertFalse(interrupted.get())
    }

    /** Fast calls too: one can queue behind a slow call and hold the main thread. */
    @Test
    fun everyCallOnMainThreadIsRejected() {
        bridge.isMainThread = { true }
        var dispatched = false
        bridge.dispatcher = { method, _ -> dispatched = true; ok(method) }
        val blocked = JSONObject(bridge.executeRpcBlocking(request("init")))
        assertEquals(503, blocked.getJSONObject("error").getInt("code"))
        val fast = JSONObject(bridge.executeRpcBlocking(request("logEvent", JSONObject().put("awaitResponse", false))))
        assertEquals(503, fast.getJSONObject("error").getInt("code"))
        assertFalse(dispatched)
    }

    @Test
    fun successfulInitMarksSdkInitialized() {
        bridge.isSdkInitialized = false
        bridge.dispatcher = { method, _ -> ok(method) }
        bridge.executeRpcBlocking(request("start"))
        assertFalse(bridge.isSdkInitialized)
        bridge.executeRpcBlocking(request("init"))
        assertTrue(bridge.isSdkInitialized)
    }

    @Test
    fun failedInitLeavesSdkUninitialized() {
        bridge.isSdkInitialized = false
        bridge.dispatcher = { _, _ -> rpcError(400, "dev key missing") }
        bridge.executeRpcBlocking(request("init"))
        assertFalse(bridge.isSdkInitialized)
    }

    @Test
    fun dispatcherExceptionBecomesStructuredError() {
        bridge.dispatcher = { _, _ -> throw IllegalStateException("boom") }
        val response = JSONObject(bridge.executeRpcBlocking(request("setCustomerUserId")))
        assertFalse(response.getBoolean("success"))
        assertEquals(500, response.getJSONObject("error").getInt("code"))
        assertEquals("boom", response.getJSONObject("error").getString("message"))
    }

    @Test
    fun malformedRequestBecomesStructuredError() {
        val response = JSONObject(bridge.executeRpcBlocking("not json"))
        assertFalse(response.getBoolean("success"))
        assertEquals(500, response.getJSONObject("error").getInt("code"))
    }
}

/** T2-JVM-04: events before the engine attaches are buffered and replayed in order. */
class RpcEventBufferTest {

    private val inline: (Runnable) -> Unit = { it.run() }

    @Test
    fun buffersUntilAttachedThenReplaysInOrder() {
        val buffer = RpcEventBuffer(64, inline)
        buffer.publish("a")
        buffer.publish("b")
        val delivered = mutableListOf<String>()
        buffer.attach { delivered += it }
        buffer.publish("c")
        assertEquals(listOf("a", "b", "c"), delivered)
        assertEquals(0, buffer.bufferedCount())
    }

    @Test
    fun dropsOldestWhenFull() {
        val buffer = RpcEventBuffer(2, inline)
        buffer.publish("a")
        buffer.publish("b")
        buffer.publish("c")
        val delivered = mutableListOf<String>()
        buffer.attach { delivered += it }
        assertEquals(listOf("b", "c"), delivered)
    }

    @Test
    fun detachBuffersAgain() {
        val buffer = RpcEventBuffer(64, inline)
        val delivered = mutableListOf<String>()
        buffer.attach { delivered += it }
        buffer.detach()
        buffer.publish("a")
        assertEquals(emptyList<String>(), delivered)
        assertEquals(1, buffer.bufferedCount())
    }

    /** Main-thread work that is queued but has not run yet, as on the real looper. */
    private class QueuedPoster : (Runnable) -> Unit {
        private val queue = ArrayDeque<Runnable>()
        override fun invoke(task: Runnable) {
            queue.addLast(task)
        }
        fun runAll() {
            while (queue.isNotEmpty()) queue.removeFirst().run()
        }
    }

    /** Shutdown: an event queued before detach is not delivered after detach returns. */
    @Test
    fun detachTakesEffectBeforeQueuedEventsRun() {
        val main = QueuedPoster()
        val buffer = RpcEventBuffer(64, main)
        val delivered = mutableListOf<String>()
        buffer.attach { delivered += it }
        main.runAll()
        buffer.publish("a")
        buffer.detach()
        main.runAll()
        assertEquals(emptyList<String>(), delivered)
        assertEquals(1, buffer.bufferedCount())
    }

    @Test
    fun detachRightAfterAttachDeliversNothing() {
        val main = QueuedPoster()
        val buffer = RpcEventBuffer(64, main)
        buffer.publish("a")
        val delivered = mutableListOf<String>()
        buffer.attach { delivered += it }
        buffer.detach()
        main.runAll()
        assertEquals(emptyList<String>(), delivered)
        assertEquals(1, buffer.bufferedCount())
    }

    @Test
    fun eventsQueuedAroundAttachKeepOrder() {
        val main = QueuedPoster()
        val buffer = RpcEventBuffer(64, main)
        buffer.publish("a")
        main.runAll()
        buffer.publish("b")
        val delivered = mutableListOf<String>()
        buffer.attach { delivered += it }
        buffer.publish("c")
        main.runAll()
        assertEquals(listOf("a", "b", "c"), delivered)
        assertEquals(0, buffer.bufferedCount())
    }
}

class ActivityTrackingTest {

    private val bridge = AppsFlyerEngineRpcBridge

    /** A recreated Activity gets onCreate before the old one gets onDestroy. */
    @Test
    fun destroyingOldActivityKeepsNewOne() {
        val old = android.app.Activity()
        val recreated = android.app.Activity()
        try {
            bridge.onActivityCreated(old)
            bridge.onActivityCreated(recreated)
            bridge.onActivityDestroyed(old)
            assertTrue(ContextHolder.current() === recreated)
        } finally {
            bridge.onActivityDestroyed(old)
            bridge.onActivityDestroyed(recreated)
        }
    }

    @Test
    fun destroyingCurrentActivityFallsBackToEarlierOne() {
        val first = android.app.Activity()
        val second = android.app.Activity()
        try {
            bridge.onActivityCreated(first)
            bridge.onActivityCreated(second)
            bridge.onActivityDestroyed(second)
            assertTrue(ContextHolder.current() === first)
        } finally {
            bridge.onActivityDestroyed(first)
            bridge.onActivityDestroyed(second)
        }
    }
}
