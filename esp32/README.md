# Stage Timer for the Waveshare ESP32-Touch-LCD-3.5

The Stage Timer shot timer as standalone firmware for the
[Waveshare ESP32-Touch-LCD-3.5](https://docs.waveshare.com/ESP32-Touch-LCD-3.5)
(ESP32, 3.5" 320x480 ST7796 touch screen, ES8311 audio codec with mic and speaker header,
AXP2101 battery manager, PCF85063 clock, microSD).

It works like the phone app: it uses the same shot detector, the same start beep and par beeps,
and Review and History work the same way. Strings are saved to the microSD card in the same JSON format as the
phone app.

## What you need

- The board, with a speaker plugged into the speaker header (MX1.25).
- A microSD card (FAT32, 32 GB or smaller) to keep history. Without one, the timer still works but nothing is saved.
- Optional: a 3.7 V LiPo on the battery header.

## Getting the firmware

Every push to `main` that touches `esp32/` builds the firmware on GitHub.

1. Open the repo's **Releases** and find the newest **Stage Timer ESP32 firmware build**.
2. Download `StageTimer-ESP32-Touch-LCD-3.5.bin`.

To build it yourself: install [PlatformIO](https://platformio.org/install/cli), then run `pio run` in this folder.
The image is written to `.pio/build/full/StageTimer-full.bin`.

## Flashing

The `.bin` is one image for the whole flash. **Write it at offset 0x0.**

From a browser (Chrome or Edge):

1. Plug the board into USB-C and open <https://espressif.github.io/esptool-js/>.
2. Click **Connect** and pick the board's serial port. If it doesn't connect, hold **BOOT**, tap **RESET**, release **BOOT**, and try again.
3. The first time, click **Erase Flash**.
4. Set the flash address to `0x0`, choose the `.bin`, and click **Program**.
5. Tap **RESET** when it finishes.

From a computer with Python: `pip install esptool`, then

```
esptool --chip esp32 --baud 921600 write_flash 0x0 StageTimer-ESP32-Touch-LCD-3.5.bin
```

## Using it

- **Timer:** press **START** (or the **BOOT** button). After the delay the beep sounds and every shot is listed
  with its time and split. To end the string, **hold STOP**, or press BOOT. A short tap on STOP doesn't stop the
  string, so a bump can't end it early. You can turn this off in Settings. Auto-stop can also end the string.
- **Review:** tap **Review** after a string, or tap a string in History. It shows the total, first shot, every
  split, average, best and worst split, and par results. You can remove a false pickup and add the stage name,
  points, penalties and notes. Hit factor is worked out for you.
- **History:** every string, newest first.
  - **CSV** writes `/stagetimer/history.csv` to the SD card.
  - **Export** turns on the timer's own Wi-Fi network (`StageTimer-XXXX`, password `shottimer`). Join it with
    your phone and open `http://192.168.4.1`. The page lists every string, has **Download CSV** and
    **Download JSON** buttons, and sets the timer's clock from your phone so strings get dates. Turn Wi-Fi off
    again before you start a string.
- **Settings:** start mode and delays, par times, shot detection (presets, live mic meter with the threshold
  line and a "Loudest" readout, threshold, mic gain, echo and recoil reject, ignore quieter echoes), auto-stop,
  hold to stop, beep pitch, length and volume, test beep, outdoor theme and brightness.

## Setting it up at the range

1. Turn **Volume** up in Settings and press **Test beep**. It should be easy to hear through ear protection.
2. Pick a preset (**Rifle**, **Pistol** or **Dry fire**) as a starting point.
3. Watch the meter while a few shots are fired. **Loudest** catches the peak.
4. Set **Sensitivity threshold** comfortably below your shots and above wind and other bays. The line on the
   meter is the threshold, and the bar turns red above it. **Detections** counts what would register as shots.
5. If the meter sits at the top all the time, lower **Mic gain**. If quiet shots barely move it, raise the gain.
6. Leave **Ignore quieter echoes** on. If echoes still get in, raise the threshold a little, or raise
   **Echo / recoil reject**. If fast follow-up shots are missed, lower **Echo / recoil reject**.
7. If a stray sound is recorded anyway, remove that shot in Review.

The timer finds its own start beep in the mic to line up the clock. If it can't hear the beep (no speaker,
or the volume is very low), the times are still recorded but may be off by a few hundredths, and Review says so.

## Code layout

| File | What it does |
|---|---|
| `src/audio.cpp` | I2S full duplex at 48 kHz, ES8311 setup, beeps, shot detector and beep finder (ported from `core/AudioEngine.kt` and `core/Detectors.kt`) |
| `src/timer.cpp` | One string at a time: delay, beep, listen, stop (ported from `core/TimerController.kt`) |
| `src/models.cpp` | Settings, strings, JSON and CSV (same fields and columns as `core/Models.kt`) |
| `src/storage.cpp` | Settings in flash, strings on the SD card |
| `src/ui.cpp` | LVGL screens: Timer, History, Settings, Review |
| `src/webexport.cpp` | Wi-Fi hotspot, export page and clock sync |
| `src/board.cpp` | IO expander, touch, battery gauge, clock |
| `lib/es8311` | Espressif's ES8311 codec driver (Apache-2.0), as shipped in Waveshare's examples |

The large digits use JetBrains Mono (SIL Open Font License), converted with `lv_font_conv`.
