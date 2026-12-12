package app.ballclock

import app.ballclock.time.PosixZone
import java.time.Instant
import java.time.ZoneId
import org.junit.Assert.assertEquals
import org.junit.Test

class PosixZoneTest {
    private val now = Instant.parse("2026-06-01T00:00:00Z")

    private fun check(zone: String, rule: String) = assertEquals(zone, rule, PosixZone.of(ZoneId.of(zone), now))

    @Test
    fun zonesBecomePosixRules() {
        check("Europe/Moscow", "MSK-3")
        check("Europe/Berlin", "CET-1CEST,M3.5.0,M10.5.0/3")
        check("Europe/London", "GMT0BST,M3.5.0/1,M10.5.0")
        check("America/New_York", "EST5EDT,M3.2.0,M11.1.0")
        check("Australia/Sydney", "AEST-10AEDT,M10.1.0,M4.1.0/3")
        check("Asia/Kolkata", "IST-5:30")
        check("Asia/Kathmandu", "<+0545>-5:45")
        check("Asia/Jerusalem", "IST-2IDT,M3.4.4/26,M10.5.0")
        check("UTC", "UTC0")
    }

    @Test
    fun rulesFitTheClock() {
        for (id in ZoneId.getAvailableZoneIds()) {
            val rule = PosixZone.of(ZoneId.of(id), now)
            assert(rule.length < 40 && '"' !in rule) { "$id: $rule" }
        }
    }
}
