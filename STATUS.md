# Handoff

The original brief is preserved in d4ca6e3. Firmware and LittleFS image built on ESP-IDF 5.2.1 for ESP32-S3. Web production build, protocol tests and simulated BLE Chrome run passed. Wiring guide in progress. No hardware tested.

## Engineering decisions

- For ideal unipolar rectangular pulses Vrms = Vpack × sqrt(duty). The proposed linear factor limits average voltage. Use a fixed ceiling below (3/4.2)² even with ADC error. Scope the actual inductive load and check stall current and heat before floor trials.
- Reserve D2 (strapping) and D6 (UART TX). Use D8 for reverse and D9 for lamp on new wiring.
- Verify nSLEEP polarity, pull resistors and module ratings. Do not assume a generic STBY label or a 1.5 A continuous rating. Allow wake time before output.
- Disable motion on invalid or depleted battery readings. Add a control heartbeat for frozen tabs. STOP removes drive immediately. Disconnect uses a bounded ramp. Require neutral before restart.
- Use one PWM signal routed to opposite polarities for audio to avoid unsynchronised updates. Validate bridge and speaker heating. Keep both inputs low when idle.
- Advertise the service in the primary packet and the name in scan response to fit legacy BLE. Speed telemetry is commanded drive after ramping, without an encoder.
