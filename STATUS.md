# Handoff

The [three-page PDF](docs/bench-sheet.pdf) covers the original wires, complete circuit and direct installation checklist. Sources are docs/mod.svg, docs/complete.svg and docs/install.svg. The pin table is a mirrored solder-side reference. The builder can separate the motor lug from shared negative. The driver supply filtering is assumed onboard and remains unverified.

**2026-12-13 · Wired diagnostic verified in OFF.** After the passive OFF → RUN → OFF test the first interactive build timed out after STOPPED. Replaced the interrupt-driven serial path with polled input and a separate console writer. Flashed the revised app only on COM3 and verified the hash. Repeated status queries succeeded beyond the old timeout. No outputs armed. The fit is very tight. Leave the lamp disconnected. Motor and audio remain untested. Cloudflare deployment remains deferred.

## Completed locally

- Built the separate [interactive USB image](diagnostic/live/README.md) with ESP-IDF 5.2.1. Image validation, partition comparison, native timing and interlock tests, launcher cancel and mock USB console tests passed. No live hardware test by the agent.

- Built the separate [no-motion diagnostic](diagnostic/README.md) with ESP-IDF 5.2.1. Native reading tests and image integrity checks passed. The partition table matches the normal app. No device was flashed by the agent.

- ESP-IDF 5.2.1 built the single-switch application and LittleFS image. Native tests include switch debounce and pack detection thresholds.
- Native Visual Studio tests passed for drive limits, reversal, emergency stop, neutral interlock and command expiry.
- Svelte diagnostics, production build and three protocol tests passed. Vite reports a large lazy-loaded Three.js chunk.
- Chrome with a simulated BLE peripheral passed desktop rendering, mobile overflow, packet, telemetry and disconnect checks. The screenshot in docs is an offline browser capture.

## Next session

Use diagnostic/TrainUSB.cmd option 2 directly with the switch OFF and both battery and USB connected. COM3 was released. Follow the [wired test guide](diagnostic/live/README.md). Wait for WAIT_RUN, switch ON and check status at READY against the meter before arming. Wake, tone and motor pulses are still pending.

| Test | LED group | VM | D0 | STBY | Notes |
|---|---|---|---|---|---|
| USB only, OFF | 1 reported by program | 1 mV inferred | 0 mV (0–9 mV) | digital low | All five control inputs low. Driver meter readings pending. |
| Battery only, OFF | 1 | — | — | — | Expected low D0 pattern |
| Battery only, RUN | 2 | — | — | — | Plausible D0 and low control inputs. No direct voltage measurements reported. |
| Back to OFF | 1 | — | — | — | Builder counted two groups of 3 before settling. The passive firmware only emits 1, 2 or 4. Transition not identified. |
| USB + battery, OFF | interactive | 3–8 mV inferred | 1–4 mV | 0 | Three console status responses in WAIT_RUN, with the last query after 5.5 seconds |

| Installation milestone | Evidence still needed |
|---|---|
| Power | JST polarity, VM and D0 in both switch positions, VM decay, BLE wake time, charge LED and standby current |
| Driver | Actual chip marking, STBY polarity, measured motor resistance, startup and loaded current, thermals |
| Original bulb | Deferred. Leave D9 unused and loose conductors individually insulated. |
| Sound | With 25 Ω in series on BO1, verify complementary 62.5 kHz outputs and idle low, listen for dropouts under BLE load, check resistor and speaker temperature |
| Control | Test real phone pairing, STOP, disconnect, hidden tab, low battery with bench supply, reconnect and reversal |
| Finish | Check Chrome/Edge, Android and Bluefy separately. Photograph routing, secure and insulate the assembly, check battery clearance and retest after closing the shell. |

## Engineering decisions

- For ideal unipolar rectangular pulses Vrms = Vpack × sqrt(duty). The proposed linear factor limits average voltage. Use a fixed ceiling below (3/4.2)² even with ADC error. Scope the actual inductive load and check stall current and heat before floor trials.
- Reserve D2 (strapping) and D6 (UART TX). Use D8 for reverse and D9 for lamp on new wiring.
- Keep the pack connected to BAT for charging in OFF. Reuse the stock single positive switch. The D0 divider doubles as switch detection. D10 stays unused. Standby polls at roughly half-second intervals, so measure residual drain before long-term use.
- Verify nSLEEP polarity, pull resistors and module ratings. Do not assume a generic STBY label or a 1.5 A continuous rating. Allow wake time before output.
- Disable motion on invalid or depleted battery readings. Add a control heartbeat for frozen tabs. STOP removes drive immediately. Disconnect uses a bounded ramp. Require neutral before restart.
- Use one PWM signal routed to opposite polarities for audio to avoid unsynchronised updates. Validate bridge and speaker heating. Keep both inputs low when idle.
- Advertise the service in the primary packet and the name in scan response to fit legacy BLE. Speed telemetry is commanded drive after ramping, without an encoder.
