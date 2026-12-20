package io.github.roiarthurb.orbital

import android.content.Context
import android.content.Intent
import android.net.Uri
import android.util.Base64
import org.json.JSONArray
import org.json.JSONObject
import java.util.UUID

object Pebble {
    val APP_UUID: UUID = UUID.fromString("93292f64-f96f-48ea-9a24-daff6e53c61a")

    const val ACTION_SEND = "com.getpebble.action.app.SEND"

    private const val KEY_BASE = 10000
    const val KEY_EVENTS = KEY_BASE
    const val KEY_CALS = KEY_BASE + 1
    const val KEY_PLANET = KEY_BASE + 2
    const val KEY_SPIN = KEY_BASE + 3
    const val KEY_UNIT = KEY_BASE + 4
    const val KEY_GOAL = KEY_BASE + 5
    const val KEY_SUNRISE = KEY_BASE + 6
    const val KEY_SUNSET = KEY_BASE + 7

    class Dict {
        val json = JSONArray()

        fun bytes(key: Int, value: ByteArray) = apply {
            json.put(
                JSONObject().put("key", key).put("type", "bytes").put("length", value.size)
                    .put("value", Base64.encodeToString(value, Base64.NO_WRAP))
            )
        }

        fun int(key: Int, value: Int, length: Int = 4) = apply {
            json.put(JSONObject().put("key", key).put("type", "int").put("length", length).put("value", value))
        }
    }

    private val PROVIDERS = listOf("com.getpebble.android.provider", "com.getpebble.android.provider.basalt")

    fun state(context: Context): Pair<Boolean, Boolean>? = PROVIDERS.firstNotNullOfOrNull { a ->
        runCatching {
            context.contentResolver.query(Uri.parse("content://$a/state"), null, null, null, null)?.use {
                if (it.moveToFirst()) (it.getInt(0) == 1) to (it.getInt(1) == 1) else null
            }
        }.getOrNull()
    }

    fun send(context: Context, dict: Dict) {
        val intent = Intent(ACTION_SEND)
            .putExtra("uuid", APP_UUID)
            .putExtra("transaction_id", -1)
            .putExtra("msg_data", dict.json.toString())
        context.sendBroadcast(intent)
    }
}
