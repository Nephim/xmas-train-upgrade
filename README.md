# North Pole Railway

A battery-powered Christmas train with an ESP32-S3, Bluetooth LE throttle, soundboard and live 3D locomotive. The controller communicates directly with the train. No cloud backend is required.

**Already assembled? Start with [the first-power checks and no-motion diagnostic](diagnostic/README.md).** Keep the battery and USB disconnected until the unpowered checks are complete. The original bulb is disconnected and D9 is unused.

After the passive OFF → RUN → OFF check, use the [wired USB console](diagnostic/live/README.md) for voltage, driver wake, tone and short motor tests. Run `diagnostic\TrainUSB.cmd` on Windows. Keep the switch OFF during diagnostic updates. The verified pack can stay attached. Bluetooth is unused in both diagnostic builds.

For assembly see the [direct installation guide](docs/WIRING.md#installation-order) and [three-page printable guide](docs/bench-sheet.pdf). The [checklist](docs/install.svg) covers each stage. The wired diagnostic demonstrated a beep and five seconds of unloaded forward motion at 1 kHz.

![Controller running in Chrome](docs/controller.png)

[Original train modifications](docs/mod.svg) · [Complete wiring](docs/complete.svg) · [Progress and handoff](STATUS.md) · [Specification and BLE packets](SPEC.md)

## Firmware

### Already tested the assembled train on USB?

1. Switch OFF, raise the wheels, attach the antenna and close TrainUSB. On the checked assembly the battery can stay connected for flashing.
2. With the production build prepared on Windows, run [TrainProduction.cmd](TrainProduction.cmd) from the project root. Use the arrow keys (your XIAO port is pre-selected) and press `Enter` to flash the current local build including audio. Rebuild after source changes.
3. Wait for **Flash complete**, unplug USB, then switch ON (the orange XIAO LED double-blinks when BLE is ready). Open [https://xmas-train-upgrade.pages.dev/](https://xmas-train-upgrade.pages.dev/) in Chrome and connect to **XmasTrain**. Verify the bell and STOP first.
4. With wheels clear, test forward, reverse, soundboard, and Autopilot. Motor PWM runs at **100 Hz** (`160..800/1024` duty for `1–100%` throttle) so low throttle clears gearbox stiction smoothly. The lamp control affects the 3D model only.

### Fresh build or first installation

Use ESP-IDF **5.2.1** with ESP32-S3 tools and an 8 MB XIAO ESP32-S3. Open an ESP-IDF terminal at the repository root. Flash at installation step 4 with the shell open, antenna attached, D0 divider wired and power switch OFF. Unplug the battery and leave the driver and loads disconnected. Expect no BLE in standby.

```sh
cd firmware
idf.py set-target esp32s3
idf.py build
idf.py -p COM7 flash monitor
```

Replace COM7 with the actual USB serial port. A full flash writes the bootloader, partition table, program and LittleFS audio. If the board sleeps and the port disappears, hold BOOT, tap RESET and release BOOT to enter download mode. The [original switch](docs/WIRING.md#power-and-charging) feeds the D0 divider. Leave D10 empty. Earlier firmware that used D10 needs reflashing.

The first build fetches joltwallet/littlefs. The audio partition uses the ESP-IDF 5.2 spiffs subtype and is mounted by label as LittleFS. Synthesized 16 kHz 16-bit mono WAVs are generated with `node generate.mjs` inside `firmware/`. Local MP3s placed in `firmware/audio-src/` (gitignored) can be converted into full-length 32 kbps mono 16 kHz MP3s and a 16-bit steam whistle WAV with `node firmware/import-audio.mjs`. Build and flash again after changes.

## Web controller

Use Node 24 or 26 and npm. From the repository root run

```sh
cd web
npm ci
npm run dev
```

Open the printed localhost address in Chrome. Connect to **XmasTrain** and wait for neutral. The live display shows the firmware's ramped drive command. There is no wheel encoder. Keep the tab visible and stay near the switch. The train accepts one unauthenticated BLE client. Anyone nearby can attempt to connect when it is available.

**Coast to 0** follows the profile. **STOP** takes priority and removes drive when received. Mechanical momentum remains. Loss of commands triggers the firmware watchdog. Use the physical switch if the train does not respond.

## Cloudflare Pages

Live deployment: **[https://xmas-train-upgrade.pages.dev/](https://xmas-train-upgrade.pages.dev/)** (auto-deploys `web/` from `main`).

1. Connected GitHub repository `Nephim/xmas-train-upgrade`, production branch `main`.
2. Root directory `web`, build command `npm run build`, output directory `dist`, environment variable `NODE_VERSION=24`. Static site option with no framework preset.
3. Load the HTTPS URL on a Web Bluetooth device near the train (a plain HTTP LAN IP generally cannot access Bluetooth).

See [Cloudflare build configuration](https://developers.cloudflare.com/pages/configuration/build-configuration/) and [Web Bluetooth requirements](https://developer.mozilla.org/en-US/docs/Web/API/Web_Bluetooth_API). Target browsers are desktop Chrome/Edge, Android Chrome and Bluefy on iPadOS. Test each on real hardware before relying on it.

## Verification

Inside web, run `npm test`, `npm run build` and `npx playwright test` with local Chrome installed. Playwright simulates the peripheral. Run `node print-wiring.mjs` to refresh the PDF after updating the diagrams.

For native motion tests from the root, run `c++ -std=c++17 firmware/tests/motion.cpp -o /tmp/train-test && /tmp/train-test` on Linux or macOS. In a Visual Studio developer terminal use `cl /std:c++17 /EHsc firmware\tests\motion.cpp /Fe:motion.exe` and run `.\motion.exe`. The ESP-IDF build is a separate check. Record physical results in [STATUS.md](STATUS.md).
