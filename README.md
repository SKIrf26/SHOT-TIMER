# Stage Timer

A shot timer for Android phones and Wear OS watches, built for outdoor rifle stages with one shooter at a time.

## What it does

- **Start signal:** random delay (you set the range), fixed delay, instant, or listen-only (no beep; clock starts when you press Start).
- **Vibrate with the beep** so you feel the start through hearing protection.
- **Shot detection** from the microphone, with an adjustable threshold, live level meter, "loudest" readout for calibrating at the range, and echo/recoil rejection.
- **Accurate timing:** the app listens for its own start beep in the microphone, so speaker and mic delays cancel out. Shot times are taken from the audio samples, not from screen updates.
- **Par times:** one or more par beeps (e.g. `3.5` or `2, 5, 8`), with under/over results in review.
- **Auto-stop** after a quiet period or a shot count, or press Stop.
- **Review:** total time, first shot, every split, average/best/worst split, remove false pickups, stage name, points/hits, time penalties, hit factor, notes.
- **History** of every string, share a string as text, export everything as CSV.
- **Watch app** runs on its own (its own mic and speaker) and sends finished strings to the phone's history.
- **Outdoor (light) theme** for bright sun.

## ESP32 touch-screen version

The `esp32/` folder holds the same shot timer as firmware for the Waveshare ESP32-Touch-LCD-3.5. To build it, flash it and set it up, see [esp32/README.md](esp32/README.md).

## Getting the install files (APKs)

Every push to GitHub builds both apps automatically.

1. Put this folder in a GitHub repository (the `.github` folder must be included; it's hidden on Mac/Linux).
2. Open the repo's **Actions** tab and wait for "Build APKs" to finish (about 5 minutes; the first run can take longer).
3. Open the repo's **Releases** (right side of the main page). Each build has:
   - `StageTimer-phone.apk`
   - `StageTimer-watch.apk`

To build manually: Actions → Build APKs → Run workflow.

## Installing on the phone

1. On the phone, open the Releases page in the browser and download `StageTimer-phone.apk`.
2. Open it. Android will ask you to allow installs from your browser ("Install unknown apps"); allow it, then install.
3. Open Stage Timer and allow the microphone.

## Installing on the watch (Wear OS 3 or newer)

Watches can't install APKs from a browser, so you push it over Wi-Fi once:

1. On the watch: Settings → System → About → tap **Build number** 7 times to enable Developer options.
2. Settings → Developer options → turn on **ADB debugging** and **Wireless debugging**. Watch and phone must be on the same Wi-Fi.
3. Easiest from the phone: install a Wear APK installer app from the Play Store (for example "Bugjaeger" or "Wear Installer 2"), pair it with the watch using the pairing code shown under Wireless debugging, and install `StageTimer-watch.apk`.
   From a computer instead: `adb pair <watch-ip>:<pair-port>`, then `adb connect <watch-ip>:<port>`, then `adb install StageTimer-watch.apk`.
4. Open Stage Timer on the watch and allow the microphone. Turn Wireless debugging back off when done.

Updates install over the old version because every build is signed with the same key (`signing/stagetimer.keystore`). That key is only for sideloading; don't use it for a Play Store release.

## Setting it up at the range

1. Turn **alarm volume** all the way up (the beep uses the alarm channel so it's loud even when the ringer is silent).
2. Go to **Settings** and watch the meter. Have the "Loudest" readout catch a few shots (yours or a sighter). Rifle fire near the device usually reads close to 0 dB.
3. Set **Sensitivity threshold** comfortably below your shots and above the wind and other bays: -6 to -15 dB is a good starting point outdoors. The line on the meter shows the threshold.
4. Leave **Ignore quieter echoes** on: within half a second of a shot, anything 8 dB or more quieter than that shot is treated as an echo. If echoes still sneak in, raise the threshold a little or raise **Echo / recoil reject**; if fast follow-ups are missed, lower **Echo / recoil reject**.
5. Keep the phone or watch on you or close to the shooter. If the timer stays with the RO while the shooter moves away, sounds from the shooter get quieter, so lower the threshold.
6. If a stray sound is recorded anyway, delete that shot in Review.

## Project layout

- `core/` timing engine shared by both apps: audio capture, shot and beep detection, timer logic, storage
- `app/` phone app (Jetpack Compose)
- `wear/` watch app (Compose for Wear OS)
- `esp32/` firmware for the Waveshare ESP32-Touch-LCD-3.5 (PlatformIO)
- `.github/workflows/build.yml` automatic build (APKs), `.github/workflows/esp32.yml` (ESP32 firmware)

Open the folder in Android Studio to change or build it locally.
