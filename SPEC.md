# Project Specification: Smart Christmas Train (ESP32-S3 + Svelte 3D Controller)

> **Revision 3 — implementation amendments take precedence over the original brief below.**
> Install the final wiring directly in the open train. Check each stage before connecting the next load. Use the [installation checklist](docs/install.svg).
> Use [the wiring guide](docs/WIRING.md) for assembly and [STATUS](STATUS.md) for validation.
>
> * USB-C charging in OFF is required. The protected Japcell pack stays wired to BAT pads upstream of the original positive switch. The switch feeds VM and the D0 divider. OFF selects periodic light sleep before BLE startup. D10 is unused. Charge status uses the onboard red LED.
>
> * Reverse moves to D8/GPIO7. D9/GPIO8 is an optional low-current LED output only. Leave the stock bulb feed insulated until rated. D3 controls active-high enable (nSLEEP). Use 25 Ω in series with the speaker, rated for 1 W total.
> * Motor PWM runs at **100 Hz** (`160..800/1024` for `1–100%` throttle, `0` when stopped) to clear gearbox stiction without 1 kHz whine. Battery voltage uses median-of-5 ADC bursts anchored to resting voltage when idle and slow load-compensated drift while driving; low battery inhibits drive after 3 s continuous fault.
> * App repeats control every 250 ms. STOP cuts motor drive on the next 20 ms tick without stopping music. Disconnect or 800 ms of silence ramps down at 250 points/s unless `keepRunning` or `autopilot` is enabled in Settings. No active braking.
> * Telemetry is **8 bytes** (backward-compatible with 6-byte decoders): `statusFlags` bits 2–6 mean battery inhibit, awaiting neutral, autopilot active, jukebox active, and keep-running active; byte 6 reports the live `song` clip ID (`0` or `4..11`). Clip IDs `1–3` are whistle, bell, chug; `4–7` are synthesized Christmas songs; `8–11` are full-length streaming MP3 songs (`minimp3.h`). Audio command `5` advances to the next track.
> * User preferences (volume, profile, settings, Wake Lock) persist in browser `localStorage`; throttle is never stored or restored. Use under supervision.

## 1. Project Overview
Upgrade a 3V battery-powered toy train with a **Seeed Studio XIAO ESP32-S3**, a **DRV8833** dual H-bridge driver, and a **1200mAh 1S LiPo** battery. Control the train over **Bluetooth Low Energy (BLE)** from a **Vite + TypeScript + Svelte + Skeleton UI** web app hosted on **Cloudflare Pages** (compatible with Android Chrome, Desktop Chrome/Edge, and iPadOS via the **Bluefy** WebBLE browser). The web app includes a **Three.js 3D Digital Twin** synchronized to live train telemetry.

---

## 2. Hardware & Pinout

### Components
* **MCU:** Seeed Studio XIAO ESP32-S3 (8MB Flash, 8MB PSRAM, built-in 1S LiPo charger via USB-C)
* **Motor & Audio Driver:** ArduStore DRV8833 module. Confirm the package and current limits before connecting the motor.
* **Power:** 1S LiPo 3.7V nominal (3.3V empty – 4.2V full), 1200mAh, via JST-PH 2.0mm and mechanical ON/OFF switch
* **Battery Sense:** 1:1 resistor voltage divider (`100kΩ` + `100kΩ`) from Switched `VBAT+` to `GND`
* **Actuators:**
  * Channel A (`AO1`/`AO2`): Brushed 3V DC motor (retain existing EMI capacitor across terminals)
  * Channel B (`BO1`/`BO2`): 8 Ω 0.25 W speaker with 25 Ω in series on BO1, rated for 1 W total
  * Optional Headlight: LED with 330 Ω resistor on D9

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
* **Storage:** LittleFS partition in 8MB Flash for storing mono `16kHz` 8-bit or 16-bit PCM `.wav` audio clips

### Core & Task Allocation
* **Core 0 — Real-Time Audio Engine (`audio_task`, 24 KB stack, high priority):**
  * Streams active WAV clips (chug + 2 one-shot SFX) and full-length 32 kbps mono 16 kHz MP3 songs (`minimp3.h`, ~13 KB fixed static RAM) from LittleFS into a 4-voice software mixer with Jukebox auto-advance.
  * Applies master software volume (`0–100%`; `255` preserves current volume for firmware-triggered SFX).
  * Outputs complementary **10-bit `78.125 kHz`** LEDC PWM (exact integer divider `1`) updated by a **16,000 Hz hardware GPTimer ISR** to `BIN1` / `BIN2`.
  * When all audio channels are silent, sets `BIN1` & `BIN2` LOW to prevent idle hiss.
* **Core 1 — Control, Physics & BLE (`control_task` at 50Hz + NimBLE host):**
  * **Physics Loop (20ms tick):** Smoothly interpolates `currentSpeed` (`-100.0` to `+100.0`) toward `targetSpeed` (or native ESP32-S3 **Autopilot** in `autopilot.h`) using the active acceleration profile (`accelRate`, `decelRate`, `curveType`).
  * **Motor PWM:** 100 Hz LEDC on `AIN1`/`AIN2` mapping `1–100%` throttle to `160..800/1024` duty (`0` at stop).
  * **Onboard Status LED (`GPIO21`, active-low):** Off in battery light-sleep; 2 s blip when OFF on PC USB (stays awake for flashing); double-blink while advertising BLE; solid ON when connected; fast blink on battery fault.
  * **Driver Sleep (`STBY`) & Idle Auto-Sleep:** Drives `GPIO4` HIGH whenever `|currentSpeed| > 0` OR any audio channel is active; pulls LOW after 500 ms idle. Enters standby deep sleep after 15 min unattended idle without BLE.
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
| **Control** | `beb5483e-36e1-4688-b7f5-ea07361b26a8` | `Write`, `Write No Resp` | **2 bytes:** `[int8 targetSpeed (-100..100), uint8 flags]`<br>`flags` bit 0: `headlightOn (0/1)`, bit 1: `emergencyStop (0/1)` |
| **Profile** | `1c95d5e3-d8f7-413a-bf3d-7a2e5d7be87e` | `Read`, `Write` | **4 bytes:** `[uint8 accelRate (1..100), uint8 decelRate (1..100), uint8 curveType (0=Linear, 1=EaseInOut, 2=HeavySteam), uint8 maxSpeedCap (20..100)]` |
| **Audio** | `d8de624e-140f-4a22-8594-e2216b84a5f2` | `Write` | **3 bytes:** `[uint8 command, uint8 clipId, uint8 volume (0..100)]`<br>`command`: `0=SetVolume`, `1=PlayOneShot`, `2=StartLoop`, `3=StopLoop`, `4=StopAll`, `5=NextTrack` |
| **Telemetry** | `a8985fda-51aa-4f19-a777-71cf52abba1e` | `Read`, `Notify` | **8 bytes:** `[int8 currentSpeed (-100..100), uint8 batteryPct (0..100), uint16 batteryMv, uint8 headlightState (0..255), uint8 statusFlags, uint8 activeSongId, uint8 reserved]`<br>`statusFlags`: bit 0 `isAudioPlaying`, bit 1 `stbyActive`, bit 2 `batteryFault`, bit 3 `awaitingNeutral`, bit 4 `autopilot`, bit 5 `jukebox`, bit 6 `keepRunning` |
| **Settings** | `e9b2a104-6c3f-4d8a-9b12-3f7e5c8a1d40` | `Read`, `Write` | **4 bytes:** `[uint8 flags, uint8 autopilotSpeed (20..80), uint8 reserved0, uint8 reserved1]`<br>`flags`: bit 0 `keepRunning`, bit 1 `autoChug`, bit 2 `departArrival`, bit 3 `jukebox`, bit 4 `autopilot` |

---

## 5. Frontend Architecture (`/web`)

### Stack
* **Build / Lang:** Vite + TypeScript
* **UI:** Svelte + Skeleton UI (Tailwind CSS)
* **3D Engine:** Three.js (or Threlte)
* **Hosting:** Cloudflare Pages (HTTPS required for Web Bluetooth)

### Core Modules
1. **`src/lib/ble/trainClient.ts`:**
   * Wraps `navigator.bluetooth.requestDevice()` filtering by the custom Service UUID.
   * Exposes reactive Svelte stores (`connectionState`, `telemetry`, `profile`, `volume`).
   * Throttles throttle-slider writes to max `20Hz` (every 50ms) to avoid saturating the BLE queue, while always sending the final value on release.
2. **`src/lib/components/TrainCanvas.svelte` (3D Digital Twin):**
   * Stylized, low-poly procedural Three.js Christmas steam locomotive (no heavy external assets).
   * Driven strictly by **live BLE `telemetry`**, not local slider state:
     * Wheel rotation speed & direction bound to `telemetry.currentSpeed`.
     * Dynamic spotlight / emissive material on front lamp bound to `telemetry.headlightState`.
     * Particle emitter for steam puffs scaled by speed and acceleration.
3. **`src/lib/components/ControllerPanel.svelte`:**
   * Touch-friendly vertical/horizontal throttle slider (`-100` to `+100`) with a dedicated **STOP** button.
   * Acceleration profile selector (presets: *Heavy Steam*, *Express*, *Instant* + custom sliders).
   * Soundboard buttons (Whistle, Bell, Chug Toggle, Christmas Jingle) + Master Volume slider.
   * Top status bar: BLE Connect/Disconnect button, Battery % badge with voltage tooltip (`mV`), and Headlight toggle.

---

## 6. Monorepo Folder Structure

```text
xmas-train/
├── SPEC.md
├── firmware/                  # ESP-IDF C++ project
│   ├── CMakeLists.txt
│   ├── partitions.csv         # Custom partition table with LittleFS audio partition
│   ├── data/                  # .wav audio files flashed to LittleFS
│   └── main/
│       ├── main.cpp
│       ├── pinout.h
│       ├── ble_server.cpp/.h  # NimBLE GATT service & characteristics
│       ├── motor_ctrl.cpp/.h  # 50Hz physics loop, 3V cap, DRV8833 LEDC
│       ├── audio_eng.cpp/.h   # Core 0 LittleFS mixer & Class-D PWM
│       └── battery.cpp/.h     # ADC1 voltage divider & LiPo % curve
└── web/                       # Vite + Svelte + TypeScript + Skeleton UI
    ├── package.json
    └── src/
        ├── lib/
        │   ├── ble/           # WebBLE client & binary protocol encoder/decoder
        │   ├── stores/        # Reactive train state
        │   └── components/    # TrainCanvas (Three.js), Throttle, Soundboard, Profiles
        └── routes/
