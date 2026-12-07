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

**Screen speed:** the screen runs at 80 MHz, as in Waveshare's own factory firmware, for smoother scrolling. If the picture ever looks garbled, hold BOOT while you power on to start at the slower 40 MHz. Pixels go to the panel in whole blocks from a task on the second core, so drawing the next part of the screen overlaps with sending the last one.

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

After power-on (and the intro) the **home screen** opens. It has big buttons for **Timers**, **Shots counted** and
**Drills**, and small ones for **History**, **Settings** and **Phone** link. New sections are one line each in
`HOME_ITEMS` in `src/ui.cpp`.

Inside a section, the top bar has **Home**, the section button, **History**, **Settings** and the battery level. In
Timers, tap the section button again to pick the shot timer, USPSA, IPSC or ISSF. The **BOOT** button starts and
stops in every mode; on the home screen it opens the last section you used.

### Phone app

Its home screen is laid out like the timer's: **At the line** (Drills, Shot Scan, Logbook, History), **Range kit**,
**Gun safe** and **Setup** (Settings, Gear profiles, Spreadsheets). Tap a tile to open it, and the arrow at the top
(or the phone's Back) to return. The bar at the bottom has Home, Drills, Scan and Settings.

### Range kit

The home screen's **Range kit** tiles keep track of gear between trips. The data is in the timer's own flash, so it
doesn't need an SD card. The phone app's home screen has the same tiles and shows and edits all of it.

- **Gear profile.** Pick one on the home screen (Pistol and Rifle to start; add more in the phone app). The pack list
  follows it and each flag records it.
- **Fix later.** The warning button at the top of every timer screen flags a problem in one tap: pick Mag, Optic,
  Light and so on (with an optional number, such as Mag 3). The flag is filed against the last stage or drill and the
  gear profile. Add a voice note (up to 20 seconds, recorded with the built-in mic) or a few words. The Fix later tile
  lists open items; mark them fixed when done. The phone app plays the voice notes.
- **Supplies.** Tap an item to flag it as running low or needing a charge. The top of the page is one list for the
  next trip: what to restock, what to charge, and what went missing, got used up or was lent out.
- **Pack list.** On **Packing**, tick items as they go in the bag. On **Pack-up**, mark each one back in the bag,
  missing, used up or lent out (with who has it). **Start the next packing list** turns the problems into reminders.
- **Scorecard.** Strings with a match name (USPSA, IPSC and ISSF modes) are grouped by match. Tap a stage to enter
  the posted hit factor, points and place, or mark it score pending. Export it as CSV to the SD card or from the
  phone app.

### Logbook (Save session)

After a string, the timer screen shows **Review** and **Save session**. Save session opens a logbook entry with the
date, the stage or drill, the elapsed time, shots and first shot already filled in. Type a score, pick the
equipment kit (it starts on the kit you're counting rounds for) and add a note, then **Save to the logbook**.
Pick a different kit and the string's rounds move to that kit's firearm, accessories and ammo, so nothing is
counted twice.

**Logbook** on the home screen lists the sessions; tap one to change it or delete it. The phone app's **Logbook**
tile shows the same entries and can edit them, and downloads `logbook.csv`. The timer also keeps
`/stagetimer/logbook.csv` up to date on the SD card after every change.

### Shot Scan

Score paper targets with your phone. In the phone app, tap **Scan**, pick the target (ISSF 10 m air
pistol, 10 m air rifle, 25 / 50 m pistol, 50 m rifle, or a bullseye with 1 inch rings) and the bullet size, then
photograph the target straight on.

- The app finds the black, lines up the rings (it allows for a slightly tilted photo) and finds the holes. If
  something is off, use **Centre** and **Black edge** to place the rings, tap to add a hole, drag one to move it,
  or select it and use the arrows or **Remove**.
- Holes are scored by the gauge rule: a hole touching a line gets the higher ring. **Close calls** (yellow) are
  within a whisker of a line. **Next close call** zooms in on each one so you can check it.
- The result shows the score, X / inner tens, group size and where the group centre sits.
- Add a name and session notes, then **Save to the timer**. The score, every hole and the photo (cropped to the
  target) are kept on the SD card in `/stagetimer/scans`, or in the timer's memory when there is no card.
- **Over time** charts score % and group size for all saved targets (or one target type), with best, average and
  last 5.
- A saved scan exports a one-page **PDF** (photo with the scored holes, stats and notes) and a **CSV** of its
  holes. **All scans (CSV)** exports one row per target.

On the timer, **Shot Scan** on the home screen lists the saved targets with a trend chart. Open one for a
to-scale drawing of the target and holes, the scores, close calls and notes.

### Gun safe

The home screen's **GUN SAFE** section keeps track of what you own and what it needs. Everything is saved in the
timer's internal flash (no SD card needed) and is also on the phone app's **Safe** tab.

- **Inventory**: firearms, accessories (optics, lights, suppressors, mags) and other gear, with make, model,
  serial, caliber, round count and notes. Each item has its own maintenance tasks and work log.
- **Kits**: a firearm saved with its accessories and ammo. Pick the kit you're shooting under
  **Count rounds for**: every live-fire string and every counted shot adds rounds to that kit's firearm and
  accessories and takes them off its ammo. Dry-fire drills don't count. Choose "Nothing (off)" to stop counting.
- **Ammo**: each caliber and load with rounds on hand and an optional "warn at or below" level. The home tile
  shows how many are low.
- **Service** (maintenance dashboard): every task, most due first. A task is due after a number of rounds, a
  number of days, or whichever comes first, and shows **Soon** from 80%. New firearms start with Clean
  (500 rounds or 90 days), Lubricate (250 rounds or 30 days) and Recoil spring (5,000 rounds). Tap **Done** to
  log it and restart the count.
- **Spreadsheets**: Inventory and Service have **Export spreadsheets to SD card**, which saves
  `safe-inventory.csv`, `safe-ammo.csv`, `safe-kits.csv`, `safe-maintenance.csv` and `safe-log.csv` in
  `/stagetimer`. The phone app's **Spreadsheets** tile downloads the same files.

### Modes

- **Shot timer.** Press **START**. After the delay the beep sounds, and every shot is listed with its time and
  split. To end the string, **hold STOP**, or press BOOT. Tap **Review** to see every split, par results, remove
  a false pickup, and add a name, points, penalties and notes.
- **Shots fired counter.** It counts every shot it hears. A ring fills toward your goal and pulses on each shot.
  The screen also shows shots in the last minute, session time, last split, a 5-minute activity chart and a
  lifetime round count that survives power-off. **+1** and **-1** fix a miscount. **Hold Reset** starts a new session.
- **USPSA stage** and **IPSC stage.** Time the stage like the shot timer. When the string ends, the scoring
  page opens. Enter A, C, D, misses, no-shoots and procedurals. Points and hit factor use Comstock scoring for
  the power factor you pick: A 5; C 4 or 3; D 2 or 1 (Major or Minor); minus 10 for each miss, no-shoot and
  procedural. Set the division and the match name under Settings, Mode & match. History shows match totals
  (stages, points, time, average hit factor).
- **ISSF series (25 m pistol).** Pick the event under Settings, Mode & match:
  - Rapid fire pistol: 5 shots in 8, 6 or 4 s, 12 series.
  - 25 m pistol precision: 5 shots in 5 minutes, 6 series.
  - 25 m pistol rapid (duel): 5 cycles of 7 s red and 3 s green, one shot each, 6 series.
  - Standard pistol: 5 shots in 150, 20 or 10 s, 12 series.

  **START SERIES** runs the LOAD countdown (adjustable, or off), then ATTENTION on a red screen for 7 s. The
  screen then turns green with a beep, counts down the window, and ends it with a low beep. Shots outside a
  green window are counted as late. Then type in the series score and press **Save & next**.
- **Intro.** At power-on a short animation plays: a rifleman aims, fires and hits the target, then the title
  comes up. It lasts under five seconds. Tap the screen or press BOOT to skip it, or switch it off in Settings,
  Display, Intro animation. The phone app plays the same intro once each time you open it.
- **Phone link.** Settings, Phone link. Two ways to connect the phone app (every setting, all 40 drill lessons with
  pictures, recent strings, CSV and JSON downloads):
  - **Join my phone's hotspot (best):** turn on the phone's personal hotspot, type its name and password on the timer
    (or save them in the phone app), and tap Join. The timer shows a QR code for the app (also `stagetimer.local`).
    The phone keeps its internet, so video links work.
  - **The timer's own Wi-Fi:** scan the QR code to join (password `shottimer`); the app opens by itself on most phones,
    or open http://192.168.4.1. The phone has no internet on this network, so the app explains how to watch videos.

  Shots can't be timed while the link is on.
- **Drill videos.** Each drill links to a YouTube search for that drill (in the phone app, and as a QR code on the
  lesson's last card). No openly licensed (Creative Commons) shooting-drill video library exists that we could
  bundle, and links to single videos break when they're removed, so searches are the reliable option.
- **Practice drills.** 20 pistol and 20 rifle drills (Bill Drill, El Presidente, F.A.S.T., Dot Torture,
  reloads, transitions, rifle position changes, rapid sitting and prone strings, dry fire and more). Tap a drill
  for a lesson: an overview card (distance, target, rounds, start, par, goal), one card per step, and a coach's
  tip. Swipe or use Prev / Next. **Run this drill** opens the timer with the drill's par and round count; the
  result shows PASS or how far over par you were, and the string is saved under the drill's name. Goal times
  are typical club benchmarks, not official standards.
  Every card has a small picture of the step (drawn by `tools/drill_art.py`, about 110 KB compressed).

### History and exports

- The drop-down filters by mode. USPSA, IPSC and ISSF also show totals for each match.
- **SD card button** writes these files to `/stagetimer` on the card:
  - `history.csv`: every string, one row per shot. These are the same columns as the phone app.
  - `uspsa.csv` and `ipsc.csv`: one row per stage, with date, match, stage, division, power factor, time, the
    A, C, D, M, NS and Proc counts, points, hit factor, shot count, first shot and splits.
  - `issf.csv`: one row per series, with event, series, time limit, shots, late shots, score and shot times.
- The **Wi-Fi button** turns on the timer's own network (`StageTimer-XXXX`, password `shottimer`). Join it on
  your phone and open `http://192.168.4.1` to download the same files, plus everything as JSON. The page also
  sets the timer's clock. Turn Wi-Fi off again before shooting.

**About match result files:** no USPSA, IPSC or ISSF file exists that a competitor submits from a shot timer.
At USPSA and IPSC matches, range officers score every stage in PractiScore, and the match director uploads
the results. PractiScore only reads timers from a few brands over Bluetooth, and their protocols aren't public.
At ISSF matches, electronic targets or the scoring office record the scores. The exports above are for your own
records and spreadsheets, so they use plain CSV with the fields those sports use.

### Settings

Settings is a short menu: **Mode & match**, **Start signal & par**, **Shot detection** (with the live meter and
presets), **Stopping**, **Beep**, **Display**, and **Clock & about**. Each opens its own page.

## Setting it up at the range

1. Turn **Volume** up in Settings and press **Test beep**. It should be easy to hear through ear protection.
2. Open **Settings, Mic profiles**, stay on the **Live** tab and pick a preset (**Rifle** or **Pistol**) as a starting point.
3. Watch the meter while a few shots are fired. **Loudest** catches the peak.
4. Set **Sensitivity threshold** comfortably below your shots and above wind and other bays. The line on the
   meter is the threshold, and the bar turns red above it. **Detections** counts what would register as shots.
5. If the meter sits at the top all the time, lower **Mic gain**. If quiet shots barely move it, raise the gain.
6. Leave **Ignore quieter echoes** on. If echoes still get in, raise the threshold a little, or raise
   **Echo / recoil reject**. If fast follow-up shots are missed, lower **Echo / recoil reject**.
7. If a stray sound is recorded anyway, remove that shot in Review.

### Mic profiles

The mic has four profiles, each with its own **Sensitivity** and **Mic gain** sliders. The unit switches between
them on its own depending on what you open:

| Profile | Used by |
| --- | --- |
| Live fire | Timers (USPSA, IPSC, ISSF, standard) and live-fire drills |
| Dry fire | Drills with no rounds (dry-fire drills) |
| Shots counted | The Shots counted screen |
| Voice notes | Recording a Fix later voice note |

Tap a tab in **Settings, Mic profiles** to tune that profile with the live meter. The same sliders are in the
phone app under Settings. Beep volume and voice note volume are set separately under **Beep & sound**.

The timer finds its own start beep in the mic to line up the clock. If it can't hear the beep (no speaker,
or the volume is very low), the times are still recorded but may be off by a few hundredths, and Review says so.

## Code layout

| File | What it does |
|---|---|
| `src/audio.cpp` | I2S full duplex at 48 kHz, ES8311 setup, beeps, shot detector and beep finder (ported from `core/AudioEngine.kt` and `core/Detectors.kt`) |
| `src/timer.cpp` | One string at a time: delay, beep, listen, stop (ported from `core/TimerController.kt`) |
| `src/models.cpp` | Settings, strings, JSON and CSV (same fields and columns as `core/Models.kt`) |
| `src/storage.cpp` | Settings in flash, strings on the SD card |
| `src/ui.cpp` | Top bar, page switching, mode menu |
| `src/page_*.cpp` | Screens: timer, counter, ISSF, drills, review and scoring, history, settings |
| `src/font_ui_*.c` | Inter (SIL Open Font License, see `fonts/`) with the LVGL symbols, generated with lv_font_conv |
| `tools/drill_art.py` | Draws the lesson pictures and writes `src/drill_art.cpp` |
| `sim/` | PC preview: builds the real screens on a PC and saves screenshots (`sim/run.sh`) |
| `src/drills.cpp` | The 40 practice drills, written as step-by-step lessons |
| `src/ui_common.cpp` | Shared widgets: steppers, switches, overlays, keyboard, meter |
| `src/webexport.cpp` | Wi-Fi hotspot, export page and clock sync |
| `src/board.cpp` | IO expander, touch, battery gauge, clock |
| `lib/es8311` | Espressif's ES8311 codec driver (Apache-2.0), as shipped in Waveshare's examples |

The large digits use JetBrains Mono (SIL Open Font License), converted with `lv_font_conv`.
