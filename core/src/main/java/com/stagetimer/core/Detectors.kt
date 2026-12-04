package com.stagetimer.core

import kotlin.math.PI
import kotlin.math.abs
import kotlin.math.cos
import kotlin.math.log10
import kotlin.math.max
import kotlin.math.pow

object AudioMath {
    fun dbToAmp(db: Float): Float = (32768.0 * 10.0.pow(db / 20.0)).toFloat()

    fun ampToDb(amp: Float): Float = (20.0 * log10(max(amp.toDouble(), 1.0) / 32768.0)).toFloat()

    fun firstAbove(buf: FloatArray, n: Int, threshold: Float): Int {
        for (i in 0 until n) if (abs(buf[i]) >= threshold) return i
        return 0
    }
}

/**
 * Detects gunshot onsets in a stream of high-pass-filtered audio frames.
 *
 * A shot is registered when, in one frame:
 *  - the peak level crosses the threshold, and
 *  - the frame's RMS jumps well above the recent background (sharp onset; rejects
 *    sustained noise and the reverberant tail of the previous shot), and
 *  - enough time has passed since the previous shot (echo / recoil rejection).
 * The reported time is the first sample in the frame that crosses the threshold.
 */
class ShotDetector {
    data class Detection(val sample: Long, val peakDb: Float)

    @Volatile var thresholdDb: Float = -12f
    @Volatile var echoRejectMs: Int = 60
    /** Required jump in RMS over the background (2.0 = +6 dB). */
    var riseRatio: Double = 2.0
    /** Within [ECHO_WINDOW_MS] of a shot, ignore onsets more than [ECHO_DROP_DB] quieter than that shot. */
    @Volatile var echoLevelFilter: Boolean = true
    private var lastShotPeakDb = 0f

    private var sampleRate = 48000
    private var lastShot = Long.MIN_VALUE / 4
    private val history = DoubleArray(6)
    private var histIndex = 0
    private var histCount = 0

    fun configure(rate: Int) {
        sampleRate = rate
    }

    fun reset() {
        lastShot = Long.MIN_VALUE / 4
        history.fill(0.0)
        histIndex = 0
        histCount = 0
    }

    fun process(
        buf: FloatArray,
        n: Int,
        frameStart: Long,
        peak: Float,
        rms: Double,
        suppressed: Boolean,
    ): Detection? {
        val thr = AudioMath.dbToAmp(thresholdDb)
        var background = 0.0
        for (i in 0 until histCount) background += history[i]
        if (histCount > 0) background /= histCount

        val reject = echoRejectMs.toLong() * sampleRate / 1000
        var result: Detection? = null
        if (!suppressed && peak >= thr && rms >= background * riseRatio && frameStart - lastShot >= reject) {
            val onset = frameStart + AudioMath.firstAbove(buf, n, thr)
            val peakDb = AudioMath.ampToDb(peak)
            val gap = onset - lastShot
            val echoWindow = ECHO_WINDOW_MS.toLong() * sampleRate / 1000
            val quieterEcho = echoLevelFilter && gap < echoWindow && peakDb < lastShotPeakDb - ECHO_DROP_DB
            if (gap >= reject && !quieterEcho) {
                lastShot = onset
                lastShotPeakDb = peakDb
                result = Detection(onset, peakDb)
            }
        }
        history[histIndex] = rms
        histIndex = (histIndex + 1) % history.size
        if (histCount < history.size) histCount++
        return result
    }

    companion object {
        const val ECHO_WINDOW_MS = 500
        const val ECHO_DROP_DB = 8f
    }
}

/** Goertzel tone detector used to find the exact moment the start beep reaches the mic. */
object ToneDetector {
    /** Returns ~1.0 for a pure tone at [freq], ~0 for noise. */
    fun ratio(buf: ShortArray, n: Int, freq: Double, sampleRate: Int): Double {
        val k = 2.0 * cos(2.0 * PI * freq / sampleRate)
        var s1 = 0.0
        var s2 = 0.0
        var energy = 0.0
        for (i in 0 until n) {
            val x = buf[i] / 32768.0
            val s = x + k * s1 - s2
            s2 = s1
            s1 = s
            energy += x * x
        }
        if (energy <= 1e-12) return 0.0
        val power = s1 * s1 + s2 * s2 - k * s1 * s2
        return power / (energy * n / 2.0)
    }
}
