# Feature Roadmap & Architecture Plan

This document captures the agreed next wave of firmware and web features so any developer or agent can pick up and implement them cleanly in phases.

**Baseline:** Commit `647dbf8` (100 Hz motor PWM, `160..800/1024` deadband-cleared duty, fixed WAV playback, 7 clips, orange `GPIO21` status LED, USB-awake-in-OFF, Cloudflare Pages auto-deploying `web/` from `main` at `https://xmas-train-upgrade.pages.dev/`).

**Hardware constraint:** No hardware or soldering changes. Keep existing wiring (`docs/WIRING.md`) and `D9` unused.

---

## 1. BLE Protocol Extensions (Backward-Compatible)

Keep all four existing characteristics (`Control`, `Profile`, `Audio`, `Telemetry`) compatible and add one new **Settings** characteristic to the primary service (`4fafc201-1fb5-459e-8fcc-c5c9c331914b`):

| Name | UUID | Properties | Payload |
|---|---|---|---|
| **Settings** | `e9b2a104-6c3f-4d8a-9b12-3f7e5c8a1d40` | `Read`, `Write` | **4 bytes:** `[uint8 flags, uint8 autopilotSpeed, uint8 reserved0, uint8 reserved1]` |

### `Settings.flags` bitmask
- **Bit 0 (`0x01`) — `keepRunningOnDisconnect`:** When `1`, closing/locking the phone or losing BLE does **not** stop the train. Explicit **STOP**, low-battery cutoff, and physical switch **OFF** still stop immediately. Default `0` (safe dead-man stop).
- **Bit 1 (`0x02`) — `autoChug`:** When `1`, firmware automatically starts speed-synced `chug` (`voices[0]`) whenever `|speed| >= 1` and stops it when `speed == 0`.
- **Bit 2 (`0x04`) — `departArrivalSfx`:** When `1`, plays a one-shot **Whistle** on departure (`0 → moving`, ≥ 8 s cooldown) and a one-shot **Bell** on arrival (`moving → 0` after ≥ 3 s of motion).
- **Bit 3 (`0x08`) — `jukebox`:** When `1`, `voices[1]` automatically advances through all music tracks with a ~1.5 s pause between songs.
- **Bit 4 (`0x10`) — `autopilot`:** Master toggle for **Autonomous Show Mode** running natively on the ESP32-S3 (continues running even if the phone disconnects or locks).

### `Telemetry.statusFlags` (existing byte 5)
Keep bits 0–3 unchanged and use bits 4–6 to report live state back to reconnecting clients:
- Bit 0: `isAudioPlaying` (existing)
- Bit 1: `stbyActive` (existing)
- Bit 2: `batteryFault` (existing)
- Bit 3: `awaitingNeutral` (existing)
- Bit 4: `autopilotActive` (new)
- Bit 5: `jukeboxActive` (new)
- Bit 6: `keepRunningActive` (new)

---

## 2. Firmware Design (`firmware/`)

### 2.1 Load-Compensated Battery Gauge (`motor_ctrl.cpp`)
- **Problem:** Under motor + audio load (~0.6–0.8 A), IR drop across the LiPo, protection MOSFET, JST, and stock switch causes a ~200–300 mV dip. On the flat LiPo curve (`3.70–3.85 V`), this reads as a 35–40% drop even though the battery is healthy.
- **Solution:**
  - Compute load-compensated open-circuit estimate for telemetry `%` and `mV`:
    `compMv = rawMv + (currentDuty / 800.f) * 220.f + (playing ? 40.f : 0.f)`
  - Smooth `compMv` with an EMA (`alpha = 0.08f` idle, `0.03f` under load).
  - **Soft low-battery cutoff** (protects cell life and keeps BLE alive before the Japcell pack's ~2.5 V hardware cutoff trips):
    - Trip `fault = true` if `compMv < 3300 mV` OR uncompensated `rawMv < 3000 mV` continuously for **2.0 s** (20 ADC ticks at 100 ms).
    - Clear `fault = false` when `compMv >= 3450 mV` and `rawMv <= 4300 mV`.
  - Keep physical switch-OFF detection at `rawMv < 1500 mV` for ~300 ms.

### 2.2 Keep-Running & Unattended Idle Auto-Sleep (`motion.h`, `motor_ctrl.cpp`, `ble_server.cpp`)
- **Keep-running:** In `Drive::watchdog()`, when `keepRunningOnDisconnect || autopilot` is enabled, skip the disconnect/800 ms heartbeat stop (still enforce `fault` cutoff and explicit `STOP`). When a client reconnects while moving, do not require neutral to take over, or show current live speed and let STOP/throttle immediately assume control.
- **Unattended idle auto-sleep:** In `motor_ctrl.cpp`, if `!connected && !autopilot && speed == 0 && !playing` continuously for **15 minutes** (45,000 ticks at 20 ms), call `returnToStandby()` so a forgotten ON switch won't drain the LiPo overnight.

### 2.3 Auto-Chug & Departure/Arrival SFX (`motor_ctrl.cpp`, `audio_eng.cpp`)
- Chug (`clip 3`) is treated as a dedicated motion-coupled sound rather than a song or one-shot.
- Track `wasMoving` in `motor_ctrl.cpp`:
  - `false → true` (`|speed| >= 1`): if `autoChug`, enqueue `StartLoop(3)`; if `departArrivalSfx` and ≥ 8 s since last departure whistle, enqueue `PlayOneShot(1)`.
  - `true → false` (`speed == 0`): if `autoChug`, enqueue `StopLoop(3)`; if `departArrivalSfx` and train moved for ≥ 3 s, enqueue `PlayOneShot(2)`.

### 2.4 Streaming MP3 Music (`minimp3`), 8-bit WAV SFX & Jukebox (`generate.mjs`, `import-audio.mjs`, `audio_eng.cpp`)
- **Hybrid streaming architecture (fixed ~13 KB RAM, zero full-file buffering):**
  - **Short SFX & chug (`voices[0]`, `voices[2..3]`):** Keep as canonical 16 kHz unsigned 8-bit mono WAVs for instant-start, zero-latency playback (`whistle.wav`, `bell.wav`, `chug.wav`).
  - **Full-length songs (`voices[1]`):** Stream-decode **mono 16 kHz 40 kbps MP3** frame-by-frame on Core 0 using single-header public-domain **`minimp3.h`** (`firmware/main/minimp3.h`).
    - All decoder state is `static` (not on stack): `mp3dec_t` (~6.5 KB) + `uint8_t inBuf[4096]` + `int16_t pcmBuf[1152]` (~2.3 KB) = **~13 KB total fixed RAM**, independent of song length.
    - Refills `inBuf` from LittleFS as each frame is consumed, decodes one frame at a time into `pcmBuf`, and feeds the existing `ring[1024]` mixer buffer (~5–8% of Core 0 at 240 MHz; Core 1 motor/BLE untouched).
    - `voices[1]` auto-detects `.mp3` vs `.wav` by filename suffix so both synthesized WAVs and full-length MP3s work seamlessly in the same playlist!
- **Space budget (6.2 MB `audio` partition):**
  - 4 full-length mono 40 kbps 16 kHz MP3s (~14 min total) = **~4.2 MB**!
  - Synthesized 8-bit WAV songs + SFX = **~0.8 MB**!
  - Total = **~5.0 MB** (over **1.2 MB** free for future clips).
- **Clip catalog (synthesized public-domain WAVs + full-length local mono MP3s via `firmware/import-audio.mjs`):**
  - `1`: `whistle.wav` — Real steam train whistle (2.7 s, 8-bit mono WAV)
  - `2`: `bell.wav` — Brass bell (8-bit mono WAV)
  - `3`: `chug.wav` — Speed-modulated chug (8-bit mono WAV)
  - `4`: `jingle.wav` — Jingle Bells (synthesized 8-bit mono WAV)
  - `5`: `merry.wav` — We Wish You a Merry Christmas (synthesized 8-bit mono WAV)
  - `6`: `silent.wav` — Glade Jul / Silent Night (synthesized 8-bit mono WAV)
  - `7`: `deck.wav` — Deck the Halls (synthesized 8-bit mono WAV)
  - `8`: `banjomus.mp3` — *Søren Banjomus* (full 2:52, 40 kbps mono 16 kHz MP3, local gitignored)
  - `9`: `rudolf.mp3` — *Rudolf med den røde tud* (full 2:48, 40 kbps mono 16 kHz MP3, local gitignored)
  - `10`: `driving.mp3` — *Driving Home for Christmas* (full 4:02, 40 kbps mono 16 kHz MP3, local gitignored)
  - `11`: `lastxmas.mp3` — *Last Christmas* (full 4:23, 40 kbps mono 16 kHz MP3, local gitignored)
- **Custom audio import helper:** [firmware/import-audio.mjs](file:///C:/dev/antigravity/xmas-train-upgrade/firmware/import-audio.mjs) converts local `.mp3` files in gitignored `firmware/audio-src/` using `ffmpeg` (`220 Hz–6.8 kHz` speaker bandpass + `dynaudnorm` loudness normalization + mono `-ac 1` at 16 kHz): full-length songs → 40 kbps mono `.mp3`, short SFX (`whistle.wav`) → canonical 44-byte 8-bit `.wav`.
- **Jukebox mode (`audio_eng.cpp`):** When `jukebox` is enabled and `voices[1]` finishes a song, wait 1.5 s and automatically open the next music clip (`4..11`, wrapping around, avoiding immediate repeats).

### 2.5 Autonomous Show Mode / Autopilot (`firmware/main/autopilot.h`)
Runs natively on the ESP32-S3 inside `controlTask` (50 Hz tick) so closing/locking the phone does not interrupt the show.

- **Activation:** Toggling `autopilot = true` via Settings:
  1. Forces `autoChug` behavior on and starts Jukebox music if no song is playing.
  2. Plays a departure **Whistle** (`clip 1`), pauses 0.8 s, then smoothly ramps forward (using Heavy Steam accel/decel curve) to **Cruise (`45%`)**.
- **State machine (gentle, natural pacing — never jerky):**
  - `CRUISE` (25–45 s random duration): holds steady at current target speed (`30%` gentle, `45%` normal, or `60%` brisk — capped safely so the train stays on track). Occasionally shifts smoothly to another cruise tier (only once per 25–45 s window, not constantly).
  - `AMBIENT_SFX`: independently every 35–65 s while cruising, plays a **Whistle** (60% chance) or **Bell** (40% chance), never repeating back-to-back.
  - `STATION_STOP` (every 2–3 cruise windows, ~70–110 s): rings **Bell**, ramps smoothly down to `0%`, pauses at the "station" for **6–10 s** (music continues!), blows **Whistle**, then ramps back into `CRUISE`.
- **Override / Safety:**
  - Any explicit **STOP**, manual non-zero throttle change from the user, `batteryFault`, or switch **OFF** immediately clears `autopilot = false`.
  - Add deterministic unit tests for `Autopilot` transitions in `firmware/tests/motion.cpp`.

---

## 3. Web App & Mobile-First UI Plan (`web/`)

Remember: `web/` auto-deploys to `https://xmas-train-upgrade.pages.dev/` from `main`. Every layout change must pass a **375 px mobile viewport** check with zero horizontal overflow.

### 3.1 Clean Mobile Cab Layout (`ControllerPanel.svelte`, `style.css`)
- **Header:** Brand + colored SVG battery badge + **⚙ Settings** button + **Connect/Disconnect** button (wraps cleanly on 375 px).
- **3D View:** Existing `TrainCanvas.svelte` + live status pill + speed meter + prominent **★ Autopilot** toggle button overlay/bar.
- **Throttle Card (phone-first + desktop):**
  - Slider (`-cap..+cap`)
  - Touch-friendly quick-step row: **`−`**, **`Slow (25%)`**, **`Cruise (50%)`**, **`Fast (80%)`**, **`+`** (stepping ±5% or ±10%).
  - `Coast to 0` + big red `■ STOP`.
  - Desktop keyboard shortcuts: `ArrowUp`/`W`, `ArrowDown`/`S`, `Space` = STOP, `1`–`9` = SFX/songs, `A` = Autopilot.
- **Soundboard Card (fixes mobile horizontal overflow!):**
  - Move **Chug** out of the Soundboard grid and into **Settings** (since it's a motor-coupled behavior, not a song/one-shot).
  - Compact header: `Soundboard` + `PLAYING/QUIET`, plus a second compact control row (`↻ Loop`, `♫ Jukebox`, `Mute`) so buttons never squeeze off-screen on 375 px phones.
  - **SFX row:** 2-column grid (`Whistle`, `Bell`).
  - **Songs grid:** **2 columns on mobile (`< 640px`)**, 4 columns on desktop, showing all 8 Christmas songs (English + Danish classics).
  - Volume slider.
- **⚙ Settings Drawer / Panel:**
  - **Train & Audio Behavior (synced to firmware via Settings characteristic):**
    - `Auto-Chug with motor`
    - `Departure whistle & arrival bell`
    - `Keep running when phone closes` (disables auto-stop on disconnect & hidden tab)
    - `Jukebox (play all songs)`
  - **Phone / App Behavior (local only):**
    - `Keep screen awake (Wake Lock)` — default ON when connected; uses `navigator.wakeLock.request("screen")` and re-acquires on `visibilitychange` when `keepRunning` is OFF.
  - **Driving Profile:** Presets (`Heavy Steam`, `Express`, `Instant`) + custom accel/decel/cap/curve sliders.

### 3.2 `localStorage` Persistence (`trainClient.ts`)
- Persist: `volume`, `profile`, `autoChug`, `departArrivalSfx`, `keepRunning`, `jukebox`, `repeatMode`, `wakeLock`.
- Push saved settings & profile to the train on connect (unless Autopilot is already running on the train — in that case, adopt the train's live state!).
- **NEVER store or restore `target` throttle** — throttle always starts at `0`.

### 3.3 3D Scene Atmosphere (`TrainCanvas.svelte`)
- Add a lightweight falling **snow particle field** (`THREE.Points`, ~180–250 flakes drifting gently downward and wrapping).
- Trigger an extra **steam puff burst** from the chimney whenever **Whistle** is pressed or when accelerating from `0`.

---

## 4. Implementation Status (All 4 Phases Completed · Commit `64ec364`)

All phases below are implemented, built, and verified on real hardware:

1. **Phase 1 — Firmware Core & Settings GATT (Done):**
   - Idle-anchored + slow load-compensated battery estimator (`+90 mV` motor / `+30 mV` audio, 3 s debounced cutoff at `3.30 V` resting / `2.95 V` raw) in `motor_ctrl.cpp`.
   - Settings BLE characteristic + 8-byte `Telemetry` (`statusFlags` bits 4–6 + live `song` clip ID at byte 6) in `ble_server.cpp` and `train.h`.
   - `keepRunningOnDisconnect`, 15-min unattended idle sleep, `autoChug`, `departArrivalSfx`, and decoupled motor STOP vs. music.
2. **Phase 2 — Streaming MP3 (`minimp3`), Full-Length Songs & Jukebox (Done):**
   - `minimp3.h` streaming decoder for `voices[1]` (~13 KB fixed static RAM, 24 KB `audioTask` stack) + `import-audio.mjs` producing full-length 32 kbps mono 16 kHz `.mp3` songs (`banjomus`, `rudolf`, `driving`, `lastxmas`) and 16-bit steam `whistle.wav`.
   - Synthesized songs kept at 16-bit PCM with fuller sustain + soft-clip compression (`generate.mjs`) to maximize SNR above the fixed DRV8833 analog floor.
   - Upgraded audio output stage to **10-bit `78.125 kHz` exact-divider LEDC** driven by a **16,000 Hz hardware GPTimer ISR** (`< 1 µs` jitter), plus Jukebox auto-advance and `command 5` (`⏭ Next`).
3. **Phase 3 — Autopilot Engine (Done):**
   - Implemented `firmware/main/autopilot.h` (stops music when disabled) + unit tests in `firmware/tests/motion.cpp`.
4. **Phase 4 — Mobile-First Web UI, Wake Lock & 3D Snow (Done):**
   - Settings drawer (with Autopilot cruise speed slider `25–70%`), Screen Wake Lock, `localStorage` prefs (never throttle), quick speed buttons (`− / Slow / Cruise / Fast / +`), desktop keyboard shortcuts, mobile-safe 2-column Soundboard with separated SFX vs. Music (`↻ Loop`, `♫ Jukebox`, `⏭ Next`, `■ Stop`, live `♫ Now Playing`), one-tap Reconnect banner, falling 3D snow & whistle steam bursts, and interactive arrow-key CLI in `firmware/flash_production.py`.
