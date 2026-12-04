package com.stagetimer.wear

import android.Manifest
import android.content.pm.PackageManager
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.widthIn
import androidx.compose.runtime.Composable
import androidx.compose.runtime.DisposableEffect
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.platform.LocalView
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import androidx.core.content.ContextCompat
import androidx.lifecycle.compose.collectAsStateWithLifecycle
import androidx.wear.compose.foundation.lazy.ScalingLazyColumn
import androidx.wear.compose.foundation.lazy.ScalingLazyListState
import androidx.wear.compose.foundation.lazy.rememberScalingLazyListState
import androidx.wear.compose.material.Button
import androidx.wear.compose.material.ButtonDefaults
import androidx.wear.compose.material.Chip
import androidx.wear.compose.material.ChipDefaults
import androidx.wear.compose.material.MaterialTheme
import androidx.wear.compose.material.PositionIndicator
import androidx.wear.compose.material.Scaffold
import androidx.wear.compose.material.Switch
import androidx.wear.compose.material.Text
import androidx.wear.compose.material.TimeText
import androidx.wear.compose.material.ToggleChip
import androidx.wear.compose.navigation.SwipeDismissableNavHost
import androidx.wear.compose.navigation.composable
import androidx.wear.compose.navigation.rememberSwipeDismissableNavController
import com.stagetimer.core.Fmt
import com.stagetimer.core.Phase
import com.stagetimer.core.ShotString
import com.stagetimer.core.StartMode
import com.stagetimer.core.TimerController
import com.stagetimer.core.TimerSettings
import com.stagetimer.core.TimerUiState
import kotlin.math.max
import kotlin.math.min
import kotlin.math.roundToInt

private val GoGreen = Color(0xFF2E7D32)
private val StopRed = Color(0xFFC62828)
private val Accent = Color(0xFFFF9800)

@Composable
fun WearApp(vm: WearViewModel) {
    val context = LocalContext.current
    val nav = rememberSwipeDismissableNavController()
    val state by vm.controller.state.collectAsStateWithLifecycle()
    val settings by vm.settings.collectAsStateWithLifecycle()
    val strings by vm.repo.strings.collectAsStateWithLifecycle()
    val syncStatus by vm.syncStatus.collectAsStateWithLifecycle()

    var hasMic by remember {
        mutableStateOf(
            ContextCompat.checkSelfPermission(context, Manifest.permission.RECORD_AUDIO) == PackageManager.PERMISSION_GRANTED
        )
    }
    val launcher = rememberLauncherForActivityResult(ActivityResultContracts.RequestPermission()) { hasMic = it }
    LaunchedEffect(Unit) {
        if (!hasMic) launcher.launch(Manifest.permission.RECORD_AUDIO)
    }

    val view = LocalView.current
    val running = state.isActive
    DisposableEffect(running) {
        view.keepScreenOn = running
        onDispose { view.keepScreenOn = false }
    }

    MaterialTheme {
        SwipeDismissableNavHost(navController = nav, startDestination = "timer") {
            composable("timer") {
                TimerScreen(
                    state = state,
                    settings = settings,
                    hasMic = hasMic,
                    onRequestMic = { launcher.launch(Manifest.permission.RECORD_AUDIO) },
                    onStart = { vm.controller.start() },
                    onStop = { vm.controller.stop() },
                    onSettings = { nav.navigate("settings") },
                    onHistory = { nav.navigate("history") },
                )
            }
            composable("settings") {
                SettingsScreen(
                    settings = settings,
                    state = state,
                    hasMic = hasMic,
                    onChange = { vm.updateSettings(it) },
                    controller = vm.controller,
                )
            }
            composable("history") {
                HistoryScreen(
                    strings = strings,
                    syncStatus = syncStatus,
                    onOpen = { id -> nav.navigate("review/$id") },
                    onSync = { vm.syncPending(all = true) },
                )
            }
            composable("review/{id}") { entry ->
                val id = entry.arguments?.getString("id")
                val s = strings.firstOrNull { it.id == id }
                if (s != null) {
                    ReviewScreen(
                        str = s,
                        onDelete = {
                            vm.repo.delete(s.id)
                            nav.popBackStack()
                        },
                    )
                } else {
                    Text("String not found", modifier = Modifier.padding(24.dp))
                }
            }
        }
    }
}

@Composable
private fun ListScreen(
    showTime: Boolean = true,
    listState: ScalingLazyListState = rememberScalingLazyListState(),
    content: androidx.wear.compose.foundation.lazy.ScalingLazyListScope.() -> Unit,
) {
    Scaffold(
        timeText = { if (showTime) TimeText() },
        positionIndicator = { PositionIndicator(scalingLazyListState = listState) },
    ) {
        ScalingLazyColumn(
            state = listState,
            modifier = Modifier.fillMaxSize(),
            horizontalAlignment = Alignment.CenterHorizontally,
            content = content,
        )
    }
}

@Composable
private fun TimerScreen(
    state: TimerUiState,
    settings: TimerSettings,
    hasMic: Boolean,
    onRequestMic: () -> Unit,
    onStart: () -> Unit,
    onStop: () -> Unit,
    onSettings: () -> Unit,
    onHistory: () -> Unit,
) {
    val running = state.isActive
    val lastShot = state.shots.lastOrNull()?.timeSec
    val big = when (state.phase) {
        Phase.WAITING -> "READY"
        Phase.RUNNING -> Fmt.t(lastShot ?: state.elapsedSec)
        else -> Fmt.t(lastShot ?: 0.0)
    }
    val split = if (state.shots.size >= 2) state.shots[state.shots.size - 1].timeSec - state.shots[state.shots.size - 2].timeSec else null

    ListScreen(showTime = !running) {
        item {
            Text(
                big,
                fontSize = if (state.phase == Phase.WAITING) 30.sp else 40.sp,
                fontFamily = FontFamily.Monospace,
                fontWeight = FontWeight.Bold,
                color = when {
                    state.phase == Phase.WAITING -> Accent
                    state.phase == Phase.RUNNING && lastShot == null -> Color.Gray
                    else -> Color.White
                },
                modifier = Modifier.padding(top = 12.dp),
            )
        }
        item {
            Text(
                "${state.shots.size} shots · 1st ${Fmt.t(state.shots.firstOrNull()?.timeSec)} · split ${Fmt.t(split)}",
                fontSize = 12.sp,
                textAlign = TextAlign.Center,
            )
        }
        if (state.phase == Phase.DONE && !state.beepSynced && settings.startMode != StartMode.LISTEN) {
            item {
                Text(
                    "Beep not heard by mic – times approximate",
                    fontSize = 10.sp,
                    color = Color(0xFFFF8A80),
                    textAlign = TextAlign.Center,
                )
            }
        }
        state.error?.let { err ->
            item { Text(err, fontSize = 11.sp, color = Color(0xFFFF8A80), textAlign = TextAlign.Center) }
        }
        item {
            if (!hasMic) {
                Chip(
                    onClick = onRequestMic,
                    label = { Text("Allow microphone") },
                    colors = ChipDefaults.primaryChipColors(),
                )
            } else {
                Button(
                    onClick = if (running) onStop else onStart,
                    modifier = Modifier.size(ButtonDefaults.LargeButtonSize),
                    colors = ButtonDefaults.buttonColors(
                        backgroundColor = if (running) StopRed else GoGreen,
                        contentColor = Color.White,
                    ),
                ) {
                    Text(if (running) "STOP" else "START", fontWeight = FontWeight.Bold)
                }
            }
        }
        if (state.shots.isNotEmpty()) {
            val shots = state.shots
            items(shots.size) { idx ->
                val i = shots.size - 1 - idx
                val s = shots[i]
                val splitText = if (i == 0) "first" else "+" + Fmt.t(s.timeSec - shots[i - 1].timeSec)
                Row(Modifier.fillMaxWidth().padding(horizontal = 24.dp), horizontalArrangement = Arrangement.SpaceBetween) {
                    Text("#${i + 1}", fontSize = 13.sp, color = Color.Gray)
                    Text(Fmt.t(s.timeSec), fontSize = 15.sp, fontFamily = FontFamily.Monospace)
                    Text(splitText, fontSize = 13.sp, fontFamily = FontFamily.Monospace, color = Color.LightGray)
                }
            }
        }
        if (!running) {
            item {
                Chip(
                    onClick = onSettings,
                    label = { Text("Settings") },
                    secondaryLabel = { Text(shortSummary(settings), maxLines = 1) },
                    colors = ChipDefaults.secondaryChipColors(),
                    modifier = Modifier.fillMaxWidth(),
                )
            }
            item {
                Chip(
                    onClick = onHistory,
                    label = { Text("History") },
                    colors = ChipDefaults.secondaryChipColors(),
                    modifier = Modifier.fillMaxWidth(),
                )
            }
        }
    }
}

private fun shortSummary(s: TimerSettings): String {
    val start = when (s.startMode) {
        StartMode.RANDOM -> "${Fmt.num(s.delayMinSec)}–${Fmt.num(s.delayMaxSec)}s"
        StartMode.FIXED -> "${Fmt.num(s.fixedDelaySec)}s"
        StartMode.INSTANT -> "Instant"
        StartMode.LISTEN -> "Listen"
    }
    val par = if (s.parEnabled && s.parTimesSec.isNotEmpty()) " · par ${Fmt.num(s.parTimesSec.first())}" else ""
    return "$start · ${Fmt.db(s.thresholdDb)}dB$par"
}

@Composable
private fun StepRow(label: String, value: String, onMinus: () -> Unit, onPlus: () -> Unit) {
    Column(Modifier.fillMaxWidth(), horizontalAlignment = Alignment.CenterHorizontally) {
        Text(label, fontSize = 12.sp, color = Color.Gray)
        Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.Center) {
            Button(
                onClick = onMinus,
                modifier = Modifier.size(ButtonDefaults.SmallButtonSize),
                colors = ButtonDefaults.secondaryButtonColors(),
            ) { Text("−") }
            Text(
                value,
                fontSize = 16.sp,
                textAlign = TextAlign.Center,
                modifier = Modifier
                    .widthIn(min = 72.dp)
                    .padding(horizontal = 6.dp),
            )
            Button(
                onClick = onPlus,
                modifier = Modifier.size(ButtonDefaults.SmallButtonSize),
                colors = ButtonDefaults.secondaryButtonColors(),
            ) { Text("+") }
        }
    }
}

private fun r1(v: Double) = (v * 10).roundToInt() / 10.0

@Composable
private fun SettingsScreen(
    settings: TimerSettings,
    state: TimerUiState,
    hasMic: Boolean,
    onChange: (TimerSettings) -> Unit,
    controller: TimerController,
) {
    DisposableEffect(hasMic) {
        if (hasMic) controller.startMonitoring()
        onDispose { controller.stopMonitoring() }
    }
    val s = settings
    ListScreen {
        item { Text("Settings", fontWeight = FontWeight.Bold, color = Accent) }
        item {
            Chip(
                onClick = {
                    val modes = StartMode.entries
                    onChange(s.copy(startMode = modes[(s.startMode.ordinal + 1) % modes.size]))
                },
                label = { Text("Start: " + s.startMode.label, maxLines = 2) },
                secondaryLabel = { Text("Tap to change") },
                colors = ChipDefaults.secondaryChipColors(),
                modifier = Modifier.fillMaxWidth(),
            )
        }
        if (s.startMode == StartMode.RANDOM) {
            item {
                StepRow("Shortest delay", "${Fmt.num(s.delayMinSec)} s",
                    { onChange(s.copy(delayMinSec = max(0.5, r1(s.delayMinSec - 0.5)))) },
                    { val v = min(10.0, r1(s.delayMinSec + 0.5)); onChange(s.copy(delayMinSec = v, delayMaxSec = max(v, s.delayMaxSec))) })
            }
            item {
                StepRow("Longest delay", "${Fmt.num(s.delayMaxSec)} s",
                    { val v = max(0.5, r1(s.delayMaxSec - 0.5)); onChange(s.copy(delayMaxSec = v, delayMinSec = min(v, s.delayMinSec))) },
                    { onChange(s.copy(delayMaxSec = min(10.0, r1(s.delayMaxSec + 0.5)))) })
            }
        }
        if (s.startMode == StartMode.FIXED) {
            item {
                StepRow("Delay", "${Fmt.num(s.fixedDelaySec)} s",
                    { onChange(s.copy(fixedDelaySec = max(0.5, r1(s.fixedDelaySec - 0.5)))) },
                    { onChange(s.copy(fixedDelaySec = min(10.0, r1(s.fixedDelaySec + 0.5)))) })
            }
        }
        item {
            StepRow("Sensitivity (lower = more)", "${Fmt.db(s.thresholdDb)} dB",
                { onChange(s.copy(thresholdDb = max(-45f, s.thresholdDb - 2f))) },
                { onChange(s.copy(thresholdDb = min(-1f, s.thresholdDb + 2f))) })
        }
        item {
            Text(
                "Mic ${Fmt.db(state.levelDb)} · loudest ${Fmt.db(state.peakHoldDb)} dB\nheard ${state.testDetections}" +
                    (state.lastTestDetectionDb?.let { " (last ${Fmt.db(it)})" } ?: ""),
                fontSize = 11.sp,
                textAlign = TextAlign.Center,
                color = if (state.levelDb >= s.thresholdDb) Color(0xFFFF8A80) else Color.LightGray,
            )
        }
        item {
            Chip(
                onClick = { controller.resetPeak() },
                label = { Text("Reset loudest") },
                colors = ChipDefaults.secondaryChipColors(),
                modifier = Modifier.fillMaxWidth(),
            )
        }
        item {
            StepRow("Echo reject", "${s.echoRejectMs} ms",
                { onChange(s.copy(echoRejectMs = max(20, s.echoRejectMs - 10))) },
                { onChange(s.copy(echoRejectMs = min(400, s.echoRejectMs + 10))) })
        }
        item {
            ToggleChip(
                checked = s.echoLevelFilter,
                onCheckedChange = { onChange(s.copy(echoLevelFilter = it)) },
                label = { Text("Ignore quiet echoes") },
                toggleControl = { Switch(checked = s.echoLevelFilter) },
                modifier = Modifier.fillMaxWidth(),
            )
        }
        item {
            ToggleChip(
                checked = s.parEnabled,
                onCheckedChange = { onChange(s.copy(parEnabled = it, parTimesSec = s.parTimesSec.ifEmpty { listOf(5.0) })) },
                label = { Text("Par beep") },
                toggleControl = { Switch(checked = s.parEnabled) },
                modifier = Modifier.fillMaxWidth(),
            )
        }
        if (s.parEnabled) {
            val par = s.parTimesSec.firstOrNull() ?: 5.0
            item {
                StepRow("Par time", "${Fmt.t(par)} s",
                    { onChange(s.copy(parTimesSec = listOf(max(0.5, r1(par - 0.1))))) },
                    { onChange(s.copy(parTimesSec = listOf(min(120.0, r1(par + 0.1))))) })
            }
            item {
                StepRow("Par (coarse)", "±1 s",
                    { onChange(s.copy(parTimesSec = listOf(max(0.5, r1(par - 1.0))))) },
                    { onChange(s.copy(parTimesSec = listOf(min(120.0, r1(par + 1.0))))) })
            }
        }
        item {
            StepRow("Auto-stop when quiet", if (s.autoStopSec == 0) "Off" else "${s.autoStopSec} s",
                { onChange(s.copy(autoStopSec = max(0, s.autoStopSec - 1))) },
                { onChange(s.copy(autoStopSec = min(30, s.autoStopSec + 1))) })
        }
        item {
            StepRow("Stop after shots", if (s.maxShots == 0) "Off" else "${s.maxShots}",
                { onChange(s.copy(maxShots = max(0, s.maxShots - 1))) },
                { onChange(s.copy(maxShots = min(60, s.maxShots + 1))) })
        }
        item {
            ToggleChip(
                checked = s.vibrateOnStart,
                onCheckedChange = { onChange(s.copy(vibrateOnStart = it)) },
                label = { Text("Vibrate with beep") },
                toggleControl = { Switch(checked = s.vibrateOnStart) },
                modifier = Modifier.fillMaxWidth(),
            )
        }
        item {
            StepRow("Beep tone", "${s.beepFreqHz} Hz",
                { onChange(s.copy(beepFreqHz = max(1000, s.beepFreqHz - 250))) },
                { onChange(s.copy(beepFreqHz = min(4000, s.beepFreqHz + 250))) })
        }
        item {
            Chip(
                onClick = { controller.testBeep() },
                label = { Text("Test beep") },
                colors = ChipDefaults.secondaryChipColors(),
                modifier = Modifier.fillMaxWidth(),
            )
        }
    }
}

@Composable
private fun HistoryScreen(
    strings: List<ShotString>,
    syncStatus: String,
    onOpen: (String) -> Unit,
    onSync: () -> Unit,
) {
    ListScreen {
        item { Text("History", fontWeight = FontWeight.Bold, color = Accent) }
        item {
            Chip(
                onClick = onSync,
                label = { Text("Send to phone") },
                secondaryLabel = { Text(syncStatus.ifBlank { "Copies strings to the phone app" }, maxLines = 2) },
                colors = ChipDefaults.secondaryChipColors(),
                modifier = Modifier.fillMaxWidth(),
            )
        }
        if (strings.isEmpty()) {
            item { Text("No strings yet", color = Color.Gray) }
        }
        items(strings.size) { i ->
            val s = strings[i]
            Chip(
                onClick = { onOpen(s.id) },
                label = { Text("${Fmt.t(s.rawTime)} s · ${s.shots.size} shots") },
                secondaryLabel = { Text(s.stageName.ifBlank { Fmt.date(s.createdAt) }, maxLines = 1) },
                colors = ChipDefaults.primaryChipColors(),
                modifier = Modifier.fillMaxWidth(),
            )
        }
    }
}

@Composable
private fun ReviewScreen(str: ShotString, onDelete: () -> Unit) {
    var confirm by remember { mutableStateOf(false) }
    ListScreen {
        item { Text(Fmt.t(str.rawTime), fontSize = 34.sp, fontFamily = FontFamily.Monospace, fontWeight = FontWeight.Bold) }
        item {
            Text(
                "${str.shots.size} shots · 1st ${Fmt.t(str.firstShot)}\navg ${Fmt.t(str.avgSplit)} · best ${Fmt.t(str.bestSplit)}",
                fontSize = 12.sp,
                textAlign = TextAlign.Center,
            )
        }
        items(str.shots.size) { i ->
            val s = str.shots[i]
            val splitText = if (i == 0) "first" else "+" + Fmt.t(s.timeSec - str.shots[i - 1].timeSec)
            Row(Modifier.fillMaxWidth().padding(horizontal = 24.dp), horizontalArrangement = Arrangement.SpaceBetween) {
                Text("#${i + 1}", fontSize = 13.sp, color = Color.Gray)
                Text(Fmt.t(s.timeSec), fontSize = 15.sp, fontFamily = FontFamily.Monospace)
                Text(splitText, fontSize = 13.sp, fontFamily = FontFamily.Monospace, color = Color.LightGray)
            }
        }
        item {
            Chip(
                onClick = { if (confirm) onDelete() else confirm = true },
                label = { Text(if (confirm) "Tap again to delete" else "Delete string") },
                colors = ChipDefaults.secondaryChipColors(),
                modifier = Modifier.fillMaxWidth(),
            )
        }
    }
}
