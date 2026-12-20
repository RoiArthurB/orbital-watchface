package io.github.roiarthurb.orbital

import android.Manifest
import android.app.Activity
import android.content.pm.PackageManager
import android.graphics.Color
import android.os.Bundle
import android.text.Editable
import android.text.InputType
import android.text.TextWatcher
import android.view.View
import android.widget.AdapterView
import android.widget.ArrayAdapter
import android.widget.Button
import android.widget.CheckBox
import android.widget.EditText
import android.widget.LinearLayout
import android.widget.RadioButton
import android.widget.RadioGroup
import android.widget.ScrollView
import android.widget.Spinner
import android.widget.TextView

class SettingsActivity : Activity() {
    private lateinit var prefs: Prefs
    private lateinit var root: LinearLayout
    private lateinit var status: TextView
    private lateinit var calendarBox: LinearLayout
    private lateinit var goalInput: EditText

    private val dp get() = resources.displayMetrics.density

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        prefs = Prefs(this)
        root = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            val p = (16 * dp).toInt()
            setPadding(p, p, p, p)
        }
        setContentView(ScrollView(this).apply {
            fitsSystemWindows = true
            addView(root)
        })
        build()
        requestPermissions(
            arrayOf(Manifest.permission.READ_CALENDAR, Manifest.permission.ACCESS_COARSE_LOCATION), 1
        )
    }

    override fun onResume() {
        super.onResume()
        refreshCalendars()
        if (granted(Manifest.permission.READ_CALENDAR)) SyncJob.schedule(this)
    }

    override fun onRequestPermissionsResult(requestCode: Int, permissions: Array<out String>, results: IntArray) {
        refreshCalendars()
        if (granted(Manifest.permission.READ_CALENDAR)) {
            SyncJob.schedule(this)
            send()
        }
    }

    private fun granted(p: String) = checkSelfPermission(p) == PackageManager.PERMISSION_GRANTED

    private fun header(text: String) = root.addView(TextView(this).apply {
        this.text = text
        textSize = 13f
        setTextColor(Color.rgb(0xFF, 0xAA, 0x00))
        setPadding(0, (20 * dp).toInt(), 0, (6 * dp).toInt())
    })

    private fun spinner(items: List<String>, selected: Int, onPick: (Int) -> Unit) = Spinner(this).apply {
        adapter = ArrayAdapter(this@SettingsActivity, android.R.layout.simple_spinner_dropdown_item, items)
        setSelection(selected.coerceIn(0, items.size - 1))
        onItemSelectedListener = object : AdapterView.OnItemSelectedListener {
            override fun onItemSelected(parent: AdapterView<*>?, view: View?, position: Int, id: Long) {
                onPick(position)
            }

            override fun onNothingSelected(parent: AdapterView<*>?) = Unit
        }
    }

    private fun build() {
        header("PLANET")
        root.addView(spinner(PLANETS, prefs.planet) { prefs.planet = it })
        root.addView(CheckBox(this).apply {
            text = "Spin the planet when I flick my wrist"
            isChecked = prefs.spin
            setOnCheckedChangeListener { _, v -> prefs.spin = v }
        })

        header("DISTANCE BAR")
        val km = RadioButton(this).apply { text = "Kilometres"; id = View.generateViewId() }
        val steps = RadioButton(this).apply { text = "Steps"; id = View.generateViewId() }
        root.addView(RadioGroup(this).apply {
            orientation = RadioGroup.HORIZONTAL
            addView(km)
            addView(steps)
            check(if (prefs.unit == Prefs.UNIT_STEPS) steps.id else km.id)
            setOnCheckedChangeListener { _, checked ->
                prefs.unit = if (checked == steps.id) Prefs.UNIT_STEPS else Prefs.UNIT_KM
                showGoal()
            }
        })
        goalInput = EditText(this).apply {
            addTextChangedListener(object : TextWatcher {
                override fun afterTextChanged(s: Editable?) {
                    val v = s?.toString()?.replace(',', '.')?.toFloatOrNull() ?: return
                    if (v <= 0) return
                    if (prefs.unit == Prefs.UNIT_STEPS) prefs.goalSteps = v.toInt() else prefs.goalKm = v
                }

                override fun beforeTextChanged(s: CharSequence?, a: Int, b: Int, c: Int) = Unit
                override fun onTextChanged(s: CharSequence?, a: Int, b: Int, c: Int) = Unit
            })
        }
        root.addView(goalInput)
        showGoal()

        header("DAY AND NIGHT")
        val manual = LinearLayout(this).apply { orientation = LinearLayout.HORIZONTAL }
        val lat = coordinate("Latitude", prefs.lat) { prefs.lat = it }
        val lon = coordinate("Longitude", prefs.lon) { prefs.lon = it }
        manual.addView(lat, LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1f))
        manual.addView(lon, LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1f))
        root.addView(CheckBox(this).apply {
            text = "Use my phone's location"
            isChecked = prefs.useLocation
            manual.visibility = if (isChecked) View.GONE else View.VISIBLE
            setOnCheckedChangeListener { _, v ->
                prefs.useLocation = v
                manual.visibility = if (v) View.GONE else View.VISIBLE
            }
        })
        root.addView(manual)

        header("CALENDARS")
        calendarBox = LinearLayout(this).apply { orientation = LinearLayout.VERTICAL }
        root.addView(calendarBox)

        root.addView(Button(this).apply {
            text = "Send to watch now"
            setOnClickListener { send() }
        })
        status = TextView(this).apply { setPadding(0, (8 * dp).toInt(), 0, 0) }
        root.addView(status)
        root.addView(TextView(this).apply {
            text = "In Gadgetbridge, turn on third-party app access (PebbleKit) in the Pebble settings."
            textSize = 12f
            alpha = 0.7f
            setPadding(0, (16 * dp).toInt(), 0, 0)
        })
    }

    private fun coordinate(hint: String, value: Float, save: (Float) -> Unit) = EditText(this).apply {
        this.hint = hint
        inputType = InputType.TYPE_CLASS_NUMBER or InputType.TYPE_NUMBER_FLAG_DECIMAL or InputType.TYPE_NUMBER_FLAG_SIGNED
        if (!value.isNaN()) setText(value.toString())
        addTextChangedListener(object : TextWatcher {
            override fun afterTextChanged(s: Editable?) {
                s?.toString()?.replace(',', '.')?.toFloatOrNull()?.let(save)
            }

            override fun beforeTextChanged(s: CharSequence?, a: Int, b: Int, c: Int) = Unit
            override fun onTextChanged(s: CharSequence?, a: Int, b: Int, c: Int) = Unit
        })
    }

    private fun showGoal() {
        val stepsMode = prefs.unit == Prefs.UNIT_STEPS
        goalInput.hint = if (stepsMode) "Daily steps goal" else "Daily distance goal (km)"
        goalInput.inputType = if (stepsMode) InputType.TYPE_CLASS_NUMBER
        else InputType.TYPE_CLASS_NUMBER or InputType.TYPE_NUMBER_FLAG_DECIMAL
        goalInput.setText(if (stepsMode) prefs.goalSteps.toString() else prefs.goalKm.toString())
    }

    private fun refreshCalendars() {
        calendarBox.removeAllViews()
        if (!granted(Manifest.permission.READ_CALENDAR)) {
            calendarBox.addView(TextView(this).apply { text = "Allow calendar access to pick calendars." })
            return
        }
        val hidden = prefs.hidden.toMutableSet()
        for (cal in CalendarReader.calendars(this)) {
            val row = LinearLayout(this).apply { orientation = LinearLayout.HORIZONTAL }
            row.addView(CheckBox(this).apply {
                text = cal.name
                setTextColor(cal.color or 0xFF000000.toInt())
                isChecked = cal.id.toString() !in hidden
                setOnCheckedChangeListener { _, v ->
                    if (v) hidden -= cal.id.toString() else hidden += cal.id.toString()
                    prefs.hidden = hidden.toSet()
                }
            }, LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1f))
            row.addView(spinner(SHAPES, prefs.shape(cal.id)) { prefs.setShape(cal.id, it) })
            calendarBox.addView(row)
        }
    }

    private fun send() {
        status.text = "Sending…"
        Thread {
            val ok = Sync.run(applicationContext)
            val gb = Pebble.state(applicationContext)
            runOnUiThread {
                status.text = when {
                    !ok -> "Calendar access is needed first."
                    gb == null -> "Sent, but Gadgetbridge didn't answer. Is it installed and running?"
                    !gb.first -> "Sent, but Gadgetbridge says the watch isn't connected."
                    !gb.second -> "Gadgetbridge is blocking it. In the Pebble's settings, open Developer, turn on \"Allow 3rd party Android App access\", then disconnect and reconnect the watch."
                    else -> "Sent. The watch updates within a few seconds."
                }
            }
        }.start()
    }

    companion object {
        private val PLANETS = listOf("Globe", "Ringed", "Geodesic", "Dot sphere", "Banded", "Cratered moon", "Random each day")
        private val SHAPES = listOf("Square", "Circle", "Diamond", "Triangle")
    }
}
