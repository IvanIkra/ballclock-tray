package app.ballclock

import app.ballclock.ble.Reply
import org.json.JSONObject

/** GET /api/hello. */
data class Hello(
    val version: String,
    val proto: Int,
    val paired: Boolean,
    val timeValid: Boolean,
    val timeSource: String,
) {
    companion object {
        fun from(reply: Reply): Hello {
            val j = JSONObject(reply.text())
            return Hello(
                j.getString("version"), j.getInt("proto"), j.getBoolean("paired"),
                j.getBoolean("timeValid"), j.getString("timeSource"),
            )
        }
    }
}

/** Compares "2.0" and "1.10" part by part; anything odd counts as equal. */
fun compareVersions(a: String, b: String): Int {
    val x = a.split('.').map { it.toIntOrNull() ?: return 0 }
    val y = b.split('.').map { it.toIntOrNull() ?: return 0 }
    for (i in 0 until maxOf(x.size, y.size)) {
        val d = (x.getOrElse(i) { 0 }).compareTo(y.getOrElse(i) { 0 })
        if (d != 0) return d
    }
    return 0
}
