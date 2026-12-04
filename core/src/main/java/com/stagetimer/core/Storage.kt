package com.stagetimer.core

import android.content.Context
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asStateFlow
import org.json.JSONArray
import java.io.File

/** All saved shot strings, kept in one JSON file. */
class StringRepository private constructor(context: Context) {
    private val file = File(context.filesDir, "strings.json")
    private val lock = Any()
    private val _strings = MutableStateFlow(load())
    val strings: StateFlow<List<ShotString>> = _strings.asStateFlow()

    private fun load(): List<ShotString> = try {
        if (!file.exists()) {
            emptyList()
        } else {
            val arr = JSONArray(file.readText())
            (0 until arr.length()).map { ShotString.fromJson(arr.getJSONObject(it)) }
                .sortedByDescending { it.createdAt }
        }
    } catch (e: Exception) {
        emptyList()
    }

    fun get(id: String): ShotString? = _strings.value.firstOrNull { it.id == id }

    fun save(s: ShotString) {
        synchronized(lock) {
            val list = (_strings.value.filterNot { it.id == s.id } + s).sortedByDescending { it.createdAt }
            commit(list)
        }
    }

    fun delete(id: String) {
        synchronized(lock) {
            commit(_strings.value.filterNot { it.id == id })
        }
    }

    private fun commit(list: List<ShotString>) {
        _strings.value = list
        try {
            val arr = JSONArray()
            for (s in list) arr.put(s.toJson())
            val tmp = File(file.parentFile, "strings.json.tmp")
            tmp.writeText(arr.toString())
            if (!tmp.renameTo(file)) {
                file.writeText(arr.toString())
                tmp.delete()
            }
        } catch (_: Exception) {
        }
    }

    companion object {
        @Volatile private var instance: StringRepository? = null

        fun get(context: Context): StringRepository =
            instance ?: synchronized(this) {
                instance ?: StringRepository(context.applicationContext).also { instance = it }
            }
    }
}

class SettingsStore(context: Context) {
    private val prefs = context.applicationContext.getSharedPreferences("timer_settings", Context.MODE_PRIVATE)

    fun load(defaults: TimerSettings = TimerSettings()): TimerSettings {
        val d = defaults
        val mode = try {
            StartMode.valueOf(prefs.getString("mode", d.startMode.name) ?: d.startMode.name)
        } catch (e: IllegalArgumentException) {
            d.startMode
        }
        return TimerSettings(
            startMode = mode,
            delayMinSec = prefs.getFloat("delayMin", d.delayMinSec.toFloat()).toDouble(),
            delayMaxSec = prefs.getFloat("delayMax", d.delayMaxSec.toFloat()).toDouble(),
            fixedDelaySec = prefs.getFloat("delayFixed", d.fixedDelaySec.toFloat()).toDouble(),
            thresholdDb = prefs.getFloat("threshold", d.thresholdDb),
            echoRejectMs = prefs.getInt("echo", d.echoRejectMs),
            echoLevelFilter = prefs.getBoolean("echoLevel", d.echoLevelFilter),
            beepFreqHz = prefs.getInt("beepFreq", d.beepFreqHz),
            beepDurationMs = prefs.getInt("beepDur", d.beepDurationMs),
            parEnabled = prefs.getBoolean("parOn", d.parEnabled),
            parTimesSec = Fmt.parseNumbers(prefs.getString("pars", "") ?: ""),
            autoStopSec = prefs.getInt("autoStop", d.autoStopSec),
            maxShots = prefs.getInt("maxShots", d.maxShots),
            vibrateOnStart = prefs.getBoolean("vibrate", d.vibrateOnStart),
            outdoorTheme = prefs.getBoolean("outdoor", d.outdoorTheme),
        )
    }

    fun save(s: TimerSettings) {
        prefs.edit()
            .putString("mode", s.startMode.name)
            .putFloat("delayMin", s.delayMinSec.toFloat())
            .putFloat("delayMax", s.delayMaxSec.toFloat())
            .putFloat("delayFixed", s.fixedDelaySec.toFloat())
            .putFloat("threshold", s.thresholdDb)
            .putInt("echo", s.echoRejectMs)
            .putBoolean("echoLevel", s.echoLevelFilter)
            .putInt("beepFreq", s.beepFreqHz)
            .putInt("beepDur", s.beepDurationMs)
            .putBoolean("parOn", s.parEnabled)
            .putString("pars", s.parTimesSec.joinToString(",") { Fmt.num(it) })
            .putInt("autoStop", s.autoStopSec)
            .putInt("maxShots", s.maxShots)
            .putBoolean("vibrate", s.vibrateOnStart)
            .putBoolean("outdoor", s.outdoorTheme)
            .apply()
    }
}
