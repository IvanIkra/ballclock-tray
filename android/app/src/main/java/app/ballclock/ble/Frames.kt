package app.ballclock.ble

import java.io.ByteArrayOutputStream

/** A reply from the clock, over either transport. */
class Reply(val status: Int, val type: String, val body: ByteArray) {
    val ok get() = status in 200..299
    fun text() = body.toString(Charsets.UTF_8)
}

/**
 * The RPC frames: [request id][flags][part of the payload]. The same rules as
 * firmware/clock/src/rpc.cpp, checked against the same vectors.
 */
object Frames {
    fun request(method: String, path: String, body: String): ByteArray = "$method $path\n$body".toByteArray()

    /** How long one characteristic value may be at this MTU. */
    fun valueLength(mtu: Int) = minOf(mtu - 3, Proto.MAX_VALUE)

    fun split(id: Int, payload: ByteArray, mtu: Int): List<ByteArray> {
        val room = valueLength(mtu) - 2
        val count = maxOf(1, (payload.size + room - 1) / room)
        return (0 until count).map { i ->
            val part = payload.copyOfRange(i * room, minOf(payload.size, (i + 1) * room))
            val flags = (if (i == 0) Proto.FRAME_FIRST else 0) or (if (i == count - 1) Proto.FRAME_LAST else 0)
            byteArrayOf(id.toByte(), flags.toByte()) + part
        }
    }

    /** "<status> <type>\n<body>"; null when it is not that. */
    fun reply(payload: ByteArray): Reply? {
        val line = payload.indexOf('\n'.code.toByte())
        if (line < 0) return null
        val head = payload.copyOfRange(0, line).toString(Charsets.UTF_8)
        val status = head.substringBefore(' ').toIntOrNull() ?: return null
        val type = head.substringAfter(' ', "-")
        return Reply(status, if (type == "-") "" else type, payload.copyOfRange(line + 1, payload.size))
    }

    /** Puts one message back together from its frames. Not thread-safe. */
    class Assembler {
        private val payload = ByteArrayOutputStream()
        private var id = -1

        /** The request id and payload once the last frame is in. */
        fun feed(frame: ByteArray): Pair<Int, ByteArray>? {
            if (frame.size < 2) return null
            val of = frame[0].toInt() and 0xff
            val flags = frame[1].toInt()
            if (flags and Proto.FRAME_FIRST != 0) {
                payload.reset()
                id = of
            } else if (of != id) {
                return null
            }
            payload.write(frame, 2, frame.size - 2)
            if (flags and Proto.FRAME_LAST == 0) return null
            id = -1
            return of to payload.toByteArray()
        }
    }
}
