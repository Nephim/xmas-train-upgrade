# Wired train console

Use this **after** the [passive test](../README.md) shows one flash OFF, two RUN, and one again after the switched voltage falls. The passive program only codes 1, 2 and 4. A transition can straddle a sample window. The wired console prints actual D0 readings so you can check the transition directly.

The USB cable carries both serial data and charging power. The battery stays connected **during interactive testing**. No Bluetooth, browser or internet is used. D9 and the lamp stay unused. This firmware never automatically enters the driving app.

## 1. Flash once

1. Close TrainCheck and other serial monitors. Switch OFF and raise the wheels. Keep the shell open. Check the pouch is clear of screws, sharp edges and pressure. Once the passive checks have passed and the switch cuts VM, the pack may stay connected for diagnostic firmware updates. Unplug both sources before any soldering.
2. Connect USB. Open [TrainUSB.cmd](../TrainUSB.cmd) from the diagnostic folder on the prepared Windows PC. Select **1**, identify the XIAO COM port in Device Manager and type **FLASH**. This overwrites the passive program and writes the bootloader and partition table. Audio files are left untouched.
3. If both cables are connected, leave them in place. If the battery is unplugged, unplug USB, connect JST with the switch OFF and reconnect USB. Keep slack in the cable so it cannot pull the train off its support.

## 2. Open the console

1. Run TrainUSB.cmd again. Select **2**, enter the COM port and type **BATTERY** only if the protected pack is attached, wheels are raised and the switch is OFF. Option 2 opens the port without flashing.
2. Keep OFF until **WAIT_RUN**. Enter `status`. D0 and VM should be near zero and STBY should read 0. Check VM and STBY at the driver with the meter if accessible.
3. With the battery **and** USB connected, switch ON. Wait for **READY**. Enter `status` again. D0 should be about half VM. VM is estimated from D0, so compare with a direct meter reading. STBY should still be 0. Do not run loaded tests if readings disagree materially, the board resets or the cell warms.
4. Type each command on a separate line and press Enter. Start with `arm`, wait for **ARMED**, then type `wake`. With a meter on STBY relative to GND, look for a brief rise to about 3.3 V and return to 0. Neither load should operate. If either does, switch OFF and inspect the wiring.

**Space, ! or Esc requests STOP without Enter.** The physical switch cuts driver power. Use it immediately for unexpected motion, buzzing, heating or a stuck console. Stop the test and disconnect power if safe. The wheels can coast. Do not run on the track with the USB cable attached.

## 3. Test one output at a time

Before the tone, confirm the 25 Ω series resistance on BO1. Before motor pulses, check [isolation and current limits](../../docs/WIRING.md#electrical-limits-and-evidence). These tests cannot sense stalled wheels or excess current. Keep hands away from gears.

| First command | Second command | Expected response |
|---|---|---|
| arm | wake | Enable only for 3 seconds, then sleep |
| arm | tone | One 250 ms, 1 kHz tone using short opposite pulses |
| arm | forward | One 160 ms pulse, 20 kHz PWM at 25% duty |
| arm | reverse | Same pulse in the other direction, after wheels stop |

Wait for **READY** after every test. Each arm expires after 10 seconds or one action. No test repeats. A brief pulse may produce a twitch instead of rotation. Do not keep pulsing a humming motor. Check isolation, mechanical drag, battery sag and actual current before changing drive levels.

Use `status` whenever you want a fresh sample. `lastMin` is the minimum sampled VM estimate during the last action, in mV. A value of −1 means unavailable. It can miss short voltage dips. STBY is the XIAO output pad reading, so the physical meter check at the driver still matters. `stop` disarms and `help` prints commands.

## 4. Finish

Enter `stop`, switch OFF and use `status` to watch VM return toward zero. Enter `quit`, unplug USB and unplug JST. This diagnostic stays awake. Charge normally with the switch OFF. For regular driving, [flash the production app](../../README.md#firmware) with the battery disconnected and remove USB before running.

[Seeed documents charging through USB-C](https://wiki.seeedstudio.com/xiao_esp32s3_getting_started/#battery-usage). Motor load affects battery current and charge indication. The board cannot tell whether the pack is physically present or distinguish charger voltage from battery voltage through D0. Never switch ON on USB alone. A healthy voltage reading does not establish battery health or driver temperature.

## Interlocks and troubleshooting

- NEED_OFF means the console must observe at least 500 ms of low voltage (estimated VM ≤ 200 mV). If the switch was already ON, switch OFF and wait.
- The Windows console requests status with every heartbeat. It hides identical state reports unless you enter `status`. A return to NEED_OFF can mean a USB presence or heartbeat interruption even when supply voltage looks normal. Keep OFF until WAIT_RUN settles. If the warning repeats during RUN, stop testing, switch OFF and check the cable and USB port before arming again.
- WAIT_RUN means OFF has been seen. READY requires 600 ms of continuous estimated VM between 3500 and 4250 mV. Borderline cells and ADC error may inhibit testing. Check the divider and actual pack voltage.
- PIN_FAULT indicates an unexpected pad level. Switch OFF and check the wiring. OUTPUTS OFF means the firmware removed drive, not that the mechanics passed.
- A 2.5 s cooldown follows each action. Firmware monitors the USB connection, a 100 ms console heartbeat with 350 ms timeout and D0. A separate ESP timer drops STBY at the pulse deadline. Loss of the host requires seeing OFF again. No automatic battery-only fallback.
- If the port is missing, close other monitors. With the pack unplugged and switch OFF use BOOT and RESET as described in the [passive guide](../README.md). A generic terminal does not supply the heartbeat.
- If you see STOPPED / NEED_OFF followed by a timeout, the port answered at least once. Stay OFF. The revised firmware polls the USB input and uses a separate reporting task. Older interactive images need option 1 to install this change. The console sends STOP and requests a fresh reading after 1.5 seconds of silence. It closes after 4 seconds without a report. It never retries an output command. Confirm WAIT_RUN and several successful status requests before switching ON.
- The tests exercise the power reading, driver enable, both motor directions and the speaker path. They do not test Bluetooth, audio files, the full mixer, the lamp, current, temperature, charger termination or battery-only runtime.

## Build and verification

The local Windows installation already has the compiled image under diagnostic/live/build. After a fresh clone use an ESP-IDF 5.2.1 terminal at the repository root.

```sh
cd diagnostic/live
idf.py set-target esp32s3
idf.py build
python console.py --check
python ../tests/console_test.py
```

The Windows launcher uses the selected ESP-IDF Python environment and pyserial. Compile diagnostic/tests/session.cpp as a standalone C++17 program with assertions enabled to check timing, stop, disconnect and voltage handling. TrainCheck.cmd still flashes the separate passive build.
