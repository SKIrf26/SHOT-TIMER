package com.stagetimer.phone

import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.items
import androidx.compose.material3.Button
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.HorizontalDivider
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.stagetimer.core.Fmt
import com.stagetimer.core.Phase
import com.stagetimer.core.StartMode
import com.stagetimer.core.TimerSettings
import com.stagetimer.core.TimerUiState
import com.stagetimer.core.summary

@Composable
fun TimerScreen(
    state: TimerUiState,
    settings: TimerSettings,
    onStart: () -> Unit,
    onStop: () -> Unit,
    onReview: (String) -> Unit,
) {
    val onBg = MaterialTheme.colorScheme.onBackground
    val running = state.isActive
    Column(
        Modifier
            .fillMaxSize()
            .padding(16.dp),
        horizontalAlignment = Alignment.CenterHorizontally,
    ) {
        Text(
            settings.summary(),
            style = MaterialTheme.typography.bodyMedium,
            color = onBg.copy(alpha = 0.7f),
            textAlign = TextAlign.Center,
        )
        Spacer(Modifier.height(8.dp))

        val lastShot = state.shots.lastOrNull()?.timeSec
        val big = when (state.phase) {
            Phase.WAITING -> "STANDBY"
            Phase.RUNNING -> Fmt.t(lastShot ?: state.elapsedSec)
            else -> Fmt.t(lastShot ?: 0.0)
        }
        val bigSize = if (state.phase == Phase.WAITING) 56.sp else 96.sp
        val bigColor = when {
            state.phase == Phase.WAITING -> MaterialTheme.colorScheme.secondary
            state.phase == Phase.RUNNING && lastShot == null -> onBg.copy(alpha = 0.5f)
            else -> onBg
        }
        Text(
            big,
            fontSize = bigSize,
            fontFamily = FontFamily.Monospace,
            fontWeight = FontWeight.Bold,
            color = bigColor,
            maxLines = 1,
        )

        Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.SpaceEvenly) {
            Stat("SHOTS", state.shots.size.toString())
            Stat("FIRST", Fmt.t(state.shots.firstOrNull()?.timeSec))
            val split = if (state.shots.size >= 2) state.shots[state.shots.size - 1].timeSec - state.shots[state.shots.size - 2].timeSec else null
            Stat("SPLIT", Fmt.t(split))
        }

        if (state.phase == Phase.RUNNING) {
            Text(
                "Clock ${Fmt.t(state.elapsedSec)}" +
                    if (settings.parEnabled && settings.parTimesSec.isNotEmpty() && settings.startMode != StartMode.LISTEN)
                        "   ·   Par beeps ${state.parsPlayed}/${settings.parTimesSec.size}" else "",
                color = onBg.copy(alpha = 0.6f),
                style = MaterialTheme.typography.bodySmall,
            )
        }

        Spacer(Modifier.height(8.dp))
        LevelMeter(levelDb = if (running) state.levelDb else -90f, thresholdDb = settings.thresholdDb)

        if (state.phase == Phase.DONE && !state.beepSynced && settings.startMode != StartMode.LISTEN) {
            Text(
                "The mic didn't clearly hear the start beep, so times may be off by a few hundredths. Turn the volume up.",
                color = MaterialTheme.colorScheme.error,
                style = MaterialTheme.typography.bodySmall,
                modifier = Modifier.padding(top = 6.dp),
            )
        }
        state.error?.let {
            Text(it, color = MaterialTheme.colorScheme.error, modifier = Modifier.padding(top = 6.dp))
        }

        LazyColumn(
            Modifier
                .weight(1f)
                .fillMaxWidth()
                .padding(top = 8.dp)
        ) {
            val indexed = state.shots.mapIndexed { i, s -> i to s }.reversed()
            items(indexed, key = { it.first }) { (i, shot) -> Column {
                val split = if (i == 0) null else shot.timeSec - state.shots[i - 1].timeSec
                Row(
                    Modifier
                        .fillMaxWidth()
                        .padding(vertical = 6.dp),
                    verticalAlignment = Alignment.CenterVertically,
                ) {
                    Text("#${i + 1}", Modifier.weight(0.6f), color = onBg.copy(alpha = 0.6f), fontSize = 18.sp)
                    Text(Fmt.t(shot.timeSec), Modifier.weight(1f), color = onBg, fontSize = 22.sp, fontFamily = FontFamily.Monospace, fontWeight = FontWeight.SemiBold)
                    Text(
                        if (split == null) "first" else "+" + Fmt.t(split),
                        Modifier.weight(1f),
                        color = onBg.copy(alpha = 0.8f),
                        fontSize = 18.sp,
                        fontFamily = FontFamily.Monospace,
                        textAlign = TextAlign.End,
                    )
                }
                HorizontalDivider(color = MaterialTheme.colorScheme.surfaceVariant)
            } }
        }

        val finished = state.lastString
        if (state.phase == Phase.DONE && finished != null) {
            val id = finished.id
            OutlinedButton(
                onClick = { onReview(id) },
                modifier = Modifier
                    .fillMaxWidth()
                    .padding(bottom = 8.dp),
            ) { Text("Review, score & name this string") }
        }

        Button(
            onClick = if (running) onStop else onStart,
            colors = ButtonDefaults.buttonColors(
                containerColor = if (running) StopRed else GoGreen,
                contentColor = Color.White,
            ),
            modifier = Modifier
                .fillMaxWidth()
                .height(80.dp),
        ) {
            Text(
                when {
                    running -> "STOP"
                    state.phase == Phase.DONE -> "START AGAIN"
                    else -> "START"
                },
                fontSize = 30.sp,
                fontWeight = FontWeight.Bold,
            )
        }
    }
}

@Composable
private fun Stat(label: String, value: String) {
    Column(horizontalAlignment = Alignment.CenterHorizontally) {
        Text(label, style = MaterialTheme.typography.labelMedium, color = MaterialTheme.colorScheme.onBackground.copy(alpha = 0.6f))
        Text(value, fontSize = 26.sp, fontFamily = FontFamily.Monospace, color = MaterialTheme.colorScheme.onBackground)
    }
}
