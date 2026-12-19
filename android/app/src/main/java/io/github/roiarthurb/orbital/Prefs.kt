package io.github.roiarthurb.orbital

import android.content.Context

class Prefs(context: Context) {
    private val sp = context.getSharedPreferences("orbital", Context.MODE_PRIVATE)

    var planet: Int
        get() = sp.getInt("planet", 0)
        set(v) = sp.edit().putInt("planet", v).apply()

    var spin: Boolean
        get() = sp.getBoolean("spin", false)
        set(v) = sp.edit().putBoolean("spin", v).apply()

    var unit: Int
        get() = sp.getInt("unit", UNIT_KM)
        set(v) = sp.edit().putInt("unit", v).apply()

    var goalKm: Float
        get() = sp.getFloat("goal_km", 7f)
        set(v) = sp.edit().putFloat("goal_km", v).apply()

    var goalSteps: Int
        get() = sp.getInt("goal_steps", 10000)
        set(v) = sp.edit().putInt("goal_steps", v).apply()

    var useLocation: Boolean
        get() = sp.getBoolean("use_location", true)
        set(v) = sp.edit().putBoolean("use_location", v).apply()

    var lat: Float
        get() = sp.getFloat("lat", Float.NaN)
        set(v) = sp.edit().putFloat("lat", v).apply()

    var lon: Float
        get() = sp.getFloat("lon", Float.NaN)
        set(v) = sp.edit().putFloat("lon", v).apply()

    var hidden: Set<String>
        get() = sp.getStringSet("hidden", emptySet()) ?: emptySet()
        set(v) = sp.edit().putStringSet("hidden", v).apply()

    fun shape(calendarId: Long): Int = sp.getInt("shape_$calendarId", (calendarId % 4).toInt())

    fun setShape(calendarId: Long, shape: Int) = sp.edit().putInt("shape_$calendarId", shape).apply()

    val goal: Int
        get() = if (unit == UNIT_STEPS) goalSteps else (goalKm * 1000).toInt()

    companion object {
        const val UNIT_KM = 0
        const val UNIT_STEPS = 1
    }
}
