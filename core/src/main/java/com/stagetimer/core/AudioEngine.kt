package com.stagetimer.core

import android.annotation.SuppressLint
import android.content.Context
import android.media.AudioAttributes
import android.media.AudioFormat
import android.media.AudioManager
import android.media.AudioRecord
import android.media.AudioTrack
import android.media.MediaRecorder
import android.os.Process
import android.util.Log
import java.util.concurrent.CopyOnWriteArrayList
import java.util.concurrent.atomic.AtomicLong
import kotlin.math.PI
import kotlin.math.abs
import kotlin.math.max
import kotlin.math.min
import kotlin.math.sin
import kotlin.math.sqrt
import kotlin.math.tanh

/**
 * Owns the microphone and the beeper.
 *
 * All timing is done in microphone sample counts, so shot times do not depend on
 * thread scheduling. The start beep is located in the mic stream itself (Goertzel tone
 * detection), which cancels out speaker and mic latency.
 */
class AudioEngine(context: Context) {

    interface Listener {
        fun onShot(sample: Long, peakDb: Float)
        fun onBeepHeard(sample: Long)
        fun onLevel(peakDb: Float)
    }

    private class BeepWindow(
        val from: Long,
        @Volatile var to: Long,
        val toneDeadline: Long,
        val watchTone: Boolean,
        val freq: Int,
        val durationSamples: Long,
    ) {
        @Volatile var heardAt: Long = -1L
    }

    private val appContext = context.applicationContext

    @Volatile var listener: Listener? = null
    @Volatile var sampleRate: Int = 48000
        private set
    val detector = ShotDetector()

    private val samplesRead = AtomicLong(0)
    @Volatile private var running = false
    private var thread: Thread? = null
    private val windows = CopyOnWriteArrayList<BeepWindow>()

    private var startTrack: AudioTrack? = null
    private var parTrack: AudioTrack? = null
    private var preparedKey = ""
    private var beepFreq = 2000
    private var beepDurMs = 400
    private var parDurMs = 250

    val isRunning: Boolean get() = running

    fun currentSample(): Long = samplesRead.get()

    @Synchronized
    fun start(): Boolean {
        if (running) return true
        val rec = createRecorder() ?: return false
        detector.configure(sampleRate)
        detector.reset()
        windows.clear()
        samplesRead.set(0)
        running = true
        thread = Thread({ loop(rec) }, "StageTimerAudio").also { it.start() }
        return true
    }

    @Synchronized
    fun stop() {
        running = false
        try {
            thread?.join(1000)
        } catch (_: InterruptedException) {
        }
        thread = null
    }

    fun release() {
        stop()
        releaseTracks()
    }

    @SuppressLint("MissingPermission")
    private fun createRecorder(): AudioRecord? {
        val am = appContext.getSystemService(AudioManager::class.java)
        val sources = ArrayList<Int>()
        if (am?.getProperty(AudioManager.PROPERTY_SUPPORT_AUDIO_SOURCE_UNPROCESSED) == "true") {
            sources.add(MediaRecorder.AudioSource.UNPROCESSED)
        }
        sources.add(MediaRecorder.AudioSource.VOICE_RECOGNITION)
        sources.add(MediaRecorder.AudioSource.MIC)

        for (rate in intArrayOf(48000, 44100, 16000)) {
            val minBuf = AudioRecord.getMinBufferSize(rate, AudioFormat.CHANNEL_IN_MONO, AudioFormat.ENCODING_PCM_16BIT)
            if (minBuf <= 0) continue
            val bufBytes = max(minBuf * 4, rate) // ~0.5 s of headroom
            for (src in sources) {
                try {
                    val r = AudioRecord(src, rate, AudioFormat.CHANNEL_IN_MONO, AudioFormat.ENCODING_PCM_16BIT, bufBytes)
                    if (r.state == AudioRecord.STATE_INITIALIZED) {
                        sampleRate = rate
                        Log.i(TAG, "Recording at $rate Hz, source $src")
                        return r
                    }
                    r.release()
                } catch (e: Exception) {
                    Log.w(TAG, "AudioRecord source $src @ $rate failed", e)
                }
            }
        }
        return null
    }

    private fun loop(rec: AudioRecord) {
        try {
            Process.setThreadPriority(Process.THREAD_PRIORITY_URGENT_AUDIO)
        } catch (_: Exception) {
        }
        val raw = ShortArray(FRAME)
        val filt = FloatArray(FRAME)
        // One-pole high-pass at ~250 Hz removes wind rumble and handling noise.
        val rc = 1.0 / (2.0 * PI * 250.0)
        val dt = 1.0 / sampleRate
        val a = (rc / (rc + dt)).toFloat()
        var prevX = 0f
        var prevY = 0f
        val levelEvery = sampleRate / 20
        var sinceLevel = 0
        var levelPeak = 0f
        try {
            rec.startRecording()
            while (running) {
                val n = rec.read(raw, 0, FRAME)
                if (n < 0) {
                    Log.e(TAG, "AudioRecord.read error $n")
                    break
                }
                if (n == 0) continue
                val frameStart = samplesRead.get()

                var peak = 0f
                var energy = 0.0
                var rawEnergy = 0.0
                for (i in 0 until n) {
                    val x = raw[i].toFloat()
                    val y = a * (prevY + x - prevX)
                    prevX = x
                    prevY = y
                    filt[i] = y
                    val ay = abs(y)
                    if (ay > peak) peak = ay
                    energy += (y * y).toDouble()
                    val xr = x / 32768.0
                    rawEnergy += xr * xr
                }
                val rms = sqrt(energy / n)
                val rawRms = sqrt(rawEnergy / n)

                var suppressed = false
                for (w in windows) {
                    if (w.watchTone && w.heardAt < 0 && frameStart >= w.from && frameStart <= w.toneDeadline) {
                        if (rawRms > TONE_MIN_RMS &&
                            ToneDetector.ratio(raw, n, w.freq.toDouble(), sampleRate) > TONE_RATIO
                        ) {
                            var rawPeak = 0
                            for (i in 0 until n) rawPeak = max(rawPeak, abs(raw[i].toInt()))
                            var off = 0
                            val lim = (rawPeak * 0.3).toInt()
                            for (i in 0 until n) {
                                if (abs(raw[i].toInt()) >= lim) {
                                    off = i; break
                                }
                            }
                            val onset = frameStart + off
                            w.heardAt = onset
                            w.to = onset + w.durationSamples + sampleRate / 25
                            listener?.onBeepHeard(onset)
                        }
                    }
                    if (frameStart + n > w.from && frameStart <= w.to) suppressed = true
                }
                val cutoff = frameStart - sampleRate
                windows.removeIf { it.to < cutoff }

                val det = detector.process(filt, n, frameStart, peak, rms, suppressed)
                samplesRead.addAndGet(n.toLong())
                if (det != null) listener?.onShot(det.sample, det.peakDb)

                if (peak > levelPeak) levelPeak = peak
                sinceLevel += n
                if (sinceLevel >= levelEvery) {
                    listener?.onLevel(AudioMath.ampToDb(levelPeak))
                    levelPeak = 0f
                    sinceLevel = 0
                }
            }
        } catch (e: Exception) {
            Log.e(TAG, "Audio loop failed", e)
        } finally {
            try {
                rec.stop()
            } catch (_: Exception) {
            }
            rec.release()
            running = false
        }
    }

    // ---------------------------------------------------------------- beeps

    @Synchronized
    fun prepareBeeps(freq: Int, durMs: Int) {
        val key = "$freq/$durMs"
        if (key == preparedKey && startTrack != null) return
        releaseTracks()
        beepFreq = freq
        beepDurMs = durMs
        parDurMs = min(durMs, 250)
        startTrack = buildTrack(freq, beepDurMs)
        parTrack = buildTrack(freq, parDurMs)
        preparedKey = key
    }

    /** Plays the start beep and arms tone detection. Returns the mic sample at the moment of the call. */
    fun playStartBeep(): Long = playBeep(startTrack, beepDurMs, watchTone = true)

    fun playParBeep(): Long = playBeep(parTrack, parDurMs, watchTone = false)

    fun playTestBeep(): Long = playBeep(startTrack, beepDurMs, watchTone = false)

    private fun playBeep(track: AudioTrack?, durMs: Int, watchTone: Boolean): Long {
        val now = samplesRead.get()
        if (running) {
            val durS = durMs.toLong() * sampleRate / 1000
            windows.add(
                BeepWindow(
                    from = now,
                    to = now + durS + sampleRate.toLong() * 35 / 100,
                    toneDeadline = now + sampleRate.toLong() * 8 / 10,
                    watchTone = watchTone,
                    freq = beepFreq,
                    durationSamples = durS,
                )
            )
        }
        if (track != null) {
            try {
                track.stop()
                track.reloadStaticData()
                track.play()
            } catch (e: Exception) {
                Log.w(TAG, "Beep playback failed", e)
            }
        }
        return now
    }

    private fun buildTrack(freq: Int, durMs: Int): AudioTrack? {
        return try {
            val outRate = AudioTrack.getNativeOutputSampleRate(AudioManager.STREAM_ALARM).takeIf { it > 0 } ?: 48000
            val n = outRate * durMs / 1000
            val ramp = max(1, (0.002 * outRate).toInt())
            val norm = tanh(2.5)
            val pcm = ShortArray(n) { i ->
                val env = min(1.0, min(i, n - 1 - i).toDouble() / ramp)
                val v = tanh(2.5 * sin(2.0 * PI * freq * i / outRate)) / norm
                (v * env * 32000.0).toInt().toShort()
            }
            val track = AudioTrack.Builder()
                .setAudioAttributes(
                    AudioAttributes.Builder()
                        .setUsage(AudioAttributes.USAGE_ALARM)
                        .setContentType(AudioAttributes.CONTENT_TYPE_SONIFICATION)
                        .build()
                )
                .setAudioFormat(
                    AudioFormat.Builder()
                        .setEncoding(AudioFormat.ENCODING_PCM_16BIT)
                        .setSampleRate(outRate)
                        .setChannelMask(AudioFormat.CHANNEL_OUT_MONO)
                        .build()
                )
                .setTransferMode(AudioTrack.MODE_STATIC)
                .setBufferSizeInBytes(n * 2)
                .build()
            track.write(pcm, 0, n)
            track.setVolume(1f)
            track
        } catch (e: Exception) {
            Log.e(TAG, "Could not build beep", e)
            null
        }
    }

    @Synchronized
    private fun releaseTracks() {
        startTrack?.release()
        parTrack?.release()
        startTrack = null
        parTrack = null
        preparedKey = ""
    }

    companion object {
        private const val TAG = "StageTimerAudio"
        private const val FRAME = 128
        private const val TONE_MIN_RMS = 0.003
        private const val TONE_RATIO = 0.35
    }
}
