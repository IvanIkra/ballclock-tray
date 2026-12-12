package app.ballclock

import app.ballclock.ble.Frames
import java.io.File
import org.json.JSONArray
import org.json.JSONObject
import org.junit.Assert.assertArrayEquals
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Test

/** The vectors shared with the firmware's test (tests/data/rpc_vectors.json). */
class FramesTest {
    private val vectors = JSONObject(File(System.getProperty("vectors")!!).readText())

    private fun JSONArray.objects() = (0 until length()).map { getJSONObject(it) }
    private fun JSONArray.frames() = (0 until length()).map { i ->
        getString(i).chunked(2).map { it.toInt(16).toByte() }.toByteArray()
    }

    @Test
    fun requestsAreSplitAsTheClockExpects() {
        for (v in vectors.getJSONArray("requests").objects()) {
            val payload = Frames.request(v.getString("method"), v.getString("path"), v.getString("body"))
            val got = Frames.split(v.getInt("id"), payload, v.getInt("mtu"))
            val want = v.getJSONArray("frames").frames()
            assertEquals(v.getString("name"), want.size, got.size)
            want.zip(got).forEach { (a, b) -> assertArrayEquals(v.getString("name"), a, b) }
        }
    }

    @Test
    fun repliesAreReadAtEveryMtu() {
        for (v in vectors.getJSONArray("replies").objects()) {
            val frames = v.getJSONObject("frames")
            for (mtu in frames.keys()) {
                val assembler = Frames.Assembler()
                val parts = frames.getJSONArray(mtu).frames()
                parts.dropLast(1).forEach { assertNull(assembler.feed(it)) }
                val (id, payload) = assembler.feed(parts.last())!!
                val reply = Frames.reply(payload)!!
                assertEquals(v.getInt("id"), id)
                assertEquals(v.getInt("status"), reply.status)
                assertEquals(v.getString("type"), reply.type)
                assertEquals(v.getString("body"), reply.text())
            }
        }
    }

    @Test
    fun strayFramesAreDropped() {
        val assembler = Frames.Assembler()
        for (v in vectors.getJSONArray("rejected").objects()) {
            v.getJSONArray("frames").frames().forEach { assertNull(assembler.feed(it)) }
        }
    }
}
