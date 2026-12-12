# Handoff

The [two-page PDF](docs/bench-sheet.pdf) now shows continuous wires with both boards component-side up. Its sources are docs/power.svg and docs/signals.svg. The pin table is a mirrored solder-side reference. The builder has resistors and the existing motor capacitor. Driver supply filtering is assumed onboard and remains unverified. Check D0 against a meter before loaded tests.

**2026-12-12 · Ready for bench validation.** The original brief is preserved in d4ca6e3. Read [README](README.md) for reproduction and [WIRING](docs/WIRING.md) for the purchased parts. No firmware has been flashed and no hardware has been tested. Cloudflare deployment is intentionally deferred.

## Completed locally

- ESP-IDF 5.2.1 compiled the ESP32-S3 application and LittleFS image including the D10 wake circuit.
- Native Visual Studio tests passed for drive limits, reversal, emergency stop, neutral interlock and command expiry.
- Svelte diagnostics, production build and three protocol tests passed. Vite reports a large lazy-loaded Three.js chunk.
- Chrome with a simulated BLE peripheral passed desktop rendering, mobile overflow, packet, telemetry and disconnect checks. The screenshot in docs is an offline browser capture.

## Next session

Start with the unpowered switch and JST checks. No connections were soldered as of the handoff. **D10 must be high to run**. Use the bare-board jumper procedure in the README first. Update this log with the date, board markings, test conditions and readings after each step.

| Bench milestone | Evidence still needed |
|---|---|
| Power | JST polarity, VM, D0, D10 in both switch positions, charge LED and sleep current |
| Driver | Actual chip marking, STBY polarity, measured motor resistance, startup and loaded current, thermals |
| Sound | Verify complementary 62.5 kHz outputs and idle low, listen for dropouts under BLE load, check resistor and speaker temperature |
| Control | Test real phone pairing, STOP, disconnect, hidden tab, low battery with bench supply, reconnect and reversal |
| Finish | Check Chrome/Edge, Android and Bluefy separately, transfer to stripboard, repeat the electrical tests |

## Engineering decisions

- For ideal unipolar rectangular pulses Vrms = Vpack × sqrt(duty). The proposed linear factor limits average voltage. Use a fixed ceiling below (3/4.2)² even with ADC error. Scope the actual inductive load and check stall current and heat before floor trials.
- Reserve D2 (strapping) and D6 (UART TX). Use D8 for reverse and D9 for lamp on new wiring.
- Keep the pack connected to BAT for charging in OFF. DPST disconnects VM and requests deep sleep on D10. Use the XIAO red charge indicator through a light pipe.
- Verify nSLEEP polarity, pull resistors and module ratings. Do not assume a generic STBY label or a 1.5 A continuous rating. Allow wake time before output.
- Disable motion on invalid or depleted battery readings. Add a control heartbeat for frozen tabs. STOP removes drive immediately. Disconnect uses a bounded ramp. Require neutral before restart.
- Use one PWM signal routed to opposite polarities for audio to avoid unsynchronised updates. Validate bridge and speaker heating. Keep both inputs low when idle.
- Advertise the service in the primary packet and the name in scan response to fit legacy BLE. Speed telemetry is commanded drive after ramping, without an encoder.
