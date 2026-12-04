@file:OptIn(ExperimentalMaterial3Api::class)

package com.stagetimer.phone

import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.itemsIndexed
import androidx.compose.foundation.text.KeyboardOptions
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.Delete
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.Button
import androidx.compose.material3.ExperimentalMaterial3Api
import androidx.compose.material3.HorizontalDivider
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.input.KeyboardType
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.stagetimer.core.Fmt
import com.stagetimer.core.ShotString
import com.stagetimer.core.summaryText
import java.util.Locale

@Composable
fun ReviewScreen(
    str: ShotString,
    onSave: (ShotString) -> Unit,
    onDelete: (ShotString) -> Unit,
    onBack: () -> Unit,
) {
    val context = LocalContext.current
    val onBg = MaterialTheme.colorScheme.onBackground
    var stage by remember(str.id) { mutableStateOf(str.stageName) }
    var points by remember(str.id) { mutableStateOf(str.points?.let { Fmt.num(it) } ?: "") }
    var penalty by remember(str.id) { mutableStateOf(if (str.penaltySec == 0.0) "" else Fmt.num(str.penaltySec)) }
    var notes by remember(str.id) { mutableStateOf(str.notes) }
    var confirmDelete by remember { mutableStateOf(false) }
    var savedMsg by remember(str) { mutableStateOf(false) }

    val edited = str.copy(
        stageName = stage.trim(),
        points = points.replace(',', '.').toDoubleOrNull(),
        penaltySec = penalty.replace(',', '.').toDoubleOrNull() ?: 0.0,
        notes = notes,
    )

    LazyColumn(
        Modifier
            .fillMaxSize()
            .padding(horizontal = 16.dp)
    ) {
        item { Column {
            Row(Modifier.fillMaxWidth(), verticalAlignment = Alignment.CenterVertically) {
                TextButton(onClick = onBack) { Text("‹ Back") }
                Spacer(Modifier.weight(1f))
                TextButton(onClick = { shareText(context, edited.summaryText(), edited.stageName.ifBlank { "Shot string" }) }) { Text("Share") }
                TextButton(onClick = { confirmDelete = true }) { Text("Delete", color = MaterialTheme.colorScheme.error) }
            }
            Text(
                "${Fmt.date(str.createdAt)} · recorded on ${str.device} · ${str.mode.label}",
                style = MaterialTheme.typography.bodySmall,
                color = onBg.copy(alpha = 0.7f),
            )
            if (!str.beepSynced) {
                Text(
                    "Start beep wasn't detected by the mic for this string; times may be slightly off.",
                    style = MaterialTheme.typography.bodySmall,
                    color = MaterialTheme.colorScheme.error,
                )
            }
            Spacer(Modifier.height(12.dp))
        } }

        item { Column {
            Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.SpaceBetween) {
                Big("TIME", Fmt.t(edited.rawTime))
                Big("SHOTS", edited.shots.size.toString())
                Big("FIRST", Fmt.t(edited.firstShot))
            }
            Spacer(Modifier.height(8.dp))
            Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.SpaceBetween) {
                Small("Avg split", Fmt.t(edited.avgSplit))
                Small("Best split", Fmt.t(edited.bestSplit))
                Small("Worst split", Fmt.t(edited.worstSplit))
            }
            Spacer(Modifier.height(8.dp))
            Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.SpaceBetween) {
                Small("Final (w/ penalties)", Fmt.t(edited.finalTime))
                Small("Hit factor", edited.hitFactor?.let { String.format(Locale.US, "%.4f", it) } ?: "--")
            }
            if (edited.parTimesSec.isNotEmpty()) {
                Spacer(Modifier.height(8.dp))
                edited.parTimesSec.forEach { p ->
                    val inPar = edited.shots.count { it.timeSec <= p }
                    val diff = edited.rawTime - p
                    val verdict = when {
                        edited.shots.isEmpty() -> "no shots"
                        diff <= 0 -> "${Fmt.t(-diff)} under"
                        else -> "${Fmt.t(diff)} over"
                    }
                    Text(
                        "Par ${Fmt.t(p)}: $inPar shots before the par beep · last shot $verdict",
                        color = if (diff <= 0) GoGreen else MaterialTheme.colorScheme.error,
                        style = MaterialTheme.typography.bodyMedium,
                    )
                }
            }
            Spacer(Modifier.height(12.dp))
        } }

        item { Column {
            OutlinedTextField(
                value = stage,
                onValueChange = { stage = it },
                label = { Text("Stage / drill name") },
                singleLine = true,
                modifier = Modifier.fillMaxWidth(),
            )
            Row(Modifier.fillMaxWidth()) {
                OutlinedTextField(
                    value = points,
                    onValueChange = { points = it },
                    label = { Text("Points / hits") },
                    singleLine = true,
                    keyboardOptions = KeyboardOptions(keyboardType = KeyboardType.Decimal),
                    modifier = Modifier.weight(1f),
                )
                Spacer(Modifier.width(8.dp))
                OutlinedTextField(
                    value = penalty,
                    onValueChange = { penalty = it },
                    label = { Text("Penalty sec") },
                    singleLine = true,
                    keyboardOptions = KeyboardOptions(keyboardType = KeyboardType.Decimal),
                    modifier = Modifier.weight(1f),
                )
            }
            OutlinedTextField(
                value = notes,
                onValueChange = { notes = it },
                label = { Text("Notes") },
                modifier = Modifier.fillMaxWidth(),
            )
            Row(verticalAlignment = Alignment.CenterVertically, modifier = Modifier.padding(vertical = 8.dp)) {
                Button(onClick = { onSave(edited); savedMsg = true }) { Text("Save") }
                if (savedMsg) Text("  Saved", color = GoGreen)
            }
            Text(
                "Tap the trash icon on a shot to remove a false pickup (echo, another shooter, a dropped mag).",
                style = MaterialTheme.typography.bodySmall,
                color = onBg.copy(alpha = 0.6f),
            )
            Spacer(Modifier.height(8.dp))
            Row(Modifier.fillMaxWidth()) {
                Text("#", Modifier.weight(0.5f), color = onBg.copy(alpha = 0.6f))
                Text("Time", Modifier.weight(1f), color = onBg.copy(alpha = 0.6f))
                Text("Split", Modifier.weight(1f), color = onBg.copy(alpha = 0.6f))
                Text("Level", Modifier.weight(0.8f), color = onBg.copy(alpha = 0.6f))
                Spacer(Modifier.width(48.dp))
            }
            HorizontalDivider()
        } }

        itemsIndexed(str.shots) { i, shot -> Column {
            val split = if (i == 0) null else shot.timeSec - str.shots[i - 1].timeSec
            Row(Modifier.fillMaxWidth(), verticalAlignment = Alignment.CenterVertically) {
                Text("${i + 1}", Modifier.weight(0.5f), color = onBg)
                Text(Fmt.t(shot.timeSec), Modifier.weight(1f), color = onBg, fontFamily = FontFamily.Monospace, fontSize = 18.sp)
                Text(split?.let { "+" + Fmt.t(it) } ?: "first", Modifier.weight(1f), color = onBg, fontFamily = FontFamily.Monospace)
                Text("${Fmt.db(shot.peakDb)} dB", Modifier.weight(0.8f), color = onBg.copy(alpha = 0.6f), textAlign = TextAlign.Start)
                IconButton(onClick = {
                    onSave(edited.copy(shots = str.shots.filterIndexed { j, _ -> j != i }))
                }) {
                    Icon(Icons.Filled.Delete, contentDescription = "Remove shot ${i + 1}", tint = onBg.copy(alpha = 0.6f))
                }
            }
            HorizontalDivider(color = MaterialTheme.colorScheme.surfaceVariant)
        } }
        item { Spacer(Modifier.height(24.dp)) }
    }

    if (confirmDelete) {
        AlertDialog(
            onDismissRequest = { confirmDelete = false },
            confirmButton = {
                TextButton(onClick = { confirmDelete = false; onDelete(str) }) { Text("Delete") }
            },
            dismissButton = {
                TextButton(onClick = { confirmDelete = false }) { Text("Cancel") }
            },
            title = { Text("Delete this string?") },
            text = { Text("This can't be undone.") },
        )
    }
}

@Composable
private fun Big(label: String, value: String) {
    Column(horizontalAlignment = Alignment.CenterHorizontally) {
        Text(label, style = MaterialTheme.typography.labelMedium, color = MaterialTheme.colorScheme.onBackground.copy(alpha = 0.6f))
        Text(value, fontSize = 34.sp, fontWeight = FontWeight.Bold, fontFamily = FontFamily.Monospace, color = MaterialTheme.colorScheme.onBackground)
    }
}

@Composable
private fun Small(label: String, value: String) {
    Column {
        Text(label, style = MaterialTheme.typography.labelSmall, color = MaterialTheme.colorScheme.onBackground.copy(alpha = 0.6f))
        Text(value, fontSize = 18.sp, fontFamily = FontFamily.Monospace, color = MaterialTheme.colorScheme.onBackground)
    }
}
