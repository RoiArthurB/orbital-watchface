package io.github.roiarthurb.orbital

import android.content.ContentUris
import android.content.Context
import android.provider.CalendarContract.Attendees
import android.provider.CalendarContract.Calendars
import android.provider.CalendarContract.Events
import android.provider.CalendarContract.Instances
import java.io.ByteArrayOutputStream
import java.text.Normalizer
import java.time.Instant
import java.time.ZoneId
import java.time.ZoneOffset
import java.util.Locale

data class CalendarInfo(val id: Long, val name: String, val color: Int)

class Payload(val events: ByteArray, val calendars: ByteArray)

object CalendarReader {
    private const val MAX_EVENTS = 12
    private const val MAX_ALLDAY = 3
    private const val MAX_CALS = 8
    private const val TITLE_BYTES = 47
    private const val NAME_CHARS = 10
    private const val FLAG_TENTATIVE = 1
    private const val FLAG_ALLDAY = 2

    private val TENTATIVE = Regex("""\s*[-–—|:]?\s*[(\[]?\btentative\b[)\]]?""", RegexOption.IGNORE_CASE)

    private class Row(
        val start: Long,
        val end: Long,
        val title: String,
        val calendar: Long,
        val allDay: Boolean,
        val tentative: Boolean,
    )

    fun calendars(context: Context): List<CalendarInfo> {
        val out = ArrayList<CalendarInfo>()
        context.contentResolver.query(
            Calendars.CONTENT_URI,
            arrayOf(Calendars._ID, Calendars.CALENDAR_DISPLAY_NAME, Calendars.CALENDAR_COLOR),
            "${Calendars.VISIBLE}=1", null, Calendars.CALENDAR_DISPLAY_NAME,
        )?.use { c ->
            while (c.moveToNext()) out += CalendarInfo(c.getLong(0), c.getString(1) ?: "", c.getInt(2))
        }
        return out
    }

    fun read(context: Context, prefs: Prefs, now: Long): Payload {
        val zone = ZoneId.systemDefault()
        val hidden = prefs.hidden
        val builder = Instances.CONTENT_URI.buildUpon()
        ContentUris.appendId(builder, now - 36 * 3600_000L)
        ContentUris.appendId(builder, now + 24 * 3600_000L)
        val projection = arrayOf(
            Instances.BEGIN, Instances.END, Instances.TITLE, Instances.CALENDAR_ID, Instances.ALL_DAY,
            Instances.STATUS, Instances.SELF_ATTENDEE_STATUS,
        )
        val timed = ArrayList<Row>()
        val allDay = ArrayList<Row>()
        context.contentResolver.query(
            builder.build(), projection, "${Instances.VISIBLE}=1", null, "${Instances.BEGIN} ASC",
        )?.use { c ->
            while (c.moveToNext()) {
                val calendar = c.getLong(3)
                if (calendar.toString() in hidden) continue
                val status = if (c.isNull(5)) -1 else c.getInt(5)
                val self = if (c.isNull(6)) -1 else c.getInt(6)
                if (status == Events.STATUS_CANCELED || self == Attendees.ATTENDEE_STATUS_DECLINED) continue
                val raw = c.getString(2) ?: ""
                val tentative = status == Events.STATUS_TENTATIVE ||
                    self == Attendees.ATTENDEE_STATUS_TENTATIVE || TENTATIVE.containsMatchIn(raw)
                val title = TENTATIVE.replace(raw, "").trim().trim('-', '–', '—', '|', ':').trim()
                if (c.getInt(4) == 1) {
                    val start = localMidnight(c.getLong(0), zone)
                    val end = localMidnight(c.getLong(1), zone)
                    if (end > now && start < now + 24 * 3600_000L) {
                        allDay += Row(start, end, title, calendar, true, tentative)
                    }
                } else if (c.getLong(0) > now) {
                    timed += Row(c.getLong(0), c.getLong(1), title, calendar, false, tentative)
                }
            }
        }
        val rows = allDay.take(MAX_ALLDAY) + timed.take(MAX_EVENTS - minOf(allDay.size, MAX_ALLDAY))
        return encode(context, prefs, rows)
    }

    private fun localMidnight(utcMillis: Long, zone: ZoneId): Long =
        Instant.ofEpochMilli(utcMillis).atZone(ZoneOffset.UTC).toLocalDate().atStartOfDay(zone).toInstant().toEpochMilli()

    private fun encode(context: Context, prefs: Prefs, rows: List<Row>): Payload {
        val known = calendars(context).associateBy { it.id }
        val index = LinkedHashMap<Long, Int>()
        val events = ByteArrayOutputStream()
        for (r in rows) {
            val cal = index.getOrPut(r.calendar) { if (index.size < MAX_CALS) index.size else 0 }
            val start = (r.start / 1000).toInt()
            val minutes = ((r.end - r.start) / 60000).coerceIn(0, 65535).toInt()
            val title = utf8Prefix(r.title, TITLE_BYTES)
            events.write(byteArrayOf(start.toByte(), (start shr 8).toByte(), (start shr 16).toByte(), (start shr 24).toByte()))
            events.write(minutes and 0xFF)
            events.write(minutes shr 8)
            events.write(cal)
            events.write((if (r.tentative) FLAG_TENTATIVE else 0) or (if (r.allDay) FLAG_ALLDAY else 0))
            events.write(title.size)
            events.write(title)
        }
        val cals = ByteArrayOutputStream()
        for ((id, _) in index.entries.take(MAX_CALS)) {
            val info = known[id]
            val name = ascii(info?.name ?: "").uppercase(Locale.ROOT).take(NAME_CHARS).toByteArray()
            cals.write(pebbleColor(info?.color ?: 0xFFFFAA00.toInt()))
            cals.write(prefs.shape(id))
            cals.write(name.size)
            cals.write(name)
        }
        return Payload(events.toByteArray(), cals.toByteArray())
    }

    private fun utf8Prefix(s: String, max: Int): ByteArray {
        val b = s.toByteArray()
        if (b.size <= max) return b
        var n = max
        while (n > 0 && (b[n].toInt() and 0xC0) == 0x80) n--
        return b.copyOf(n)
    }

    private fun ascii(s: String) =
        Normalizer.normalize(s, Normalizer.Form.NFD).replace(Regex("\\p{M}+"), "").replace(Regex("[^\\x20-\\x7E]"), "")

    fun pebbleColor(argb: Int): Int {
        var r = ((argb shr 16 and 0xFF) + 42) / 85
        var g = ((argb shr 8 and 0xFF) + 42) / 85
        var b = ((argb and 0xFF) + 42) / 85
        while (maxOf(r, g, b) < 3) {
            if (r == 0 && g == 0 && b == 0) { r = 1; g = 1; b = 1 }
            r = if (r > 0) r + 1 else 0
            g = if (g > 0) g + 1 else 0
            b = if (b > 0) b + 1 else 0
        }
        return 0xC0 or (r.coerceAtMost(3) shl 4) or (g.coerceAtMost(3) shl 2) or b.coerceAtMost(3)
    }
}
