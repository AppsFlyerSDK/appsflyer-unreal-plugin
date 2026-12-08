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

    @Test
    fun blockingCallOnMainThreadIsRejected() {
        bridge.isMainThread = { true }
        bridge.dispatcher = { method, _ -> ok(method) }
        val blocked = JSONObject(bridge.executeRpcBlocking(request("init")))
        assertEquals(503, blocked.getJSONObject("error").getInt("code"))
        val fast = JSONObject(bridge.executeRpcBlocking(request("logEvent", JSONObject().put("awaitResponse", false))))
        assertTrue(fast.getBoolean("success"))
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
}
