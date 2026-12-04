@file:OptIn(ExperimentalMaterial3Api::class)

package com.stagetimer.phone

import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.items
import androidx.compose.material3.Card
import androidx.compose.material3.ExperimentalMaterial3Api
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.unit.dp
import com.stagetimer.core.Fmt
import com.stagetimer.core.ShotString
import java.util.Locale

@Composable
fun HistoryScreen(strings: List<ShotString>, onOpen: (String) -> Unit, onExport: () -> Unit) {
    val onBg = MaterialTheme.colorScheme.onBackground
    Column(
        Modifier
            .fillMaxSize()
            .padding(horizontal = 16.dp)
    ) {
        Row(Modifier.fillMaxWidth(), verticalAlignment = Alignment.CenterVertically) {
            Text("History", style = MaterialTheme.typography.headlineSmall, color = onBg)
            Spacer(Modifier.weight(1f))
            TextButton(onClick = onExport, enabled = strings.isNotEmpty()) { Text("Export CSV") }
        }
        if (strings.isEmpty()) {
            Text(
                "No strings yet. Finished strings from the phone and the watch show up here.",
                color = onBg.copy(alpha = 0.7f),
                modifier = Modifier.padding(top = 24.dp),
            )
        }
        LazyColumn(Modifier.fillMaxSize()) {
            items(strings, key = { it.id }) { s ->
                Card(
                    onClick = { onOpen(s.id) },
                    modifier = Modifier
                        .fillMaxWidth()
                        .padding(vertical = 4.dp),
                ) {
                    Column(Modifier.padding(12.dp)) {
                        Row(verticalAlignment = Alignment.CenterVertically) {
                            Text(
                                s.stageName.ifBlank { "Untitled string" },
                                style = MaterialTheme.typography.titleMedium,
                                modifier = Modifier.weight(1f),
                            )
                            Text("${Fmt.t(s.rawTime)} s", style = MaterialTheme.typography.titleMedium, fontFamily = FontFamily.Monospace)
                        }
                        val hf = s.hitFactor?.let { "  ·  HF " + String.format(Locale.US, "%.3f", it) } ?: ""
                        val pen = if (s.penaltySec != 0.0) "  ·  +${Fmt.num(s.penaltySec)} pen" else ""
                        Text(
                            "${Fmt.date(s.createdAt)}  ·  ${s.device}  ·  ${s.shots.size} shots$pen$hf",
                            style = MaterialTheme.typography.bodySmall,
                        )
                    }
                }
            }
        }
    }
}
