# Project Specification: Smart Christmas Train (ESP32-S3 + Svelte 3D Controller)

> **Current production behavior** · See the [upgrade plan](docs/PLAN.md) for proposed changes and known issues.
> Install the final wiring directly in the open train. Check each stage before connecting the next load. Use the [installation checklist](docs/install.svg).
> Use [the wiring guide](docs/WIRING.md) for assembly and [STATUS](STATUS.md) for validation.
>
> * USB-C charging in OFF is required. The protected Japcell pack stays wired to BAT pads upstream of the original positive switch. The switch feeds VM and the D0 divider. OFF selects periodic light sleep before BLE startup. D10 is unused. Charge status uses the onboard red LED.
>
> * Reverse moves to D8/GPIO7. D9/GPIO8 is an optional low-current LED output only. Leave the stock bulb feed insulated until rated. D3 controls active-high enable (nSLEEP). Use 25 Ω in series with the speaker, rated for 1 W total.
> * Motor PWM runs at **100 Hz** (`166..800/1024` for `1–100%` throttle, `0` when stopped) to clear gearbox stiction without 1 kHz whine. Battery voltage uses median-of-5 ADC bursts anchored to resting voltage when idle and slow load-compensated drift while driving; low battery inhibits drive after 3 s continuous fault.
> * In manual mode the app repeats control every 250 ms. STOP cuts motor drive on the next 20 ms tick without stopping manual music. Leaving Autopilot also stops audio. Disconnect or 800 ms of silence ramps down at 250 points/s unless `keepRunning` or `autopilot` is enabled in Settings. No active braking.
> * Telemetry is **8 bytes** (backward-compatible with 6-byte decoders): `statusFlags` bits 2–6 mean battery inhibit, awaiting neutral, autopilot active, jukebox active, and keep-running active; byte 6 reports the live `song` clip ID (`0` or `4..11`). Clip IDs `1–3` are whistle, bell, chug; `4–7` are synthesized Christmas songs; `8–11` are full-length streaming MP3 songs (`minimp3.h`). Audio command `5` advances to the next track.
> * User preferences (volume, profile, settings, Wake Lock) persist in browser `localStorage`; throttle is excluded from saved preferences. Use under supervision.

## 1. Project Overview
Upgrade a 3V battery-powered toy train with a **Seeed Studio XIAO ESP32-S3**, a **DRV8833** dual H-bridge driver, and a **1200mAh 1S LiPo** battery. Control the train over **Bluetooth Low Energy (BLE)** from a **Vite + TypeScript + Svelte + Skeleton UI** web app hosted on **Cloudflare Pages** (targeting Android Chrome, Desktop Chrome/Edge, and iPadOS via the **Bluefy** WebBLE browser). The web app includes a **Three.js 3D Digital Twin** synchronized to live train telemetry.

---

## 2. Hardware & Pinout

### Components
* **MCU:** Seeed Studio XIAO ESP32-S3 (8MB Flash, 8MB PSRAM, built-in 1S LiPo charger via USB-C)
* **Motor & Audio Driver:** ArduStore DRV8833 module. Confirm the package and current limits before connecting the motor.
* **Power:** 1S LiPo 3.7V nominal (3.3V empty – 4.2V full), 1200mAh protected Japcell 103040, via JST-PH 2.0mm and mechanical ON/OFF switch
* **Battery Sense:** 1:1 resistor voltage divider (`100kΩ` + `100kΩ`) from Switched `VBAT+` to `GND`
* **Actuators:**
  * Channel A (`AO1`/`AO2`): Brushed 3V DC motor (retain existing EMI capacitor across terminals)
  * Channel B (`BO1`/`BO2`): 8 Ω 0.25 W speaker with 25 Ω in series on BO1, rated for 1 W total
  * Headlight is virtual. D9 remains unused.

### XIAO ESP32-S3 Pin Mapping
| XIAO Pin | ESP32-S3 GPIO | Connected To | Function |
| :--- | :--- | :--- | :--- |
| `D0` | `GPIO1` | Voltage Divider Midpoint | ADC1 Battery Voltage Sense (`VBAT / 2`) |
| `D1` | `GPIO2` | DRV8833 `AIN1` | Motor PWM Forward |
| `D8` | `GPIO7` | DRV8833 `AIN2` | Motor PWM Reverse |
| `D3` | `GPIO4` | DRV8833 `STBY` | Active-HIGH Driver Enable (LOW = sleep) |
| `D4` | `GPIO5` | DRV8833 `BIN1` | Audio Class-D PWM (`+` phase) |
| `D5` | `GPIO6` | DRV8833 `BIN2` | Audio Class-D PWM (`-` phase) |
| `D9` | `GPIO8` | Reserved for a future LED | Unconfigured. Lamp control is virtual only |

---

## 3. Firmware Architecture (`/firmware`)

### Stack
* **Framework:** ESP-IDF (C++17 / FreeRTOS)
* **BLE Stack:** NimBLE
* **Storage:** LittleFS partition in 8MB Flash for storing mono `16kHz` 8-bit or 16-bit PCM `.wav` clips and 32 kbps mono 16 kHz MP3s

### Core & Task Allocation
* **Core 0 — Real-Time Audio Engine (`audio_task`, 24 KB stack, high priority):**
  * Streams active WAV clips (chug + 2 one-shot SFX) and full-length 32 kbps mono 16 kHz MP3 songs (`minimp3.h`, ~13 KB fixed static RAM) from LittleFS into a 4-voice software mixer with Jukebox auto-advance.
  * Applies master software volume (`0–100%`; `255` preserves current volume for firmware-triggered SFX).
  * Outputs complementary **10-bit `78.125 kHz`** LEDC PWM (exact integer divider `1`) updated by a **16,000 Hz hardware GPTimer ISR** to `BIN1` / `BIN2`.
  * When all audio channels are silent, sets `BIN1` & `BIN2` LOW to prevent idle hiss.
* **Core 1 — Control, Physics & BLE (`control_task` at 50Hz + NimBLE host):**
  * **Physics Loop (20ms tick):** Smoothly interpolates `currentSpeed` (`-100.0` to `+100.0`) toward `targetSpeed` (or native ESP32-S3 **Autopilot** in `autopilot.h`) using the selected manual profile. Autopilot uses acceleration 28, deceleration 45 and curve 2.
  * **Motor PWM:** 100 Hz LEDC on `AIN1`/`AIN2` mapping `1–100%` throttle to `166..800/1024` duty (`0` at stop).
  * **Onboard Status LED (`GPIO21`, active-low):** Off in battery light-sleep; 50 ms blip about every 2 s when OFF on PC USB (stays awake for flashing); double-blink while advertising BLE; solid ON when connected; fast blink on battery fault.
  * **Driver Sleep (`STBY`) & Idle Auto-Sleep:** Drives `GPIO4` HIGH whenever `|currentSpeed| > 0` OR any audio channel is active; pulls LOW after 500 ms idle. After 15 minutes disconnected, stopped and silent with Autopilot off, the train enters deep sleep with a 250 ms wake timer. A retained flag keeps BLE off in the polling loop until the switch reads OFF and then ON.
  * **Dead-Man Switch / Keep-Running:** On BLE disconnect, ramps to `0` unless `keepRunning` or `autopilot` is enabled in Settings.
  * **Telemetry:** Broadcasts 8-byte BLE Notifications at `5Hz` while moving (or `1Hz` when idle).

---

## 4. BLE GATT Protocol Specification

* **Device Name:** `XmasTrain`
* **Custom Service UUID:** `4fafc201-1fb5-459e-8fcc-c5c9c331914b`
* **Byte Order:** Little-Endian for all multi-byte integers.

### Characteristics

| Name | UUID | Properties | Payload Format |
| :--- | :--- | :--- | :--- |
| **Control** | `beb5483e-36e1-4688-b7f5-ea07361b26a8` | `Write`, `Write No Resp` | **2 bytes:** `[int8 targetSpeed (-100..100), uint8 flags]`<br>`flags` bit 0: `headlightOn (0/1)`, bit 1: `emergencyStop (0/1)`. Railway 2.0 also accepts `[0,4]` for Coast |
| **Profile** | `1c95d5e3-d8f7-413a-bf3d-7a2e5d7be87e` | `Read`, `Write` | **4 bytes:** `[uint8 accelRate (1..100), uint8 decelRate (1..100), uint8 curveType (0=Linear, 1=EaseInOut, 2=HeavySteam), uint8 maxSpeedCap (20..100)]` |
| **Audio** | `d8de624e-140f-4a22-8594-e2216b84a5f2` | `Write` | **3 bytes:** `[uint8 command, uint8 clipId, uint8 volume (0..100)]`<br>`command`: `0=SetVolume`, `1=PlayOneShot`, `2=StartLoop`, `3=StopLoop`, `4=StopAll`, `5=NextTrack` |
| **Telemetry** | `a8985fda-51aa-4f19-a777-71cf52abba1e` | `Read`, `Notify` | **8 bytes:** `[int8 currentSpeed (-100..100), uint8 batteryPct (0..100), uint16 batteryMv, uint8 headlightState (0..255), uint8 statusFlags, uint8 activeSongId, uint8 reserved]`<br>`statusFlags`: bit 0 `isAudioPlaying`, bit 1 `stbyActive`, bit 2 `batteryFault`, bit 3 `awaitingNeutral`, bit 4 `autopilot`, bit 5 `jukebox`, bit 6 `keepRunning` |
| **Settings** | `e9b2a104-6c3f-4d8a-9b12-3f7e5c8a1d40` | `Read`, `Write` | **4 bytes:** `[uint8 flags, uint8 autopilotSpeed (20..80), uint8 reserved0, uint8 reserved1]`<br>`flags`: bit 0 `keepRunning`, bit 1 `autoChug`, bit 2 `departArrival`, bit 3 `jukebox`, bit 4 `autopilot` |

---

### Railway 2.0 extensions

The optional characteristic UUIDs use `e9b2a1XX-6c3f-4d8a-9b12-3f7e5c8a1d40`. Replace XX with the hex suffix below. All multibyte values are little-endian. Existing telemetry stays at eight bytes. Settings writes with bit 7 set preserve the current Autopilot bit during ordinary preference changes.

| XX | Access | Payload |
|---|---|---|
| 06 | Read | 20 bytes. Protocol version 1 and phase as bytes, then seven uint16 values for phase seconds, remaining journey seconds, song elapsed seconds, free heap KiB, reset reason, underruns and clipped samples. Final uint32 is uptime in seconds. Counters saturate at 65535 on the wire. |
| 07 | Read/write | 10 bytes. Mode (0 once, 1 list, 2 single), count and eight zero-padded song IDs. A valid write starts the queue. The train rejects duplicates, missing tracks and counts outside 1–8. |
| 08 | Read | Eight uint16 durations for tracks 4–11. Zero means absent. The onboard catalog is built at mount from canonical 16-bit WAV and 32 kbps constant-rate MP3 file sizes. Times are approximate. |
| 09 | Read/write | Four bytes. Route (0 Classic, 1 Gentle, 2 Scenic, 3 Express, 4 Christmas show), minutes (0 unlimited, 15, 30 or 60), station seconds (0 random or 5–60), reversal (0 or 1). Sampled at journey start. |
| 0a | Read | Firmware label in UTF-8. |

Phase values are 0 idle, 1 departing, 2 cruising, 3 stopping and 4 at station. The countdown covers the current timed phase. It cannot predict physical position. The client polls status about once a second between control writes. Playlists are saved in the browser. The active queue and route settings live in train RAM.

## 5. Controller and operating modes

The Vite, TypeScript and Svelte controller runs on Cloudflare Pages. The Three.js locomotive follows reported drive and virtual lamp state. Snow and whistle steam are visual effects. The train has no wheel encoder or station sensor.

- **Manual drive.** Heavy Steam, Express and Instant presets set acceleration, deceleration, curve and speed cap. The throttle spans the selected cap in either direction. The client spaces ordinary changes by at least 50 ms. STOP clears queued writes and takes priority after any in-flight write.
- **Autopilot.** The train whistles, starts a playlist if music is idle and waits 900 ms. Classic runs two or three forward legs of 25–45 seconds, varying speed and occasionally sounding the whistle or bell. It rings on approach, slows to zero, waits 6–10 seconds and repeats. The UI offers 25–70% cruise. The train caps the target every tick. Optional reversal changes direction after stopping and dwelling at a station. A timer expiry targets zero and exits Autopilot.
- **Connection.** Autopilot and Keep Running can each continue without the browser. The client treats telemetry older than 2.6 seconds as lost. The client tries a previously selected device up to three times after unexpected loss. Reconnect observes active motion without copying reported drive into the target. Preferences persist locally, excluding throttle and Autopilot.
- **Soundboard.** Whistle and bell are one-shot effects. Auto-Chug and manual departure/arrival sounds are settings. Music supports individual playback, repeat, Jukebox, Next and Stop with a single master volume. The jukebox skips missing files and waits about 1.5 seconds between songs. Leaving Autopilot queues StopAll, including when STOP cancels it.

## 6. Voltage reporting

`firmware/main/battery.cpp` takes the median of five scaled readings and returns zero on ADC failure. The control loop samples every 100 ms. After about one second without drive or playback, it updates the resting anchor with a smoothing factor of 0.10. Under load it adds 90 mV for motor duty and 30 mV for audio, caps that input at the resting anchor and smooths with a factor of 0.004. Telemetry reports the filtered value and a percentage interpolated from the firmware curve.

`motor_ctrl.cpp` treats three consecutive readings below 1500 mV as switch OFF. The fault condition is filtered voltage below 3300 mV, positive raw voltage below 2950 mV or raw voltage above 4350 mV for 30 consecutive samples. While faulted the filtered threshold rises to 3450 mV. These are implementation details, separate from the pack specifications in the [wiring guide](docs/WIRING.md#electrical-limits-and-evidence).

Battery history covers the current connection. The cab only displays a rough time range with comparable rests spanning at least ten minutes, a decline of at least six percentage points and consistent slopes. It hides the estimate under load. A sustained idle reading at or below 15% for 30 seconds raises a notice, cleared above 22%. No automatic speed reduction is applied.

## 7. Source map

| Area | Files |
|---|---|
| Boot, drive and sensing | `firmware/main/main.cpp`, `motor_ctrl.cpp`, `motion.h`, `autopilot.h`, `battery.cpp` |
| BLE and shared state | `firmware/main/ble_server.cpp`, `train.h`, `web/src/lib/ble/{protocol,trainClient}.ts` |
| Audio | `firmware/main/audio_eng.cpp`, `firmware/data/`, `firmware/generate.mjs`, `firmware/import-audio.mjs` |
| Controller | `web/src/lib/components/{ControllerPanel,TrainCanvas}.svelte`, `web/src/style.css` |
| Diagnostics and tests | `diagnostic/`, `diagnostic/live/`, `diagnostic/tests/`, `firmware/tests/`, `web/tests/` |
