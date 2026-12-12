package app.ballclock.ble

/** One request to the clock's API, over Bluetooth or (in dev mode) HTTP. */
interface Transport {
    /** `body` is asked for just before it is sent. Throws when there is no answer. */
    suspend fun request(method: String, path: String, body: () -> String = { "" }, timeoutMs: Long = 10_000): Reply
}
