package io.github.roiarthurb.orbital

import android.Manifest
import android.content.Context
import android.content.pm.PackageManager
import android.location.LocationManager
import java.time.LocalDate
import java.time.ZoneId

object Sync {
    fun run(context: Context): Boolean {
        if (context.checkSelfPermission(Manifest.permission.READ_CALENDAR) != PackageManager.PERMISSION_GRANTED) return false
        val prefs = Prefs(context)
        val payload = CalendarReader.read(context, prefs, System.currentTimeMillis())
        val (rise, set) = sunTimes(context, prefs)
        val dict = Pebble.Dict()
            .bytes(Pebble.KEY_CALS, payload.calendars)
            .bytes(Pebble.KEY_EVENTS, payload.events)
            .int(Pebble.KEY_PLANET, prefs.planet, 1)
            .int(Pebble.KEY_SPIN, if (prefs.spin) 1 else 0, 1)
            .int(Pebble.KEY_UNIT, prefs.unit, 1)
            .int(Pebble.KEY_GOAL, prefs.goal)
            .int(Pebble.KEY_SUNRISE, rise, 2)
            .int(Pebble.KEY_SUNSET, set, 2)
        Pebble.send(context, dict)
        return true
    }

    private fun sunTimes(context: Context, prefs: Prefs): Pair<Int, Int> {
        if (prefs.useLocation) refreshLocation(context, prefs)
        val lat = prefs.lat
        val lon = prefs.lon
        if (lat.isNaN() || lon.isNaN()) return 360 to 1080
        return Sun.times(lat.toDouble(), lon.toDouble(), LocalDate.now(), ZoneId.systemDefault()) ?: (360 to 1080)
    }

    private fun refreshLocation(context: Context, prefs: Prefs) {
        if (context.checkSelfPermission(Manifest.permission.ACCESS_COARSE_LOCATION) != PackageManager.PERMISSION_GRANTED) return
        val lm = context.getSystemService(LocationManager::class.java) ?: return
        val best = lm.getProviders(true).mapNotNull {
            try {
                lm.getLastKnownLocation(it)
            } catch (e: SecurityException) {
                null
            }
        }.maxByOrNull { it.time } ?: return
        prefs.lat = best.latitude.toFloat()
        prefs.lon = best.longitude.toFloat()
    }
}
