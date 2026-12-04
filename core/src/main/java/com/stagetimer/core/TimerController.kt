package com.stagetimer.core

import android.content.Context
import android.os.Build
import android.os.VibrationEffect
import android.os.Vibrator
import android.os.VibratorManager
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.cancel
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asStateFlow
import kotlinx.coroutines.flow.update
import kotlinx.coroutines.isActive
import kotlinx.coroutines.launch
import kotlin.math.max
import kotlin.math.min
import kotlin.random.Random

enum class Phase { IDLE, WAITING, RUNNING, DONE }

data class TimerUiState(
    val phase: Phase = Phase.IDLE,
    val shots: List<Shot> = emptyList(),
    val elapsedSec: Double = 0.0,
    val levelDb: Float = -90f,
    val peakHoldDb: Float = -90f,
    val monitoring: Boolean = false,
    val testDetections: Int = 0,
    val lastTestDetectionDb: Float? = null,
    val parsPlayed: Int = 0,
    val beepSynced: Boolean = false,
    val lastString: ShotString? = null,
    val error: String? = null,
) {
    val isActive: Boolean get() = phase == Phase.WAITING || phase == Phase.RUNNING
}

/** Runs one shot string at a time: delay → beep → listen → stop. */
class TimerController(context: Context, private val deviceName: String) : AudioEngine.Listener {
    private val appContext = context.applicationContext
    private val engine = AudioEngine(appContext)
    private val scope = CoroutineScope(SupervisorJob() + Dispatchers.Main.immediate)

    private val _state = MutableStateFlow(TimerUiState())
    val state: StateFlow<TimerUiState> = _state.asStateFlow()

    /** Called on the main thread whenever a string finishes. */
    var onStringFinished: ((ShotString) -> Unit)? = null

    private var settings = TimerSettings()
    private var runSettings = TimerSettings()
    private var runJob: Job? = null

    private val lock = Any()
    private val rawShots = ArrayList<Pair<Long, Float>>()
    @Volatile private var refSample = Long.MAX_VALUE
    @Volatile private var accepting = false
    @Volatile private var synced = false
    @Volatile private var lastActivityNanos = 0L
    @Volatile private var monitorRequested = false

    init {
        engine.listener = this
    }

    fun updateSettings(s: TimerSettings) {
        settings = s
        engine.detector.thresholdDb = s.thresholdDb
        engine.detector.echoRejectMs = s.echoRejectMs
        engine.detector.echoLevelFilter = s.echoLevelFilter
    }

    fun start() {
        if (_state.value.isActive) return
        val s = settings
        runSettings = s
        updateSettings(s)
        if (!engine.start()) {
            _state.update { it.copy(error = "Microphone unavailable. Check that the microphone permission is allowed.") }
            return
        }
        if (s.startMode != StartMode.LISTEN) engine.prepareBeeps(s.beepFreqHz, s.beepDurationMs)
        synchronized(lock) { rawShots.clear() }
        accepting = false
        synced = false
        refSample = Long.MAX_VALUE
        _state.update {
            it.copy(
                phase = Phase.WAITING, shots = emptyList(), elapsedSec = 0.0, parsPlayed = 0,
                error = null, lastString = null, beepSynced = false,
            )
        }

        runJob = scope.launch {
            val delayMs: Long = when (s.startMode) {
                StartMode.RANDOM -> {
                    val lo = min(s.delayMinSec, s.delayMaxSec)
                    val hi = max(s.delayMinSec, s.delayMaxSec)
                    ((lo + Random.nextDouble() * (hi - lo)) * 1000).toLong()
                }
                StartMode.FIXED -> (s.fixedDelaySec * 1000).toLong()
                StartMode.INSTANT, StartMode.LISTEN -> 300L
            }
            delay(max(delayMs, 300L))

            if (s.vibrateOnStart && s.startMode != StartMode.LISTEN) vibrate(300)
            refSample = engine.currentSample()
            if (s.startMode == StartMode.LISTEN) {
                synced = true
            } else {
                engine.playStartBeep()
            }
            val t0 = System.nanoTime()
            lastActivityNanos = t0
            accepting = true
            _state.update { it.copy(phase = Phase.RUNNING, beepSynced = synced) }

            if (s.parEnabled && s.startMode != StartMode.LISTEN && s.parTimesSec.isNotEmpty()) {
                launch {
                    s.parTimesSec.sorted().forEachIndexed { i, p ->
                        val waitNanos = t0 + (p * 1e9).toLong() - System.nanoTime()
                        if (waitNanos > 0) delay(waitNanos / 1_000_000)
                        engine.playParBeep()
                        if (s.vibrateOnStart) vibrate(150)
                        _state.update { it.copy(parsPlayed = i + 1) }
                    }
                }
            }

            while (isActive) {
                val now = System.nanoTime()
                _state.update { it.copy(elapsedSec = (now - t0) / 1e9) }
                if (s.autoStopSec > 0 && now - lastActivityNanos > s.autoStopSec * 1_000_000_000L) break
                if (s.maxShots > 0 && shotCount() >= s.maxShots) break
                delay(40)
            }
            finish()
        }
    }

    fun stop() {
        when (_state.value.phase) {
            Phase.WAITING -> {
                val j = runJob
                runJob = null
                j?.cancel()
                accepting = false
                _state.update { it.copy(phase = Phase.IDLE) }
                releaseMicIfIdle()
            }
            Phase.RUNNING -> finish()
            else -> {}
        }
    }

    /** Clear the result display (back to idle). */
    fun reset() {
        if (_state.value.isActive) return
        _state.update { it.copy(phase = Phase.IDLE, shots = emptyList(), elapsedSec = 0.0, lastString = null) }
    }

    private fun finish() {
        if (_state.value.phase != Phase.RUNNING) return
        accepting = false
        val j = runJob
        runJob = null
        val shots = computeShots()
        val s = runSettings
        val str = ShotString(
            device = deviceName,
            mode = s.startMode,
            shots = shots,
            parTimesSec = if (s.parEnabled && s.startMode != StartMode.LISTEN) s.parTimesSec else emptyList(),
            beepSynced = synced,
        )
        _state.update { it.copy(phase = Phase.DONE, shots = shots, lastString = str, beepSynced = synced) }
        releaseMicIfIdle()
        onStringFinished?.invoke(str)
        j?.cancel()
    }

    private fun releaseMicIfIdle() {
        if (!monitorRequested && !_state.value.isActive) engine.stop()
    }

    private fun computeShots(): List<Shot> {
        val ref = refSample
        if (ref == Long.MAX_VALUE) return emptyList()
        val rate = engine.sampleRate.toDouble()
        return synchronized(lock) {
            rawShots.filter { it.first >= ref }
                .sortedBy { it.first }
                .map { Shot((it.first - ref) / rate, it.second) }
        }
    }

    private fun shotCount(): Int = computeShots().size

    // ------------------------------------------------------- monitoring (settings screen)

    fun startMonitoring(): Boolean {
        monitorRequested = true
        updateSettings(settings)
        val ok = engine.start()
        _state.update {
            it.copy(
                monitoring = ok, peakHoldDb = -90f, testDetections = 0, lastTestDetectionDb = null,
                error = if (ok) null else "Microphone unavailable. Check that the microphone permission is allowed.",
            )
        }
        return ok
    }

    fun stopMonitoring() {
        monitorRequested = false
        _state.update { it.copy(monitoring = false) }
        releaseMicIfIdle()
    }

    fun resetPeak() {
        _state.update { it.copy(peakHoldDb = -90f, testDetections = 0, lastTestDetectionDb = null) }
    }

    fun testBeep() {
        val s = settings
        engine.prepareBeeps(s.beepFreqHz, s.beepDurationMs)
        engine.playTestBeep()
    }

    fun release() {
        runJob?.cancel()
        engine.release()
        scope.cancel()
    }

    // ------------------------------------------------------- audio thread callbacks

    override fun onShot(sample: Long, peakDb: Float) {
        if (accepting) {
            synchronized(lock) { rawShots.add(sample to peakDb) }
            lastActivityNanos = System.nanoTime()
            val shots = computeShots()
            _state.update { it.copy(shots = shots) }
        } else if (monitorRequested) {
            _state.update { it.copy(testDetections = it.testDetections + 1, lastTestDetectionDb = peakDb) }
        }
    }

    override fun onBeepHeard(sample: Long) {
        refSample = sample
        synced = true
        val shots = computeShots()
        _state.update { it.copy(beepSynced = true, shots = shots) }
    }

    override fun onLevel(peakDb: Float) {
        _state.update { it.copy(levelDb = peakDb, peakHoldDb = max(it.peakHoldDb, peakDb)) }
    }

    @Suppress("DEPRECATION")
    private fun vibrate(ms: Long) {
        try {
            val v: Vibrator? = if (Build.VERSION.SDK_INT >= 31) {
                appContext.getSystemService(VibratorManager::class.java)?.defaultVibrator
            } else {
                appContext.getSystemService(Context.VIBRATOR_SERVICE) as? Vibrator
            }
            v?.vibrate(VibrationEffect.createOneShot(ms, VibrationEffect.DEFAULT_AMPLITUDE))
        } catch (_: Exception) {
        }
    }
}
