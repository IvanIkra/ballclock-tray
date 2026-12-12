package app.ballclock.http

import app.ballclock.ble.Reply
import app.ballclock.ble.Transport
import java.net.HttpURLConnection
import java.net.URL
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.withContext

/** Dev mode: the same requests to the mock (`make mock`) or a clock on Wi-Fi. */
class HttpTransport(private val base: String) : Transport {
    override suspend fun request(method: String, path: String, body: () -> String, timeoutMs: Long): Reply =
        withContext(Dispatchers.IO) {
            val connection = URL(base.trimEnd('/') + path).openConnection() as HttpURLConnection
            try {
                connection.requestMethod = method
                connection.connectTimeout = timeoutMs.toInt()
                connection.readTimeout = timeoutMs.toInt()
                if (method == "POST") {
                    connection.doOutput = true
                    connection.setRequestProperty("Content-Type", "application/x-www-form-urlencoded")
                    connection.outputStream.use { it.write(body().toByteArray()) }
                }
                val status = connection.responseCode
                val stream = if (status < 400) connection.inputStream else connection.errorStream
                val type = connection.contentType?.substringBefore(';').orEmpty()
                Reply(status, type, stream?.use { it.readBytes() } ?: ByteArray(0))
            } finally {
                connection.disconnect()
            }
        }
}
