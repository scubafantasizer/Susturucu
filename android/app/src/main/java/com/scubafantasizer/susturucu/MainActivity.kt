package com.scubafantasizer.susturucu

import android.Manifest
import android.content.pm.PackageManager
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.widget.*
import androidx.appcompat.app.AppCompatActivity
import androidx.core.app.ActivityCompat
import androidx.core.content.ContextCompat

class MainActivity : AppCompatActivity() {

    private val engine = AudioEngine()
    private val handler = Handler(Looper.getMainLooper())

    private lateinit var btnToggle: Button
    private lateinit var btnCalibrate: Button
    private lateinit var tvStatus: TextView
    private lateinit var tvDelay: TextView
    private lateinit var switchEnabled: Switch

    private val PERMISSION_REQUEST = 101

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        setContentView(R.layout.activity_main)

        btnToggle    = findViewById(R.id.btnToggle)
        btnCalibrate = findViewById(R.id.btnCalibrate)
        tvStatus     = findViewById(R.id.tvStatus)
        tvDelay      = findViewById(R.id.tvDelay)
        switchEnabled = findViewById(R.id.switchEnabled)

        btnCalibrate.setOnClickListener { requestPermissionAndCalibrate() }

        switchEnabled.setOnCheckedChangeListener { _, checked ->
            engine.nativeSetEnabled(checked)
            tvStatus.text = if (checked) "● Active" else "○ Standby"
        }

        checkPermissionAndStart()
        startPolling()
    }

    private fun checkPermissionAndStart() {
        if (ContextCompat.checkSelfPermission(this, Manifest.permission.RECORD_AUDIO)
            == PackageManager.PERMISSION_GRANTED) {
            startEngine()
        } else {
            ActivityCompat.requestPermissions(
                this,
                arrayOf(Manifest.permission.RECORD_AUDIO),
                PERMISSION_REQUEST
            )
        }
    }

    private fun requestPermissionAndCalibrate() {
        if (ContextCompat.checkSelfPermission(this, Manifest.permission.RECORD_AUDIO)
            == PackageManager.PERMISSION_GRANTED) {
            engine.nativeStartCalibration()
            tvStatus.text = "Calibrating…"
            btnCalibrate.isEnabled = false
        }
    }

    private fun startEngine() {
        val ok = engine.nativeStart()
        tvStatus.text = if (ok) "○ Standby" else "Engine failed to start"
    }

    // Poll calibration state every 250 ms to update UI
    private fun startPolling() {
        handler.postDelayed(object : Runnable {
            override fun run() {
                val state = engine.nativeCalibrationState()
                when (state) {
                    AudioEngine.STATE_DONE -> {
                        val d = engine.nativeCalibrationDelaySamples()
                        val ms = d / 48.0f
                        tvDelay.text = "Hardware delay: ${ms.format(1)} ms ($d samples)"
                        btnCalibrate.isEnabled = true
                        if (!switchEnabled.isChecked)
                            tvStatus.text = "Calibrated — toggle to activate"
                    }
                    AudioEngine.STATE_FAILED -> {
                        tvDelay.text = "Calibration failed — try quieter environment"
                        btnCalibrate.isEnabled = true
                        tvStatus.text = "○ Standby"
                    }
                    AudioEngine.STATE_PLAYING,
                    AudioEngine.STATE_CORRELATING -> {
                        tvStatus.text = "Calibrating…"
                    }
                    else -> { /* Idle — no update needed */ }
                }
                handler.postDelayed(this, 250)
            }
        }, 250)
    }

    override fun onRequestPermissionsResult(
        requestCode: Int, permissions: Array<out String>, grantResults: IntArray
    ) {
        super.onRequestPermissionsResult(requestCode, permissions, grantResults)
        if (requestCode == PERMISSION_REQUEST &&
            grantResults.isNotEmpty() &&
            grantResults[0] == PackageManager.PERMISSION_GRANTED) {
            startEngine()
        }
    }

    override fun onDestroy() {
        handler.removeCallbacksAndMessages(null)
        engine.nativeStop()
        super.onDestroy()
    }

    private fun Float.format(digits: Int) = "%.${digits}f".format(this)
}
