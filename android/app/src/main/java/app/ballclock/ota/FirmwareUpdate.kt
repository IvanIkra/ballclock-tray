package app.ballclock.ota

import app.ballclock.ble.ClockLink
import app.ballclock.ble.Proto
import java.io.IOException
import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.security.MessageDigest
import kotlinx.coroutines.CoroutineStart
import kotlinx.coroutines.channels.Channel
import kotlinx.coroutines.coroutineScope
import kotlinx.coroutines.launch
import kotlinx.coroutines.withTimeoutOrNull
import org.json.JSONObject

/**
 * Firmware over Bluetooth: /api/ota/begin, the image written in pieces with
 * their offsets, at most `window` chunks ahead of the clock's acknowledgements,
 * then /api/ota/end, where the clock checks the SHA-256 and restarts.
 */
object FirmwareUpdate {
    private class Ack(val offset: Int, val again: Boolean)

    private fun ack(event: ByteArray): Ack? {
        if (event.size < 6 || event[0] != Proto.EVENT_OTA.code.toByte()) return null
        val offset = ByteBuffer.wrap(event, 1, 4).order(ByteOrder.LITTLE_ENDIAN).int
        return Ack(offset, event[5].toInt() != 0)
    }

    suspend fun run(link: ClockLink, image: ByteArray, progress: (Float) -> Unit) = coroutineScope {
        val acks = Channel<Ack>(Channel.UNLIMITED)
        val listening = launch(start = CoroutineStart.UNDISPATCHED) {
            link.events.collect { e -> ack(e)?.let { acks.trySend(it) } }
        }
        link.hurry(true)
        try {
            val sha = MessageDigest.getInstance("SHA-256").digest(image).joinToString("") { "%02x".format(it) }
            val begun = link.request("POST", "/api/ota/begin", { "size=${image.size}&sha256=$sha" }, 20_000)
            if (!begun.ok) throw IOException(begun.text().ifEmpty { "the clock refused (${begun.status})" })
            val terms = JSONObject(begun.text())
            val window = terms.getInt("chunk") * terms.getInt("window")
            var sent = 0
            var done = 0
            fun take(a: Ack) {
                if (a.again) sent = a.offset
                done = maxOf(done, a.offset)
            }
            while (done < image.size) {
                while (true) take(acks.tryReceive().getOrNull() ?: break)
                val room = window - (sent - done)
                if (sent < image.size && room > 0) {
                    val n = minOf(link.firmwareChunk, image.size - sent, room)
                    val packet = ByteBuffer.allocate(4 + n).order(ByteOrder.LITTLE_ENDIAN)
                    packet.putInt(sent).put(image, sent, n)
                    link.writeFirmware(packet.array())
                    sent += n
                } else {
                    take(withTimeoutOrNull(10_000) { acks.receive() } ?: throw IOException("the clock stopped answering"))
                }
                progress(done.toFloat() / image.size)
            }
            val end = link.request("POST", "/api/ota/end", timeoutMs = 30_000)
            if (!end.ok) throw IOException(end.text().ifEmpty { "the clock refused (${end.status})" })
            progress(1f)
        } finally {
            listening.cancel()
            link.hurry(false)
        }
    }
}
