# First power-up with the train already wired

**Stop before applying power.** The switch only disconnects the driver. USB can power the XIAO and charger, and the battery pads remain live with the pack plugged in. The test cannot prevent damage from a short or reversed plug.

This standalone ESP32-S3 program has no motor, audio, BLE or headlight code. It reads D0 and watches the five driver controls as inputs with weak pulldowns. Only the XIAO user LED is driven by the application. The installed 10 kΩ resistor from STBY to GND keeps the driver asleep during reset. [TI documents the active-low sleep input](https://www.ti.com/lit/ds/symlink/drv8833.pdf). There is no automatic transition to running the train.

## 1. No power yet

Use the [complete drawing](../docs/complete.svg). Keep the shell open and wheels clear. Unplug the battery at the JST and remove USB. Set OFF. Remove the AAs if any remain. Leave the bulb feed individually insulated and D9 empty.

- [ ] Check that no screw, cut wire, solder point or board edge presses on the pouch. Check for trapped wires, stray strands and solder bridges under both boards. If the shell needs force, leave it off. Never squeeze the cell to make it fit.
- [ ] Black probe in COM, red in V/Ω. Use resistance mode only on the unpowered train, never across the pack. Wait until residual voltage is gone. Touch the probes together to learn the meter's near-zero reading.
- [ ] Trace the empty JST socket to the XIAO BAT pads. Negative must reach BAT− and GND. Positive must reach BAT+ and the switch input. On the specified XIAO, BAT− is nearer USB. Confirm with [Seeed's diagram](https://wiki.seeedstudio.com/xiao_esp32s3_getting_started/#battery-usage).
- [ ] With both sources still unplugged, switch ON. Check that the JST positive reaches VM. Switch OFF and check the direct connection opens. Check BAT+ to GND, VM to GND and 3V3 to GND for a persistent short. A reading that starts low then rises may be a capacitor charging. Stop for a persistent low reading or uncertainty.
- [ ] Check each motor output and each speaker output to GND and VM. A hard short like touching the probes together is a stop condition. The motor itself can have low resistance **between** AO1 and AO2. Semiconductors can give different readings with reversed probes. If ambiguous, isolate the suspect lead before diagnosing.
- [ ] Trace D1→AIN1, D8→AIN2, D3→STBY, D4→BIN1 and D5→BIN2. Verify the STBY pulldown and the two 100 kΩ divider resistors. D0 must reach their midpoint with no direct short to VM. The speaker goes through 25 Ω in series between BO1 and BO2. No speaker or motor terminal shares ground.
- [ ] Switch the meter to **DC volts**. Check the unplugged pack polarity against the socket mapping without bridging adjacent pins. Red on the intended positive should read a positive voltage. If the plug is too small to probe safely, use a detached mating connector with separated insulated leads. Stop if polarity is uncertain or the reading is outside 3.0–4.23 V. Keep the pack unplugged.

## 2. USB only, switch OFF

Only proceed after the checks above. Use a data cable. If anything heats rapidly, smells unusual, moves or makes sound, remove power immediately if safe. The sketch cannot detect load current or temperature.

**On the prepared Windows PC** open [TrainCheck.cmd](TrainCheck.cmd) in the local diagnostic folder. The compiled files are already in the local ignored build folder. Connect USB with the battery unplugged and the switch OFF. Type CHECKED after the checks. Enter the XIAO port (for example COM7) only after confirming its identity in Device Manager. Leave the field blank to cancel. Flashing replaces the application and writes the bootloader and partition table. The launcher then displays the USB output. Ctrl+C exits the monitor.

**After a fresh clone** build from an ESP-IDF 5.2.1 terminal at the repository root. You can also use this route if the launcher cannot find the native Espressif USB port. Replace COM7 with the actual XIAO port.

```sh
cd diagnostic
idf.py set-target esp32s3
idf.py build
idf.py -p COM7 flash monitor
```

If the port is missing, hold BOOT, tap RESET and release BOOT, then check the port again. Use Ctrl+] to exit the IDF monitor. For a build without flashing, stop after the build command. The diagnostic uses the same partition layout as the train. Its flash command does not write the audio partition.

**Expected with USB only and OFF** — repeated TRAIN CHECK messages, D0 near 0 mV, all five lines low, one short user LED flash per group. Ignore the separate red charge indicator. Verify at the driver with the meter that VM and STBY are near 0 V relative to GND. If they are not, unplug USB and recheck the wiring. Do not switch to RUN on USB.

## 3. Battery only, wheels clear

Exit the monitor and unplug USB. Only after step 2 passes, set OFF and plug in the verified battery. Use DC volts and probe relative to GND. Keep probe tips clear of neighboring pads. The [XIAO user LED is GPIO21](https://wiki.seeedstudio.com/xiao_esp32s3_getting_started/). Watch several complete groups after each change.

| Flashes per group | Reading | What to do |
|---|---|---|
| 1 | D0 at or below 0.10 V | Expected OFF. If still present in RUN, check switch, VM and divider. |
| 2 | D0 between 1.75 and 2.125 V with controls reading low | Expected in RUN with a sufficiently charged pack. Verify VM ≈ pack voltage, D0 ≈ VM/2 and STBY ≈ 0 V at the driver. |
| 4 | ADC error, any high control, unexpected voltage or sample spread above 0.10 V | Stop and inspect. A low battery or divider tolerance can also cause this. |
| No recognizable pattern | No diagnostic confirmation | Stop. Check power and the USB log separately. |

First expect **one** with the switch OFF. Briefly switch ON and expect **two**, with no motion or sound. Switch OFF and expect **one** after VM decays. A sample window spanning a switch transition may briefly show four. If four repeats in a steady state, disconnect power and investigate. Unplug JST when finished. This program stays awake even in OFF.

Record the readings in [STATUS.md](../STATUS.md). This checks for plausible voltages only. It cannot detect every short, open connection, swapped pin, incorrect speaker resistance, mechanical jam, or unsafe motor current. It does not test the charger or command any load. Do not treat two flashes as clearance for full throttle.

## 4. Interactive USB tests

After confirming the switch returns to one flash, use [TrainUSB.cmd and the wired test guide](live/README.md) for the next stage. This is separate firmware. Keep the switch OFF while flashing. The verified pack can stay connected. The wired interactive session uses both the battery and USB. Keep TrainCheck.cmd for returning to this passive test.

## 5. Returning to the normal controller

Only after investigating discrepancies, checking [motor isolation and current limits](../docs/WIRING.md#electrical-limits-and-evidence) and verifying the fit, unplug JST, set OFF and use the [normal firmware flash procedure](../README.md#firmware) from the repository root. Keep wheels raised for the first drive test. The diagnostic is replaced by this flash.

## Reproducing the software tests

The small C++ test in tests/reading.cpp checks the voltage bands, ADC errors, noise threshold and each high control input. Compile it as a standalone C++17 program with assertions enabled and run it. After building, the ESP-IDF Python environment can run `python train_check.py --check` to inspect the local image without opening a device.
