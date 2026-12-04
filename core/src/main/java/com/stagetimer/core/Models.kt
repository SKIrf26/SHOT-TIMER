package com.stagetimer.core

import org.json.JSONArray
import org.json.JSONObject
import java.text.SimpleDateFormat
import java.util.Date
import java.util.Locale
import java.util.UUID

enum class StartMode(val label: String) {
    RANDOM("Random delay"),
    FIXED("Fixed delay"),
    INSTANT("Instant"),
    LISTEN("Listen only (no beep)"),
}

data class TimerSettings(
    val startMode: StartMode = StartMode.RANDOM,
    val delayMinSec: Double = 2.0,
    val delayMaxSec: Double = 5.0,
    val fixedDelaySec: Double = 3.0,
    /** Shot detection threshold in dBFS. Lower = more sensitive. */
    val thresholdDb: Float = -12f,
    /** After a shot, ignore new onsets for this long (echo / recoil rejection). */
    val echoRejectMs: Int = 60,
    /** Ignore sounds much quieter than the last shot that arrive within half a second (berm echoes). */
    val echoLevelFilter: Boolean = true,
    val beepFreqHz: Int = 2000,
    val beepDurationMs: Int = 400,
    val parEnabled: Boolean = false,
    val parTimesSec: List<Double> = emptyList(),
    /** Stop automatically after this many seconds with no shots. 0 = off. */
    val autoStopSec: Int = 0,
    /** Stop automatically after this many shots. 0 = off. */
    val maxShots: Int = 0,
    val vibrateOnStart: Boolean = true,
    val outdoorTheme: Boolean = false,
)

data class Shot(val timeSec: Double, val peakDb: Float)

data class ShotString(
    val id: String = UUID.randomUUID().toString(),
    val createdAt: Long = System.currentTimeMillis(),
    val device: String = "phone",
    val mode: StartMode = StartMode.RANDOM,
    val shots: List<Shot> = emptyList(),
    val parTimesSec: List<Double> = emptyList(),
    val stageName: String = "",
    val points: Double? = null,
    val penaltySec: Double = 0.0,
    val notes: String = "",
    val beepSynced: Boolean = true,
) {
    val rawTime: Double get() = shots.lastOrNull()?.timeSec ?: 0.0
    val firstShot: Double? get() = shots.firstOrNull()?.timeSec
    val splits: List<Double> get() = shots.zipWithNext { a, b -> b.timeSec - a.timeSec }
    val bestSplit: Double? get() = splits.minOrNull()
    val worstSplit: Double? get() = splits.maxOrNull()
    val avgSplit: Double? get() = splits.takeIf { it.isNotEmpty() }?.average()
    val finalTime: Double get() = rawTime + penaltySec
    val hitFactor: Double? get() = points?.let { p -> if (rawTime > 0.0) p / rawTime else null }

    fun toJson(): JSONObject {
        val o = JSONObject()
        o.put("id", id)
        o.put("createdAt", createdAt)
        o.put("device", device)
        o.put("mode", mode.name)
        val arr = JSONArray()
        for (s in shots) {
            val so = JSONObject()
            so.put("t", s.timeSec)
            so.put("db", s.peakDb.toDouble())
            arr.put(so)
        }
        o.put("shots", arr)
        val par = JSONArray()
        for (p in parTimesSec) par.put(p)
        o.put("par", par)
        o.put("stage", stageName)
        points?.let { o.put("points", it) }
        o.put("penalty", penaltySec)
        o.put("notes", notes)
        o.put("synced", beepSynced)
        return o
    }

    companion object {
        fun fromJson(o: JSONObject): ShotString {
            val shotsArr = o.optJSONArray("shots") ?: JSONArray()
            val shots = (0 until shotsArr.length()).map { i ->
                val s = shotsArr.getJSONObject(i)
                Shot(s.getDouble("t"), s.optDouble("db", 0.0).toFloat())
            }
            val parArr = o.optJSONArray("par") ?: JSONArray()
            val par = (0 until parArr.length()).map { parArr.getDouble(it) }
            val mode = try {
                StartMode.valueOf(o.optString("mode", StartMode.RANDOM.name))
            } catch (e: IllegalArgumentException) {
                StartMode.RANDOM
            }
            return ShotString(
                id = o.optString("id", UUID.randomUUID().toString()),
                createdAt = o.optLong("createdAt", System.currentTimeMillis()),
                device = o.optString("device", "phone"),
                mode = mode,
                shots = shots,
                parTimesSec = par,
                stageName = o.optString("stage", ""),
                points = if (o.has("points")) o.getDouble("points") else null,
                penaltySec = o.optDouble("penalty", 0.0),
                notes = o.optString("notes", ""),
                beepSynced = o.optBoolean("synced", true),
            )
        }
    }
}

object SyncPaths {
    const val STRING = "/stagetimer/string"
}

object Fmt {
    /** Seconds with two decimals, or "--". */
    fun t(v: Double?): String = if (v == null) "--" else String.format(Locale.US, "%.2f", v)

    /** Number without trailing zeros (for text fields). */
    fun num(v: Double): String {
        val s = String.format(Locale.US, "%.2f", v)
        return s.trimEnd('0').trimEnd('.')
    }

    fun db(v: Float): String = String.format(Locale.US, "%.0f", v)

    fun date(ms: Long): String = SimpleDateFormat("EEE MMM d, h:mm a", Locale.getDefault()).format(Date(ms))

    fun parseNumbers(text: String): List<Double> =
        text.split(',', ';', ' ', '\n')
            .mapNotNull { it.trim().toDoubleOrNull() }
            .filter { it > 0.0 }
            .sorted()
}

fun TimerSettings.summary(): String {
    val start = when (startMode) {
        StartMode.RANDOM -> "Random ${Fmt.num(delayMinSec)}–${Fmt.num(delayMaxSec)} s"
        StartMode.FIXED -> "Delay ${Fmt.num(fixedDelaySec)} s"
        StartMode.INSTANT -> "Instant start"
        StartMode.LISTEN -> "Listen only"
    }
    val parts = mutableListOf(start)
    if (parEnabled && parTimesSec.isNotEmpty() && startMode != StartMode.LISTEN) {
        parts += "Par " + parTimesSec.joinToString(" / ") { Fmt.t(it) }
    }
    parts += "Sens ${Fmt.db(thresholdDb)} dB"
    if (autoStopSec > 0) parts += "Auto-stop ${autoStopSec}s"
    return parts.joinToString(" · ")
}

fun ShotString.summaryText(): String {
    val sb = StringBuilder()
    sb.append(stageName.ifBlank { "Shot string" }).append(" — ").append(Fmt.date(createdAt)).append('\n')
    sb.append("Shots: ${shots.size}   Time: ${Fmt.t(rawTime)} s   First: ${Fmt.t(firstShot)} s\n")
    if (splits.isNotEmpty()) {
        sb.append("Splits avg ${Fmt.t(avgSplit)}  best ${Fmt.t(bestSplit)}  worst ${Fmt.t(worstSplit)}\n")
    }
    if (penaltySec != 0.0) sb.append("Penalties: +${Fmt.num(penaltySec)} s   Final: ${Fmt.t(finalTime)} s\n")
    points?.let { sb.append("Points: ${Fmt.num(it)}   Hit factor: ${hitFactor?.let { h -> String.format(Locale.US, "%.4f", h) } ?: "--"}\n") }
    shots.forEachIndexed { i, s ->
        val split = if (i == 0) "" else "  (+${Fmt.t(s.timeSec - shots[i - 1].timeSec)})"
        sb.append("#${i + 1}  ${Fmt.t(s.timeSec)}$split\n")
    }
    if (notes.isNotBlank()) sb.append("Notes: ").append(notes).append('\n')
    return sb.toString()
}

fun List<ShotString>.toCsv(): String {
    val sb = StringBuilder("date,stage,device,shot,time_s,split_s,peak_db,total_s,penalty_s,final_s,points,hit_factor\n")
    fun q(s: String) = "\"" + s.replace("\"", "\"\"") + "\""
    for (str in this) {
        val hf = str.hitFactor?.let { String.format(Locale.US, "%.4f", it) } ?: ""
        val pts = str.points?.let { Fmt.num(it) } ?: ""
        if (str.shots.isEmpty()) {
            sb.append("${q(Fmt.date(str.createdAt))},${q(str.stageName)},${str.device},0,,,,0.00,${Fmt.num(str.penaltySec)},${Fmt.t(str.finalTime)},$pts,$hf\n")
        }
        str.shots.forEachIndexed { i, s ->
            val split = if (i == 0) "" else Fmt.t(s.timeSec - str.shots[i - 1].timeSec)
            sb.append("${q(Fmt.date(str.createdAt))},${q(str.stageName)},${str.device},${i + 1},${Fmt.t(s.timeSec)},$split,${Fmt.db(s.peakDb)},")
            sb.append("${Fmt.t(str.rawTime)},${Fmt.num(str.penaltySec)},${Fmt.t(str.finalTime)},$pts,$hf\n")
        }
    }
    return sb.toString()
}
