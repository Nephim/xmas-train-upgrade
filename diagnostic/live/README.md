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
| arm | beep | Louder 500 ms tone with 25 Ω in series. Expect `pads=00PP` |
| arm | forward | One 160 ms pulse, 1 kHz PWM at 25% duty |
| arm | reverse or back | Same pulse in the other direction, after wheels stop |
| arm | kick | One 300 ms forward pulse at about 45% duty. Expect `pads=P000`. Only after checking motor isolation and current limits |
| arm | kick2, kick4, kick8 or kick20 | Same pulse at 2, 4, 8 or 20 kHz. Each command selects one frequency. Ordinary commands restore 1 kHz. See [bench results](../../STATUS.md#motor-frequency) before using |
| arm | run | Five seconds forward at about 45% duty. Only after confirming free rotation on a short pulse and checking current. Keep wheels raised and switch OFF immediately if they stall |

Wait for **READY** after every test. Each arm expires after 10 seconds or one action. No test repeats. A brief pulse may produce a twitch instead of rotation. Do not keep pulsing a humming motor. Check isolation, mechanical drag, battery sag and actual current before changing drive levels.

Use `status` whenever you want a fresh sample. `lastMin` is the minimum sampled VM estimate during the last action, in mV. A value of −1 means unavailable. It can miss short voltage dips. STBY is the XIAO output pad reading, so the physical meter check at the driver still matters. `stop` disarms and `help` prints commands.

### If both outputs seem dead

Start with one `beep`. The console samples the four XIAO pins for 2.5 ms at the start of each test. In order they are D1, D8, D4 and D5. P means both high and low were seen. A 0 or 1 means only that level was seen. These readings cannot verify the wires or driver outputs.

If the beep is silent with `00PP`, check power at the driver before increasing motor duty. With the wheels raised and USB and battery connected, use DC volts. At READY check the switched battery input (VM) first. Then move only the red probe to STBY and have a helper enter `arm` and `wake`. Skip probing if access is tight. Never use resistance or current mode for this check.

![Where to touch the two meter probes on the back of the driver](../../docs/driver-meter.svg)

## 4. Finish

Enter `stop`, switch OFF and use `status` to watch VM return toward zero. Enter `quit`, unplug USB and unplug JST. This diagnostic stays awake. Charge normally with the switch OFF. For regular driving, [flash the production app](../../README.md#firmware) with the battery disconnected and remove USB before running.

[Seeed documents charging through USB-C](https://wiki.seeedstudio.com/xiao_esp32s3_getting_started/#battery-usage). Motor load affects battery current and charge indication. The board cannot tell whether the pack is physically present or distinguish charger voltage from battery voltage through D0. Never switch ON on USB alone. A healthy voltage reading does not establish battery health or driver temperature.

## Interlocks and troubleshooting

The diagnostic clears all four PWM channels with STBY low before accepting commands. A successful `wake` shows START with STBY=1, then OUTPUTS OFF with STBY=0 about three seconds later, followed by READY after cooldown. The boot ID should remain unchanged. If using the older image that panicked on cleanup, rebuild and flash the corrected diagnostic once.

- NEED_OFF means the firmware needs to see OFF once per boot for 500 ms (estimated VM ≤ 200 mV).
- WAIT_RUN means OFF has been seen. CHECK_RUN means the switched voltage is being checked. READY requires 600 ms of continuous estimated VM between 3500 and 4250 mV. If CHECK_RUN persists, check the divider and actual pack voltage.
- The console requests status every 100 ms and hides repeated states. Enter `status` for a fresh reading. A pause of 350 ms without a heartbeat stops and disarms the test. After a short interruption just wait for READY and arm again. No command resumes on its own.
- Each report includes a boot identifier, uptime and the cause of the last boot. A repeated `reset` value is normal. If `boot` changes during a test, switch OFF, stop testing and save the log including any backtrace. A reboot clears lastMin and requires OFF again.
- PIN_FAULT indicates an unexpected pad level. Switch OFF and check the wiring. OUTPUTS OFF means the firmware removed drive, not that the mechanics passed.
- A 2.5 s cooldown follows each action. Firmware monitors D0 and the heartbeat. A separate ESP timer drops STBY at the pulse deadline. No automatic battery-only fallback.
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
