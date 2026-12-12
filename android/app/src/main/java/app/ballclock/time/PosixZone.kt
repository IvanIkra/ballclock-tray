package app.ballclock.time

import java.time.Instant
import java.time.ZoneId
import java.time.ZoneOffset
import java.time.zone.ZoneOffsetTransitionRule
import java.util.Locale
import kotlin.math.abs

/** The POSIX TZ rule the clock understands, worked out from the phone's zone. */
object PosixZone {
    // The names people know, for the zones the page lists under them; anything
    // else gets a numeric name. Only the offsets and dates matter to the clock.
    private val names: Map<String, Pair<String, String>> = buildMap {
        fun zones(std: String, dst: String, vararg ids: String) = ids.forEach { put(it, std to dst) }
        zones("MSK", "", "Europe/Moscow", "Europe/Simferopol", "Europe/Kirov", "Europe/Volgograd")
        zones("EET", "", "Europe/Kaliningrad")
        zones(
            "EET", "EEST", "Europe/Kyiv", "Europe/Kiev", "Europe/Helsinki", "Europe/Riga", "Europe/Vilnius",
            "Europe/Tallinn", "Europe/Sofia", "Europe/Athens", "Europe/Bucharest",
        )
        zones(
            "CET", "CEST", "Europe/Berlin", "Europe/Paris", "Europe/Warsaw", "Europe/Prague", "Europe/Rome",
            "Europe/Madrid", "Europe/Vienna", "Europe/Amsterdam", "Europe/Brussels", "Europe/Stockholm",
            "Europe/Oslo", "Europe/Copenhagen", "Europe/Budapest", "Europe/Belgrade", "Europe/Zurich",
        )
        zones("GMT", "BST", "Europe/London")
        zones("IST", "", "Asia/Kolkata", "Asia/Calcutta")
        zones("IST", "IDT", "Asia/Jerusalem", "Asia/Tel_Aviv")
        zones("EST", "EDT", "America/New_York", "America/Toronto", "America/Detroit")
        zones("CST", "CDT", "America/Chicago")
        zones("MST", "MDT", "America/Denver")
        zones("PST", "PDT", "America/Los_Angeles", "America/Vancouver")
        zones("AEST", "AEDT", "Australia/Sydney", "Australia/Melbourne")
        zones("UTC", "", "UTC", "Etc/UTC", "Z")
    }

    fun of(zone: ZoneId, now: Instant = Instant.now()): String {
        val rules = zone.rules
        val standard = rules.getStandardOffset(now)
        val known = names[zone.id]
        val changes = rules.transitionRules.takeIf { it.size == 2 }
        val start = changes?.firstOrNull { it.offsetAfter.totalSeconds > it.offsetBefore.totalSeconds }
        val end = changes?.firstOrNull { it.offsetAfter.totalSeconds < it.offsetBefore.totalSeconds }
        val std = (known?.first ?: numericName(standard)) + posixOffset(standard)
        if (start == null || end == null) return std
        val summer = start.offsetAfter
        var dst = known?.second?.ifEmpty { null } ?: numericName(summer)
        if (summer.totalSeconds - standard.totalSeconds != 3600) dst += posixOffset(summer)
        val rule = "$std$dst,${date(start)},${date(end)}"
        // the clock keeps 39 characters; the Chatham Islands go without summer time
        return if (rule.length < 40) rule else std
    }

    private fun numericName(o: ZoneOffset): String {
        val minutes = o.totalSeconds / 60
        val sign = if (minutes < 0) "-" else "+"
        val h = abs(minutes) / 60
        val m = abs(minutes) % 60
        return String.format(Locale.ROOT, "<%s%02d%s>", sign, h, if (m == 0) "" else String.format(Locale.ROOT, "%02d", m))
    }

    // POSIX counts the offset the other way round: UTC+3 is "-3".
    private fun posixOffset(o: ZoneOffset): String {
        val minutes = o.totalSeconds / 60
        val sign = if (minutes > 0) "-" else ""
        return sign + clockTime(abs(minutes))
    }

    private fun clockTime(minutes: Int): String {
        val h = minutes / 60
        val m = minutes % 60
        return if (m == 0) "$h" else String.format(Locale.ROOT, "%d:%02d", h, m)
    }

    /** Mm.w.d[/time], the time in the wall clock before the change. */
    private fun date(rule: ZoneOffsetTransitionRule): String {
        val month = rule.month
        val day = rule.dayOfMonthIndicator
        var weekday = (rule.dayOfWeek?.value ?: 7) % 7  // Sunday = 0
        var minutes = if (rule.isMidnightEndOfDay) 24 * 60 else rule.localTime.hour * 60 + rule.localTime.minute
        minutes += when (rule.timeDefinition) {
            ZoneOffsetTransitionRule.TimeDefinition.UTC -> rule.offsetBefore.totalSeconds / 60
            ZoneOffsetTransitionRule.TimeDefinition.STANDARD ->
                (rule.offsetBefore.totalSeconds - rule.standardOffset.totalSeconds) / 60
            else -> 0
        }
        val week = if (day < 0 || day >= month.minLength() - 6) {
            5  // the last one in the month
        } else {
            // "the Friday on or after the 23rd" is the Thursday of week 4 plus a day
            val shift = (day - 1) % 7
            weekday = (weekday - shift + 7) % 7
            minutes += shift * 24 * 60
            (day - shift - 1) / 7 + 1
        }
        val time = if (minutes == 120) "" else "/" + clockTime(minutes)
        return "M${month.value}.$week.$weekday$time"
    }
}
