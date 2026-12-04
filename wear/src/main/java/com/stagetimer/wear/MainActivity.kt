package com.stagetimer.wear

import android.app.Application
import android.content.Context
import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.activity.viewModels
import androidx.lifecycle.AndroidViewModel
import com.google.android.gms.wearable.Wearable
import com.stagetimer.core.SettingsStore
import com.stagetimer.core.ShotString
import com.stagetimer.core.StringRepository
import com.stagetimer.core.SyncPaths
import com.stagetimer.core.TimerController
import com.stagetimer.core.TimerSettings
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asStateFlow

class WearViewModel(app: Application) : AndroidViewModel(app) {
    val repo = StringRepository.get(app)
    private val settingsStore = SettingsStore(app)
    // Watch defaults: same as phone.
    private val _settings = MutableStateFlow(settingsStore.load())
    val settings: StateFlow<TimerSettings> = _settings.asStateFlow()

    private val syncPrefs = app.getSharedPreferences("sync", Context.MODE_PRIVATE)
    private val _syncStatus = MutableStateFlow("")
    val syncStatus: StateFlow<String> = _syncStatus.asStateFlow()

    val controller = TimerController(app, "watch").also { c ->
        c.updateSettings(_settings.value)
        c.onStringFinished = { s ->
            repo.save(s)
            syncPending()
        }
    }

    init {
        syncPending()
    }

    fun updateSettings(s: TimerSettings) {
        _settings.value = s
        settingsStore.save(s)
        controller.updateSettings(s)
    }

    private fun syncedIds(): Set<String> = syncPrefs.getStringSet("ids", emptySet()) ?: emptySet()

    fun unsyncedCount(): Int {
        val done = syncedIds()
        return repo.strings.value.count { it.id !in done }
    }

    /** Sends every string the phone hasn't received yet. Also re-sends edits when [all] is true. */
    fun syncPending(all: Boolean = false) {
        val done = syncedIds()
        val pending = repo.strings.value.filter { all || it.id !in done }
        if (pending.isEmpty()) {
            _syncStatus.value = "All strings are on the phone"
            return
        }
        _syncStatus.value = "Sending ${pending.size}…"
        val ctx = getApplication<Application>()
        Wearable.getNodeClient(ctx).connectedNodes
            .addOnSuccessListener { nodes ->
                if (nodes.isEmpty()) {
                    _syncStatus.value = "Phone not connected · ${pending.size} waiting"
                    return@addOnSuccessListener
                }
                val client = Wearable.getMessageClient(ctx)
                for (s in pending) {
                    sendOne(client, nodes.map { it.id }, s)
                }
            }
            .addOnFailureListener {
                _syncStatus.value = "Phone not reachable · ${pending.size} waiting"
            }
    }

    private fun sendOne(client: com.google.android.gms.wearable.MessageClient, nodeIds: List<String>, s: ShotString) {
        val bytes = s.toJson().toString().toByteArray(Charsets.UTF_8)
        var remaining = nodeIds.size
        var ok = false
        for (id in nodeIds) {
            client.sendMessage(id, SyncPaths.STRING, bytes).addOnCompleteListener { t ->
                if (t.isSuccessful) ok = true
                remaining--
                if (remaining == 0 && ok) {
                    val set = HashSet(syncedIds())
                    set.add(s.id)
                    syncPrefs.edit().putStringSet("ids", set).apply()
                    val left = unsyncedCount()
                    _syncStatus.value = if (left == 0) "All strings are on the phone" else "$left waiting"
                } else if (remaining == 0) {
                    _syncStatus.value = "Send failed · is the phone app installed?"
                }
            }
        }
    }

    override fun onCleared() {
        controller.release()
    }
}

class MainActivity : ComponentActivity() {
    private val vm: WearViewModel by viewModels()

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        setContent { WearApp(vm) }
    }
}
