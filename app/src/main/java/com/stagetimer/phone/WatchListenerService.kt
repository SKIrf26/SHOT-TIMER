package com.stagetimer.phone

import com.google.android.gms.wearable.MessageEvent
import com.google.android.gms.wearable.WearableListenerService
import com.stagetimer.core.ShotString
import com.stagetimer.core.StringRepository
import com.stagetimer.core.SyncPaths
import org.json.JSONObject

/** Receives finished strings from the watch app and adds them to the phone's history. */
class WatchListenerService : WearableListenerService() {
    override fun onMessageReceived(messageEvent: MessageEvent) {
        if (messageEvent.path != SyncPaths.STRING) return
        try {
            val s = ShotString.fromJson(JSONObject(String(messageEvent.data, Charsets.UTF_8)))
            StringRepository.get(applicationContext).save(s)
        } catch (_: Exception) {
        }
    }
}
