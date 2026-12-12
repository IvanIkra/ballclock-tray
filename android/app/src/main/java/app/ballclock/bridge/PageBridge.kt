package app.ballclock.bridge

import android.webkit.JavascriptInterface
import android.webkit.WebView
import app.ballclock.BuildConfig
import app.ballclock.ClockHub
import app.ballclock.ble.Reply
import app.ballclock.time.TimeSync
import java.net.URLDecoder
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.launch
import org.json.JSONObject

/** `window.BallClockApp` in the page: its requests to the clock, and the update. */
class PageBridge(
    private val web: WebView,
    private val scope: CoroutineScope,
    private val onUpdate: () -> Unit,
) {
    @JavascriptInterface
    fun request(id: Int, method: String, path: String, body: String) {
        scope.launch {
            val reply = if (path.startsWith("/api/") && '\n' !in path && (method == "GET" || method == "POST")) {
                // the time is taken as it goes out, not when the page asked
                ClockHub.request(method, path) { if (path == "/api/time") TimeSync.body(zoneIn(body)) else body }
            } else {
                Reply(400, "", ByteArray(0))
            }
            web.evaluateJavascript(
                "window.__clockReply($id,${reply.status},${JSONObject.quote(reply.type)},${JSONObject.quote(reply.text())})",
                null,
            )
        }
    }

    private fun zoneIn(body: String) =
        body.split('&').firstOrNull { it.startsWith("tz=") }?.let { URLDecoder.decode(it.substring(3), "UTF-8") }

    @JavascriptInterface
    fun updateFirmware() {
        web.post(onUpdate)
    }

    @JavascriptInterface
    fun appVersion(): String = BuildConfig.VERSION_NAME

    @JavascriptInterface
    fun firmwareVersionInApp(): String = if (hasFirmware) BuildConfig.FIRMWARE_VERSION else ""

    private val hasFirmware =
        runCatching { web.context.assets.list("firmware")?.contains("firmware.bin") == true }.getOrDefault(false)
}
