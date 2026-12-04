@file:OptIn(ExperimentalMaterial3Api::class)

package com.stagetimer.phone

import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.text.KeyboardOptions
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.ExperimentalMaterial3Api
import androidx.compose.material3.HorizontalDivider
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.RadioButton
import androidx.compose.material3.Slider
import androidx.compose.material3.Switch
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.DisposableEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.input.KeyboardType
import androidx.compose.ui.unit.dp
import com.stagetimer.core.Fmt
import com.stagetimer.core.StartMode
import com.stagetimer.core.TimerController
import com.stagetimer.core.TimerSettings
import com.stagetimer.core.TimerUiState
import kotlin.math.roundToInt

@Composable
fun SettingsScreen(
    settings: TimerSettings,
    state: TimerUiState,
    onChange: (TimerSettings) -> Unit,
    controller: TimerController,
) {
    val onBg = MaterialTheme.colorScheme.onBackground
    DisposableEffect(Unit) {
        controller.startMonitoring()
        onDispose { controller.stopMonitoring() }
    }

    Column(
        Modifier
            .fillMaxSize()
            .verticalScroll(rememberScrollState())
            .padding(16.dp)
    ) {
        Section("Start signal")
        StartMode.entries.forEach { m ->
            Row(
                Modifier
                    .fillMaxWidth()
                    .clickable { onChange(settings.copy(startMode = m)) },
                verticalAlignment = Alignment.CenterVertically,
            ) {
                RadioButton(selected = settings.startMode == m, onClick = { onChange(settings.copy(startMode = m)) })
                Text(m.label, color = onBg)
            }
        }
        when (settings.startMode) {
            StartMode.RANDOM -> {
                SliderSetting("Shortest delay", "${Fmt.num(settings.delayMinSec)} s", settings.delayMinSec.toFloat(), 0.5f..10f) {
                    val v = (it * 10).roundToInt() / 10.0
                    onChange(settings.copy(delayMinSec = v, delayMaxSec = maxOf(v, settings.delayMaxSec)))
                }
                SliderSetting("Longest delay", "${Fmt.num(settings.delayMaxSec)} s", settings.delayMaxSec.toFloat(), 0.5f..10f) {
                    val v = (it * 10).roundToInt() / 10.0
                    onChange(settings.copy(delayMaxSec = v, delayMinSec = minOf(v, settings.delayMinSec)))
                }
            }
            StartMode.FIXED -> SliderSetting("Delay", "${Fmt.num(settings.fixedDelaySec)} s", settings.fixedDelaySec.toFloat(), 0.5f..10f) {
                onChange(settings.copy(fixedDelaySec = (it * 10).roundToInt() / 10.0))
            }
            StartMode.INSTANT -> Hint("Beeps right away when you press Start.")
            StartMode.LISTEN -> Hint("No beep. The clock starts when you press Start and records every shot it hears — useful for timing someone else's start signal.")
        }
        SwitchSetting("Vibrate with the beep", "Feel the start through hearing protection", settings.vibrateOnStart) {
            onChange(settings.copy(vibrateOnStart = it))
        }

        Section("Par times")
        SwitchSetting("Par beeps", "Extra beep(s) at set times after the start", settings.parEnabled) {
            onChange(settings.copy(parEnabled = it))
        }
        if (settings.parEnabled) {
            var parText by remember { mutableStateOf(settings.parTimesSec.joinToString(", ") { Fmt.num(it) }) }
            OutlinedTextField(
                value = parText,
                onValueChange = {
                    parText = it
                    onChange(settings.copy(parTimesSec = Fmt.parseNumbers(it)))
                },
                label = { Text("Par times in seconds (e.g. 3.5 or 2, 5, 8)") },
                keyboardOptions = KeyboardOptions(keyboardType = KeyboardType.Text),
                modifier = Modifier.fillMaxWidth(),
            )
        }

        Section("Shot detection")
        Text("Mic level (live)", color = onBg)
        LevelMeter(levelDb = state.levelDb, thresholdDb = settings.thresholdDb, modifier = Modifier.padding(vertical = 6.dp))
        Row(verticalAlignment = Alignment.CenterVertically) {
            Text(
                "Now ${Fmt.db(state.levelDb)} dB · Loudest ${Fmt.db(state.peakHoldDb)} dB · Heard ${state.testDetections}" +
                    (state.lastTestDetectionDb?.let { " (last ${Fmt.db(it)} dB)" } ?: ""),
                color = onBg.copy(alpha = 0.8f),
                style = MaterialTheme.typography.bodySmall,
                modifier = Modifier.weight(1f),
            )
            TextButton(onClick = { controller.resetPeak() }) { Text("Reset") }
        }
        SliderSetting(
            "Sensitivity threshold",
            "${Fmt.db(settings.thresholdDb)} dB",
            settings.thresholdDb,
            -45f..-1f,
        ) { onChange(settings.copy(thresholdDb = it.roundToInt().toFloat())) }
        Hint(
            "Lower number = more sensitive. The white line on the meter is the threshold; a sound has to cross it to count. " +
                "At the range, watch \"Loudest\" while you dry-fire or someone shoots: set the threshold well below your own shots " +
                "and above the wind and the bays next to you. Rifle fire close to the phone usually reads near 0 dB, so -6 to -15 is a good start."
        )
        SliderSetting("Echo / recoil reject", "${settings.echoRejectMs} ms", settings.echoRejectMs.toFloat(), 20f..400f) {
            onChange(settings.copy(echoRejectMs = ((it / 10).roundToInt() * 10)))
        }
        Hint("After each shot, ignore every new sound for this long. Keep it short (40–80 ms) so fast doubles count.")
        SwitchSetting("Ignore quieter echoes", "Within 0.5 s of a shot, skip sounds 8 dB+ quieter than it (berm echoes, steel ringing)", settings.echoLevelFilter) {
            onChange(settings.copy(echoLevelFilter = it))
        }

        Section("Stopping")
        SliderSetting(
            "Auto-stop when quiet",
            if (settings.autoStopSec == 0) "Off" else "${settings.autoStopSec} s",
            settings.autoStopSec.toFloat(),
            0f..30f,
        ) { onChange(settings.copy(autoStopSec = it.roundToInt())) }
        SliderSetting(
            "Stop after shot count",
            if (settings.maxShots == 0) "Off" else "${settings.maxShots} shots",
            settings.maxShots.toFloat(),
            0f..60f,
        ) { onChange(settings.copy(maxShots = it.roundToInt())) }
        Hint("Leave auto-stop off for long movement stages and press Stop yourself, or set it longer than your longest gap between shots.")

        Section("Beep")
        SliderSetting("Tone", "${settings.beepFreqHz} Hz", settings.beepFreqHz.toFloat(), 1000f..4000f) {
            onChange(settings.copy(beepFreqHz = (it / 100).roundToInt() * 100))
        }
        SliderSetting("Length", "${settings.beepDurationMs} ms", settings.beepDurationMs.toFloat(), 150f..1000f) {
            onChange(settings.copy(beepDurationMs = (it / 50).roundToInt() * 50))
        }
        OutlinedButton(onClick = { controller.testBeep() }) { Text("Test beep") }
        Hint("The beep plays at alarm volume. Turn alarm volume all the way up at the range.")

        Section("Display")
        SwitchSetting("Outdoor (light) theme", "Easier to read in bright sun", settings.outdoorTheme) {
            onChange(settings.copy(outdoorTheme = it))
        }
        Spacer(Modifier.height(32.dp))
    }
}

@Composable
private fun Section(title: String) {
    Spacer(Modifier.height(16.dp))
    Text(title, style = MaterialTheme.typography.titleMedium, fontWeight = FontWeight.Bold, color = MaterialTheme.colorScheme.primary)
    HorizontalDivider(Modifier.padding(vertical = 4.dp))
}

@Composable
private fun Hint(text: String) {
    Text(
        text,
        style = MaterialTheme.typography.bodySmall,
        color = MaterialTheme.colorScheme.onBackground.copy(alpha = 0.6f),
        modifier = Modifier.padding(bottom = 6.dp),
    )
}

@Composable
private fun SliderSetting(
    title: String,
    valueText: String,
    value: Float,
    range: ClosedFloatingPointRange<Float>,
    onChange: (Float) -> Unit,
) {
    Row(Modifier.fillMaxWidth().padding(top = 6.dp)) {
        Text(title, color = MaterialTheme.colorScheme.onBackground, modifier = Modifier.weight(1f))
        Text(valueText, color = MaterialTheme.colorScheme.onBackground, fontWeight = FontWeight.Bold)
    }
    Slider(value = value.coerceIn(range.start, range.endInclusive), onValueChange = onChange, valueRange = range)
}

@Composable
private fun SwitchSetting(title: String, subtitle: String, checked: Boolean, onChange: (Boolean) -> Unit) {
    Row(
        Modifier
            .fillMaxWidth()
            .padding(vertical = 6.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Column(Modifier.weight(1f)) {
            Text(title, color = MaterialTheme.colorScheme.onBackground)
            Text(subtitle, style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onBackground.copy(alpha = 0.6f))
        }
        Switch(checked = checked, onCheckedChange = onChange)
    }
}
