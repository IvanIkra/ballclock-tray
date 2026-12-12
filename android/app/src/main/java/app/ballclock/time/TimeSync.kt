package app.ballclock.time

import app.ballclock.ble.Transport
import java.net.URLEncoder
import java.time.ZoneId

/** Gives the clock the phone's time. A clock fresh from the internet ignores it. */
object TimeSync {
    /** The phone's time zone as the clock takes it. */
    fun phoneRule(): String = PosixZone.of(ZoneId.systemDefault())

    /** The body of POST /api/time, with the time of this moment. */
    fun body(rule: String? = null): String {
        val now = System.currentTimeMillis()
        val zone = rule?.let { "&tz=" + URLEncoder.encode(it, "UTF-8") }.orEmpty()
        return "t=${now / 1000}&ms=${now % 1000}$zone"
    }

    suspend fun send(transport: Transport, rule: String? = null): Boolean =
        transport.request("POST", "/api/time", { body(rule) }).ok
}
