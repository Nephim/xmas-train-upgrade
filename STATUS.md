# Handoff

The [three-page PDF](docs/bench-sheet.pdf) covers the original wires, complete circuit and direct installation checklist. Sources are docs/mod.svg, docs/complete.svg and docs/install.svg. The pin table is a mirrored solder-side reference. The builder can separate the motor lug from shared negative. The driver supply filtering is assumed onboard and remains unverified.

**2026-12-12 · Ready for direct installation.** The original brief is preserved in d4ca6e3. Read [README](README.md) for reproduction and [WIRING](docs/WIRING.md) for the installation order. No firmware has been flashed and no hardware has been tested. Cloudflare deployment is intentionally deferred.

## Completed locally

- ESP-IDF 5.2.1 built the single-switch application and LittleFS image. Native tests include switch debounce and pack detection thresholds.
- Native Visual Studio tests passed for drive limits, reversal, emergency stop, neutral interlock and command expiry.
- Svelte diagnostics, production build and three protocol tests passed. Vite reports a large lazy-loaded Three.js chunk.
- Chrome with a simulated BLE peripheral passed desktop rendering, mobile overflow, packet, telemetry and disconnect checks. The screenshot in docs is an offline browser capture.

## Next session

Build the permanent wiring in the open train. Start by labelling the original wires and checking shell clearance. Flash at step 4, test power, add the driver, then the speaker and finally the motor. Update this log with readings after each step.

| Installation milestone | Evidence still needed |
|---|---|
| Power | JST polarity, VM and D0 in both switch positions, VM decay, BLE wake time, charge LED and standby current |
| Driver | Actual chip marking, STBY polarity, measured motor resistance, startup and loaded current, thermals |
| Original bulb | Presumed incandescent. Keep ground, insulate feed. Determine operating voltage and current before selecting a series resistor. D9 and the app lamp feature are for an optional LED only. |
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
