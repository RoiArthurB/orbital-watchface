package io.github.roiarthurb.orbital

import java.time.Instant
import java.time.LocalDate
import java.time.ZoneId
import kotlin.math.PI
import kotlin.math.abs
import kotlin.math.acos
import kotlin.math.asin
import kotlin.math.cos
import kotlin.math.sin

object Sun {
    private fun rad(d: Double) = d * PI / 180
    private fun deg(r: Double) = r * 180 / PI

    fun times(lat: Double, lon: Double, date: LocalDate, zone: ZoneId): Pair<Int, Int>? {
        val n = date.toEpochDay() - 10957
        val jStar = n - lon / 360
        val m = (357.5291 + 0.98560028 * jStar).mod(360.0)
        val c = 1.9148 * sin(rad(m)) + 0.02 * sin(rad(2 * m)) + 0.0003 * sin(rad(3 * m))
        val l = (m + c + 180 + 102.9372).mod(360.0)
        val transit = 2451545.0 + jStar + 0.0053 * sin(rad(m)) - 0.0069 * sin(rad(2 * l))
        val decl = asin(sin(rad(l)) * sin(rad(23.4397)))
        val cosW = (sin(rad(-0.833)) - sin(rad(lat)) * sin(decl)) / (cos(rad(lat)) * cos(decl))
        if (abs(cosW) > 1) return null
        val w = deg(acos(cosW)) / 360
        return minutes(transit - w, zone) to minutes(transit + w, zone)
    }

    private fun minutes(julian: Double, zone: ZoneId): Int {
        val ms = ((julian - 2440587.5) * 86400000).toLong()
        val t = Instant.ofEpochMilli(ms).atZone(zone)
        return t.hour * 60 + t.minute
    }
}
