# Handoff

**2026-12-13 · Railway 2.0 local test build.** Application and LittleFS built with ESP-IDF 5.2.1, including four local MP3s and seven WAVs. Production flasher verification passed without opening a device. Native motion, supply, queue, fade and diagnostic tests passed, as did the simulated Python console, web unit tests, Svelte checks, production build and Chrome simulations including offline reload. [Acceptance checklist](docs/PLAN.md) and [local launch instructions](README.md#testing-railway-20-locally).

No hardware was flashed and no website was published during this release build. Physical BLE timing, voltage sag, audio noise, reverse travel, idle wake and device-specific PWA behavior remain unverified. No dedicated battery test is planned. Earlier records below describe older builds.

## Build history

The [three-page PDF](docs/bench-sheet.pdf) covers the original wires, complete circuit and direct installation checklist. Sources are docs/mod.svg, docs/complete.svg and docs/install.svg. The pin table is a mirrored solder-side reference. The builder can separate the motor lug from shared negative. The driver supply filtering is assumed onboard and remains unverified. See [docs/PLAN.md](docs/PLAN.md) for the planned next wave of firmware and web features.

**2026-12-13 · Audio hardware-ISR upgrade, full-length MP3s, decoupled STOP & polish (`64ec364`).** Resolved `minimp3` stack overflow by raising `audioTask` stack to 24 KB; upgraded audio PWM to **10-bit `78.125 kHz`** (exact integer divider `1`) driven by a **16,000 Hz hardware GPTimer ISR**; restored 16-bit WAVs with fuller sustain/compression + 32 kbps mono full-length MP3s (`5.40 MB / 5.94 MB`). Confirmed remaining volume-independent audio floor is analog DRV8833/shared-rail noise. Refined idle-anchored battery estimator, decoupled motor STOP from music, stopped music when disabling Autopilot, added live `♫ Now Playing` + `⏭ Next` track (8-byte Telemetry), Autopilot cruise speed slider, one-tap Reconnect banner, and an interactive arrow-key CLI in `firmware/flash_production.py`.

**2026-12-13 · Implemented Phases 1–4 of the original roadmap.** Firmware now includes the BLE `Settings` characteristic, load-compensated battery gauge (`+220 mV` motor / `+40 mV` audio IR estimate), keep-running-on-disconnect mode, 15-min unattended idle sleep, Auto-Chug, departure whistle & arrival bell, streaming `minimp3.h` MP3 playback (~13 KB static RAM) for full-length songs + 8-bit WAV SFX/songs, Jukebox auto-advance, and native ESP32-S3 Autopilot (`autopilot.h`). Web cab adds Settings drawer, Screen Wake Lock, `localStorage` prefs (never throttle), quick speed buttons + keyboard shortcuts, mobile-safe 2-column Soundboard, Autopilot button, and 3D falling snow + whistle steam bursts.

**2026-12-13 · Fixed silent WAV playback and switched motor to 100 Hz / 800/1024 peak duty.** `Voice::open()` in `firmware/main/audio_eng.cpp` checked `h[4] != 0x10001` instead of `h[4] != 16 || h[5] != 0x10001`, silently rejecting every WAV file. Motor PWM in `firmware/main/motor_ctrl.cpp` is now 100 Hz (10× longer ON pulses to reduce whine and overcome gearbox stiction) and `duty()` in `firmware/main/motion.h` peaks at 800/1024 (~78%). The web controller is deployed at https://xmas-train-upgrade.pages.dev/ and follows `main`.

**2026-12-13 · Fixed the wake cleanup panic.** The builder's second wake produced reset=panic. In build 6a3a79c, address 0x42006344 mapped to console.cpp line 134 after STBY was lowered. ESP-IDF 5.2.1 rejected ledc_set_duty_and_update because the fade service was absent. The diagnostic and driving firmware now use separate set and update calls with one writer per channel. Both built successfully. Only the diagnostic was flashed. The lamp remains disconnected.

## Completed locally

- The corrected diagnostic clears all four PWM channels at startup with STBY low using the same routine as test cleanup. Flash verification passed. The board reached WAIT_RUN and returned 91 reports over nine seconds with STBY low and one boot ID. Native session and Python console tests passed. The builder then completed a live wake on adbae2b without a restart.

- Built and verified the [interactive USB image](diagnostic/live/README.md) with ESP-IDF 5.2.1. The heartbeat is now the sole link check. OFF is required once per boot. Native recovery and Python console tests passed. A 48-second OFF check on COM3 collected 487 reports with STBY low, one boot ID and successful recovery from a deliberate 0.8 s heartbeat pause. No output commands were sent during verification.

- Built the separate [no-motion diagnostic](diagnostic/README.md) with ESP-IDF 5.2.1. Native reading tests and image integrity checks passed. The partition table matches the normal app. No device was flashed by the agent.

- ESP-IDF 5.2.1 built the single-switch application and LittleFS image. Native tests include switch debounce and pack detection thresholds.
- Native Visual Studio tests passed for drive limits, reversal, emergency stop, neutral interlock and command expiry.
- Svelte diagnostics, production build and three protocol tests passed. Vite reports a large lazy-loaded Three.js chunk.
- Chrome with a simulated BLE peripheral passed desktop rendering, mobile overflow, packet, telemetry and disconnect checks. The screenshot in docs is an offline browser capture.

## Last recorded hardware handoff

Production firmware (`64ec364`) is flashed and verified on real hardware with Cloudflare Pages live at `https://xmas-train-upgrade.pages.dev/`. Motor (`100 Hz`, `160..800/1024`), full-length streaming MP3s, 10-bit GPTimer audio, Autopilot, decoupled STOP, and orange `GPIO21` LED status patterns all work. Remaining physical checks before closing the shell: brief loaded track trial, thermal touch-check on the DRV8833 / motor / 25 Ω speaker resistor, and iPadOS Bluefy test if used.

The first instrumented beep showed 0000. In ESP-IDF 5.2.1, gpio_set_direction after LEDC setup routed all four outputs back to plain GPIO. The flashed diagnostic now enables just the input buffers. The speaker works. Keep the per-channel readback check for future diagnostics. Production uses its own pin setup. Motor current remains unmeasured.

| Test | LED group | VM | D0 | STBY | Notes |
|---|---|---|---|---|---|
| USB only, OFF | 1 reported by program | 1 mV inferred | 0 mV (0–9 mV) | digital low | All five control inputs low. Driver meter readings pending. |
| Battery only, OFF | 1 | — | — | — | Expected low D0 pattern |
| Battery only, RUN | 2 | — | — | — | Plausible D0 and low control inputs. No direct voltage measurements reported. |
| Back to OFF | 1 | — | — | — | Builder counted two groups of 3 before settling. The passive firmware only emits 1, 2 or 4. Transition not identified. |
| USB + battery, OFF | interactive | 3–8 mV inferred | 1–4 mV | 0 | Three console status responses in WAIT_RUN, with the last query after 5.5 seconds |
| USB + battery, RUN | READY | 3893–3903 mV inferred | 1946–1951 mV | 0 | Builder console log. No direct driver voltage measurement reported. |
| USB + battery, wake | COOLDOWN → READY | 3933 mV start, 3904 mV sampled minimum | 1966 mV start | 1 → 0 | 3001 ms from START to OUTPUTS OFF. Same boot ID throughout. Physical motion and sound observations pending. |
| USB + battery, tone ×3 | COOLDOWN → READY | 3914, 3915, 3920 mV sampled minima | 1968, 1957, 1969 mV at start | 1 → 0 each time | Builder heard nothing. All three commands lasted 251 ms with the same boot ID. No speaker voltage measurement yet. |
| USB + battery, forward | COOLDOWN → READY | 3944 mV start, 3920 mV sampled minimum | 1972 mV start | 1 → 0 | No response reported during the 161 ms test at 25% duty. No reboot. |
| Corrected beep | READY | 3935 mV minimum | 1967 mV start | 1 → 0 | 00PP, audible beep confirmed |
| Corrected forward | READY | 3896 mV minimum | 1979 mV start | 1 → 0 | P000 at 25%, no visible movement reported |
| Corrected kick | READY | 3878 mV minimum | 1978 mV start | 1 → 0 | P000 at 45% for 120 ms, no wheel movement reported |
| Corrected reverse | READY | 3910 mV minimum | 1971 mV start | 1 → 0 | 0P00 at 25% for 160 ms at 20 kHz, no movement |

## Motor frequency

The USB comparison diagnostic defaults to 1 kHz. At 460/1024 duty with wheels raised, the 1 kHz test started the wheels for 300 ms and a separate five-second run completed smoothly (minimum estimated VM 3926 mV). A comparison followed with the same duty and 300 ms requested per start. All five XIAO readings showed P000.

| Frequency | Minimum estimated VM | Builder observation |
|---|---|---|
| 1 kHz | 3942 mV | Wheels turned again |
| 2 kHz | 3957 mV | Sound only |
| 4 kHz | 3875 mV | Sound only |
| 8 kHz | 3923 mV | Sound only |
| 20 kHz | 2181 mV | Inconclusive. Voltage cutoff about 5 ms after START. Switch timing unknown |

Production now uses 100 Hz with an 800/1024 (~78%) peak duty limit and the fixed WAV header validation. Next verify speaker playback, forward/reverse startup at low throttle, current and temperature before loaded trials. These results establish unloaded starting behavior only. USB was connected and voltage readings cannot establish efficiency.

| Installation milestone | Evidence still needed |
|---|---|
| Power | JST polarity, VM and D0 in both switch positions, VM decay, BLE wake time, charge LED and standby current |
| Driver | Actual chip marking, STBY polarity, measured motor resistance, startup and loaded current, thermals |
| Original bulb | Deferred. Leave D9 unused and loose conductors individually insulated. |
| Sound | With 25 Ω in series on BO1, verify complementary 78.125 kHz outputs and idle low, listen for dropouts under BLE load, check resistor and speaker temperature |
| Control | Test real phone pairing, STOP, disconnect, hidden tab, simulated low battery in software, reconnect and reversal |
| Finish | Check Chrome/Edge, Android and Bluefy separately. Photograph routing, secure and insulate the assembly, check battery clearance and retest after closing the shell. |

## Historical design notes

These earlier proposals include superseded duty and lamp plans. Production uses a peak of 800/1024 and leaves D9 unused.

- For ideal unipolar rectangular pulses Vrms = Vpack × sqrt(duty). The proposed linear factor limits average voltage. Use a fixed ceiling below (3/4.2)² even with ADC error. Scope the actual inductive load and check stall current and heat before floor trials.
- Reserve D2 (strapping) and D6 (UART TX). Use D8 for reverse and D9 for lamp on new wiring.
- Keep the pack connected to BAT for charging in OFF. Reuse the stock single positive switch. The D0 divider doubles as switch detection. D10 stays unused. Standby polls at roughly half-second intervals, so measure residual drain before long-term use.
- Verify nSLEEP polarity, pull resistors and module ratings. Do not assume a generic STBY label or a 1.5 A continuous rating. Allow wake time before output.
- Disable motion on invalid or depleted battery readings. Add a control heartbeat for frozen tabs. STOP removes drive immediately. Disconnect uses a bounded ramp. Require neutral before restart.
- Use one PWM signal routed to opposite polarities for audio to avoid unsynchronised updates. Validate bridge and speaker heating. Keep both inputs low when idle.
- Advertise the service in the primary packet and the name in scan response to fit legacy BLE. Speed telemetry is commanded drive after ramping, without an encoder.
