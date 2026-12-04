@file:OptIn(ExperimentalMaterial3Api::class)

package com.stagetimer.phone

import android.Manifest
import android.content.Context
import android.content.Intent
import android.content.pm.PackageManager
import androidx.activity.compose.BackHandler
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.DateRange
import androidx.compose.material.icons.filled.PlayArrow
import androidx.compose.material.icons.filled.Settings
import androidx.compose.material3.Button
import androidx.compose.material3.ExperimentalMaterial3Api
import androidx.compose.material3.Icon
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.NavigationBar
import androidx.compose.material3.NavigationBarItem
import androidx.compose.material3.Scaffold
import androidx.compose.material3.Text
import androidx.compose.material3.darkColorScheme
import androidx.compose.material3.lightColorScheme
import androidx.compose.runtime.Composable
import androidx.compose.runtime.DisposableEffect
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.vector.ImageVector
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.platform.LocalView
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.dp
import androidx.core.content.ContextCompat
import androidx.lifecycle.compose.collectAsStateWithLifecycle
import com.stagetimer.core.toCsv

enum class Tab(val label: String, val icon: ImageVector) {
    TIMER("Timer", Icons.Filled.PlayArrow),
    HISTORY("History", Icons.Filled.DateRange),
    SETTINGS("Settings", Icons.Filled.Settings),
}

val GoGreen = Color(0xFF2E7D32)
val StopRed = Color(0xFFC62828)

@Composable
fun StageTimerTheme(outdoor: Boolean, content: @Composable () -> Unit) {
    val dark = darkColorScheme(
        primary = Color(0xFFFF9800),
        onPrimary = Color.Black,
        secondary = Color(0xFFFFB74D),
        background = Color.Black,
        onBackground = Color.White,
        surface = Color(0xFF141414),
        onSurface = Color.White,
        surfaceVariant = Color(0xFF2A2A2A),
    )
    val light = lightColorScheme(
        primary = Color(0xFFBF360C),
        onPrimary = Color.White,
        secondary = Color(0xFFE65100),
        background = Color.White,
        onBackground = Color.Black,
        surface = Color(0xFFF5F5F5),
        onSurface = Color.Black,
        surfaceVariant = Color(0xFFE0E0E0),
    )
    MaterialTheme(colorScheme = if (outdoor) light else dark, content = content)
}

@Composable
fun StageTimerApp(vm: MainViewModel) {
    val settings by vm.settings.collectAsStateWithLifecycle()
    val state by vm.controller.state.collectAsStateWithLifecycle()
    val strings by vm.repo.strings.collectAsStateWithLifecycle()
    val context = LocalContext.current

    var tab by rememberSaveable { mutableStateOf(Tab.TIMER) }
    var reviewId by rememberSaveable { mutableStateOf<String?>(null) }
    var hasMic by remember {
        mutableStateOf(
            ContextCompat.checkSelfPermission(context, Manifest.permission.RECORD_AUDIO) == PackageManager.PERMISSION_GRANTED
        )
    }
    val launcher = rememberLauncherForActivityResult(ActivityResultContracts.RequestPermission()) { granted ->
        hasMic = granted
    }
    LaunchedEffect(Unit) {
        if (!hasMic) launcher.launch(Manifest.permission.RECORD_AUDIO)
    }

    val running = state.isActive
    val view = LocalView.current
    DisposableEffect(running) {
        view.keepScreenOn = running
        onDispose { view.keepScreenOn = false }
    }

    val reviewing = reviewId?.let { id -> strings.firstOrNull { it.id == id } }

    StageTimerTheme(outdoor = settings.outdoorTheme) {
        BackHandler(enabled = reviewing != null || tab != Tab.TIMER) {
            if (reviewing != null) reviewId = null else tab = Tab.TIMER
        }
        Scaffold(
            containerColor = MaterialTheme.colorScheme.background,
            bottomBar = {
                if (reviewing == null) {
                    NavigationBar {
                        Tab.entries.forEach { t ->
                            NavigationBarItem(
                                selected = tab == t,
                                onClick = { if (!running) tab = t },
                                icon = { Icon(t.icon, contentDescription = t.label) },
                                label = { Text(t.label) },
                            )
                        }
                    }
                }
            },
        ) { padding ->
            Box(
                Modifier
                    .padding(padding)
                    .fillMaxSize()
                    .background(MaterialTheme.colorScheme.background)
            ) {
                when {
                    reviewing != null -> ReviewScreen(
                        str = reviewing,
                        onSave = { vm.repo.save(it) },
                        onDelete = { vm.repo.delete(it.id); reviewId = null },
                        onBack = { reviewId = null },
                    )
                    tab == Tab.HISTORY -> HistoryScreen(
                        strings = strings,
                        onOpen = { reviewId = it },
                        onExport = { shareText(context, strings.toCsv(), "Stage Timer export (CSV)") },
                    )
                    !hasMic -> PermissionScreen { launcher.launch(Manifest.permission.RECORD_AUDIO) }
                    tab == Tab.TIMER -> TimerScreen(
                        state = state,
                        settings = settings,
                        onStart = { vm.controller.start() },
                        onStop = { vm.controller.stop() },
                        onReview = { reviewId = it },
                    )
                    else -> SettingsScreen(
                        settings = settings,
                        state = state,
                        onChange = { vm.updateSettings(it) },
                        controller = vm.controller,
                    )
                }
            }
        }
    }
}

@Composable
fun PermissionScreen(onRequest: () -> Unit) {
    Column(
        Modifier
            .fillMaxSize()
            .padding(24.dp),
        verticalArrangement = Arrangement.Center,
        horizontalAlignment = Alignment.CenterHorizontally,
    ) {
        Text(
            "Stage Timer listens for your shots with the microphone. Nothing is recorded or saved except the shot times.",
            textAlign = TextAlign.Center,
            color = MaterialTheme.colorScheme.onBackground,
        )
        Button(onClick = onRequest, modifier = Modifier.padding(top = 16.dp)) { Text("Allow microphone") }
        Text(
            "If the prompt doesn't appear, allow it in Android Settings → Apps → Stage Timer → Permissions.",
            textAlign = TextAlign.Center,
            style = MaterialTheme.typography.bodySmall,
            color = MaterialTheme.colorScheme.onBackground.copy(alpha = 0.7f),
            modifier = Modifier.padding(top = 16.dp),
        )
    }
}

/** Horizontal level meter with a marker at the detection threshold. */
@Composable
fun LevelMeter(levelDb: Float, thresholdDb: Float, modifier: Modifier = Modifier) {
    val minDb = -60f
    fun frac(db: Float) = ((db - minDb) / -minDb).coerceIn(0f, 1f)
    val track = MaterialTheme.colorScheme.surfaceVariant
    val bar = MaterialTheme.colorScheme.primary
    val hot = StopRed
    val marker = MaterialTheme.colorScheme.onBackground
    Canvas(
        modifier
            .fillMaxWidth()
            .height(16.dp)
    ) {
        drawRect(track)
        drawRect(if (levelDb >= thresholdDb) hot else bar, size = Size(size.width * frac(levelDb), size.height))
        val x = size.width * frac(thresholdDb)
        drawLine(marker, Offset(x, 0f), Offset(x, size.height), strokeWidth = 3.dp.toPx())
    }
}

fun shareText(context: Context, text: String, subject: String) {
    val intent = Intent(Intent.ACTION_SEND).apply {
        type = "text/plain"
        putExtra(Intent.EXTRA_SUBJECT, subject)
        putExtra(Intent.EXTRA_TEXT, text)
    }
    context.startActivity(Intent.createChooser(intent, subject))
}
