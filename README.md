# North Pole Railway

A battery-powered Christmas train with an ESP32-S3, Bluetooth LE throttle, soundboard and live 3D locomotive. The controller communicates directly with the train. No cloud backend is required.

**Start with the [wiring guide](docs/WIRING.md) and [two-page printable bench sheet](docs/bench-sheet.pdf).** Firmware and web builds pass. Physical operation is awaiting bench tests.

![Controller running in Chrome](docs/controller.png)

[Power wiring](docs/power.svg) · [Control and load wiring](docs/signals.svg) · [Progress and handoff](STATUS.md) · [Specification and BLE packets](SPEC.md)

## Firmware

Use ESP-IDF **5.2.1** with ESP32-S3 tools and an 8 MB XIAO ESP32-S3. Open an ESP-IDF terminal at the repository root. Start with the bare board, the antenna attached and the pack and loads disconnected. For the first USB-only run, jumper D10 to 3V3 and ground D0 to simulate a missing battery. Remove both temporary connections before assembly.

```sh
cd firmware
idf.py set-target esp32s3
idf.py build
idf.py -p COM7 flash monitor
```

Replace COM7 with the actual USB serial port. A full flash writes the bootloader, partition table, program and LittleFS audio. If the board sleeps and the port disappears, hold BOOT, tap RESET and release BOOT to enter download mode. A low D10 selects sleep. The firmware expects the [two-pole RUN switch](docs/WIRING.md#power-and-charging).

The first build fetches joltwallet/littlefs. The audio partition uses the ESP-IDF 5.2 spiffs subtype and is mounted by label as LittleFS. The four WAVs are committed. Regenerate with `node generate.mjs` inside firmware. Replacements need the same filenames and canonical 44-byte PCM headers, 16 kHz mono, unsigned 8-bit or signed little-endian 16-bit. Build and flash again after changes.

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

Deployment instructions only. No Cloudflare site or credentials are provisioned.

1. In Cloudflare Pages connect the GitHub repository `Nephim/xmas-train-upgrade`. Select production branch `main`.
2. Set root directory `web`, build command `npm run build`, output directory `dist` and environment variable `NODE_VERSION=24`. Use the static site option with no framework preset.
3. Deploy when ready. Load the assigned HTTPS URL on the device near the train. A plain HTTP LAN IP generally cannot access Bluetooth. Confirm Connect opens the chooser, then check battery, lamp and STOP with wheels raised.

See [Cloudflare build configuration](https://developers.cloudflare.com/pages/configuration/build-configuration/) and [Web Bluetooth requirements](https://developer.mozilla.org/en-US/docs/Web/API/Web_Bluetooth_API). Target browsers are desktop Chrome/Edge, Android Chrome and Bluefy on iPadOS. Test each on real hardware before relying on it.

## Verification

Inside web, run `npm test`, `npm run build` and `npx playwright test` with local Chrome installed. Playwright simulates the peripheral. Run `node print-wiring.mjs` to refresh the PDF after updating the diagrams.

For native motion tests from the root, run `c++ -std=c++17 firmware/tests/motion.cpp -o /tmp/train-test && /tmp/train-test` on Linux or macOS. In a Visual Studio developer terminal use `cl /std:c++17 /EHsc firmware\tests\motion.cpp /Fe:motion.exe` and run `.\motion.exe`. The ESP-IDF build is a separate check. Record physical results in [STATUS.md](STATUS.md).
