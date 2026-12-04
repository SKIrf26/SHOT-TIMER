package com.stagetimer.phone

import android.app.Application
import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.activity.viewModels
import androidx.lifecycle.AndroidViewModel
import com.stagetimer.core.SettingsStore
import com.stagetimer.core.StringRepository
import com.stagetimer.core.TimerController
import com.stagetimer.core.TimerSettings
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asStateFlow

class MainViewModel(app: Application) : AndroidViewModel(app) {
    val repo = StringRepository.get(app)
    private val settingsStore = SettingsStore(app)
    private val _settings = MutableStateFlow(settingsStore.load())
    val settings: StateFlow<TimerSettings> = _settings.asStateFlow()

    val controller = TimerController(app, "phone").also { c ->
        c.updateSettings(_settings.value)
        c.onStringFinished = { s -> repo.save(s) }
    }

    fun updateSettings(s: TimerSettings) {
        _settings.value = s
        settingsStore.save(s)
        controller.updateSettings(s)
    }

    override fun onCleared() {
        controller.release()
    }
}

class MainActivity : ComponentActivity() {
    private val vm: MainViewModel by viewModels()

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        setContent { StageTimerApp(vm) }
    }
}
