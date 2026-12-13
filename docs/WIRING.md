# Install the controller directly in the train

**Already wired with both loads attached?** Use the [first-power diagnostic](../diagnostic/README.md) before the normal application. Keep the shell open and check for pressure on the pouch and pinched insulation. Leave the stock lamp disconnected.

[Print the drawings and checklist](bench-sheet.pdf) · [Original wires](mod.svg) · [Complete circuit](complete.svg) · [Installation order](#installation-order)

**Solder the final wiring with the train open.** Use short insulated wires between the boards. If it helps secure the resistors, use a small piece of your Veroboard for the permanent joints. The diagrams show electrical connections. Choose mounting positions after checking the actual space inside the shell.

**Before every soldering step, unplug USB and disconnect the JST pack.** OFF still leaves the XIAO battery pads live. Keep the pack out of the chassis while soldering, cutting or drilling. Leave the speaker and motor wires individually insulated until their test stages.

## Installation order

1. **Photograph and label.** Remove all AAs. Label the five original leads by function using [the wire map](#what-changes-inside-the-train). Check the original switch with power removed. Disconnect the old board. Separate the motor, ground and lamp wires as described below.
2. **Check the fit.** With the pack unplugged, try the boards and battery in their final positions. Check that the shell closes without pressing on the pouch. Leave room for the USB plug, antenna, JST, BOOT and RESET. Turn the wheels by hand and check clearance at gears, axles and screws. Mark which side faces up and where the wires will run. Remove the pack.
3. **Make the permanent low-power connections.** Solder short insulated leads to the XIAO underside BAT pads before fixing it down. Wire the original switch, shared negative and two 100 kΩ resistors per [Power and charging](#power-and-charging). Keep the driver disconnected for now. If using stripboard, check the copper side for unintended shared strips and verify every cut with a meter. Insulate exposed joints. Use short power and ground wires separate from the D0 sense wire.
4. **Flash and check power.** With the JST unplugged and the switch OFF, [flash the XIAO](../README.md#firmware) using USB. Disconnect USB. Confirm JST polarity and check for shorts with the pack disconnected. Connect the pack with the train open, using a clear, stable position away from exposed joints. In RUN, measure the switched wire and D0 against GND. Expect pack voltage and half that voltage respectively (3.80 V and 1.90 V, for example). Compare BLE mV with a meter. Investigate differences over 100 mV before continuing. In OFF both readings should fall toward zero and BLE should disconnect. Check charging in OFF. Unplug USB and the battery.
5. **Add the driver with no loads.** Solder VM, GND, the five control wires and the 10 kΩ STBY pulldown per the [complete circuit](#complete-circuit). Keep AO1, AO2, BO1 and BO2 empty. Check for bridges between pads. Power up and test with BLE. STBY should go high during a drive command and low after about 500 ms idle. Check STOP and OFF. Disconnect power.
6. **Connect the speaker only.** Use [the series resistor](#original-lamp-and-speaker). Keep it clear of the battery and plastic. Try a short whistle at 10% volume. Stop if anything heats up, resets or sounds distorted. The switching carrier can heat components even at low volume. Disconnect power.
7. **Solder the motor last.** Before joining wires 3 and 6 to AO1 and AO2, repeat the isolation checks below. Measure winding resistance at several rotor positions, subtract probe resistance and divide 4.23 V by the lowest resistance for a rough peak-current estimate. Check [the limits](#electrical-limits-and-evidence) before proceeding. If the estimate approaches them or the measurement is uncertain, establish the startup current with a current-limited supply before running on the pack. Never connect that supply alongside the pack or USB. Twist the motor pair away from D0 and the antenna.
8. **Test with the shell open.** Secure the train with wheels clear. Start at neutral. Check short runs in both directions, STOP, disconnect and switch OFF. Stop immediately for humming without rotation, heat or resets. If forward runs backwards, disconnect power and swap AO1 and AO2. Check startup and running current before a brief loaded trial. STOP removes drive and the wheels can coast.
9. **Close the train.** Disconnect power, secure the boards and insulate the copper side and every splice. Restrain the wires so no joint takes strain. Keep the pack away from solder points, screws, resistor heat and moving parts. Photograph the final routing, reconnect the pack with the switch OFF, and close without pinching wires. Repeat the wheels-raised checks before track use. Record results in [STATUS](../STATUS.md).

## What changes inside the train

![Move the five old control board wires and separate the grounded motor lead](mod.svg)

1. **Remove all AAs, unplug the pack and USB, and photograph the old wiring.** Label the five PCB wires by function. The colours in the drawings are a key, not a prediction of the toy's colours. Trace with continuity mode while unpowered. Disconnect the original PCB completely.
2. **Reuse the AA compartment's outgoing wires.** Identify the old pack ends, avoiding the links between individual cells. Disconnect the leads from exposed AA contacts and join them to the JST breakout with insulated joints. Disable the AA contacts so nobody can insert cells in parallel with the LiPo. Keep the existing positive switch in line. Check that the switch and wires can handle the load.
3. **At the motor, keep the capacitor across its two lugs.** Desolder the non-motor wires rather than cutting the capacitor. If the motor lug joined battery negative to the lamp return, reconnect those ground wires to each other in an insulated joint away from the motor. Take the lamp feed off the other motor lug and insulate it separately. The motor must now be electrically separate from both ground and the lamp.
4. **Label the destinations for later soldering.** Switched positive goes to VM and the top of the divider. Common negative goes to both boards' GND. The old motor wire goes to AO1. Speaker + goes via the series resistor to BO1 and speaker − to BO2. Insulate any unused wires.
5. **Prepare one isolated return from the freed motor lug for AO2.** Reuse a spare length of wire if available. Check with the driver disconnected that each motor lead has no continuity to ground, battery positive or either lamp wire. Expect low resistance between the motor leads themselves. The [driver reverses which terminal is positive](https://www.ti.com/lit/ds/symlink/drv8833.pdf). A shared negative would short one drive direction.

## Complete circuit

![Single original switch, permanent charging connection, D0 divider, driver, isolated motor, speaker and parked bulb](complete.svg)

Both boards are shown component-side up. On the red driver the yellow component is at the top and VM is top left. The BAT pads in the inset are on the underside of the same XIAO. D9, D10, 3V3 and 5V are empty.

## Power and charging

- Split JST positive **before the switch** to XIAO BAT+ and the original switch input. Connect JST negative to BAT− and the shared ground. This allows USB-C charging with the switch off.
- Split the **switched positive** to VM and one 100 kΩ resistor. Join its other end to D0 and a second 100 kΩ resistor to ground. Never connect VM directly to D0. Use a matched pair, ideally 1%. Connect 10 kΩ from STBY to ground.
- OFF cuts driver power. After the switched voltage falls, firmware disarms and returns to a standby loop. It briefly wakes about every half second to read D0 before starting BLE. This uses some battery power. Unplug JST for storage or soldering. Confirm the actual standby current and turn-off delay with the shell open.
- RUN powers the driver and enables detection of a valid pack voltage. The firmware still requires neutral before movement. A rapid OFF/ON before the rail discharges may go undetected. Press STOP and let the train stop before switching off. Wait for BLE to disconnect before restarting.

[Seeed's battery diagram](https://wiki.seeedstudio.com/xiao_esp32s3_getting_started/#battery-usage) shows the underside. BAT− is nearer USB and BAT+ farther away on the specified XIAO. Confirm against your board. Measure polarity at the JST breakout before connecting it to the XIAO. A positive meter reading with red probe on the planned + terminal confirms orientation. Never use resistance or continuity mode on a connected battery. Keep the XIAO 5V pin empty.

**Charge indication.** Keep the onboard red LED visible if the shell allows. Seeed describes red during charging and off at completion. Leave the original bulb separate. Remove USB before normal driving. The [interactive USB test](../diagnostic/live/README.md) uses USB and the connected battery together for short, stationary checks with wheels raised. Charge under supervision on a nonflammable surface within the pack's 0–45 °C charging range. Stop using a hot, swollen or damaged pack.

## Original lamp and speaker

**Treat the lamp as a bulb until identified.** Leave its negative on the common ground and the other lead individually insulated. It will stay dark in this build. The original motor connection reverses polarity and the new battery can reach 4.23 V. Neither is a suitable default for an unidentified two-AA lamp. D9 is a logic output. The app Lamp control only commands the optional LED output and does not indicate whether the physical bulb is lit.

If you establish the bulb's rated voltage and operating current, it can use the existing switch without a second switch. For a bulb rated below pack voltage, connect switched positive through a suitably sized series resistor to the isolated lamp lead. Choose at least (4.23 V − rated volts) / rated amps in ohms. Check resistor dissipation, cold-start current and temperature before closing the train. Cold filament resistance alone cannot establish the rating. This option lights whenever the main switch is on, including while stopped.

For the 8 Ω speaker, connect **25 Ω** in series between BO1 and speaker +. Use a total power rating of 1 W. Connect speaker − directly to BO2. Leave sound disconnected if the resistor power rating is unknown.

## Do I need spare capacitors?

You can test the switch, XIAO and voltage divider with resistors alone. The drawings assume the assembled driver provides its own supply capacitors. Leave the existing motor capacitor in place. It reduces electrical noise at the motor and cannot substitute for the driver's supply filtering.

- **Driver power.** [TI specifies at least 10 µF ceramic between VM and GND](https://www.ti.com/lit/ds/symlink/drv8833.pdf) close to the chip. The [module photo](https://ardustore.dk/wp-content/uploads/2026/03/DRV8833-2-kanals-DC-Motor-Driver-Module-Top.webp) shows fitted components but cannot confirm the circuit or ratings. Ask the seller for the schematic if in doubt. Keep power leads short. If motor start causes resets or supply spikes, stop and check wiring, current and VM filtering before continuing. Extra bulk capacitance depends on the load and wiring.
- **Battery reading.** Start with just the two equal 100 kΩ resistors. Compare the app reading with a meter before attaching loads. If readings jump or cause false battery lockouts, check connections and consider a 100 nF ceramic from D0 to GND close to the XIAO. [Espressif describes this noise filter and multisampling](https://docs.espressif.com/projects/esp-idf/en/v5.2.1/esp32s3/api-reference/peripherals/adc_calibration.html#minimize-noise). Firmware already averages eight samples.

## Signal and load connections

**Back-side reference only.** Flip the driver sideways to read the printed labels. The following table and [solder-side pin map](pin-map.svg) match the [rear photo](https://ardustore.dk/wp-content/uploads/2026/03/DRV8833-2-kanals-DC-Motor-Driver-Module-Bund.webp). VM is now top right. Flip back to the chip side before following the coloured diagrams.

| Row | Left hole | Goes to | Right hole | Goes to |
|---:|---|---|---|---|
| 1 | NC | Leave open | VM | Original switched positive |
| 2 | AIN2 | D8 / GPIO7 | NC | Leave open |
| 3 | AIN1 | D1 / GPIO2 | GND | Common ground |
| 4 | STBY | D3 / GPIO4 and 10 kΩ to ground | AO1 | Motor lead 1 |
| 5 | BIN1 | D4 / GPIO5 | AO2 | Motor lead 2 |
| 6 | BIN2 | D5 / GPIO6 | BO2 | Speaker − |
| 7 | NC | Leave open | BO1 | 25 Ω then speaker + |
| 8 | GND | Common ground | GND | Common ground |

Check that the GND holes share continuity before wiring. One short, adequately rated driver return to pack negative suffices if they are common. Keep the return out of the sensitive D0 wiring.

```text
 Switch / VM ─ R1 100 kΩ ──●── R2 100 kΩ ── GND
                           └── D0 / GPIO1

 Bulb return ── GND     Other bulb lead ── insulated end

 AO1 ──●──── 3 V motor ──────●── AO2
       └─ original capacitor ┘

 BO1 ── 25 Ω ── 8 Ω speaker ── BO2
```

**Both motor leads and both speaker leads float.** Never tie a bridge output to GND, VM, another channel or a grounded scope clip. Use a differential probe or measure both outputs relative to circuit ground and subtract channels. Swap AO1/AO2 with power removed if forward goes backwards.

## Electrical limits and evidence

- The [seller](https://ardustore.dk/produkt/drv8833-2-kanals-dc-motor-driver-module) describes STBY high to enable. The stock photo appears to read DRV8833. [TI's package table and electrical limits](https://www.ti.com/lit/ds/symlink/drv8833.pdf) distinguish DRV8833 (PWP, 1.5 A RMS per bridge under specified conditions) from 8833PW (PW, 0.5 A RMS). Confirm your marking and cooling. The breakout's sustainable current is unknown. Use 0.5 A as a conservative initial screening limit, never assume 2 A continuous.
- [Japcell data sheet, pages 4–5](https://www.batteribyen.dk/media/blfa_file/Japcell_103040-1200mAh_datasheet.pdf) specifies protection circuitry, 4.20 ± 0.03 V charge endpoint and 1C maximum discharge. **1.2 A total** includes controller, speaker and motor. Pack protection is a last resort.
- At full command the 20 kHz motor duty is 500/1024. Ideal rectangular-pulse RMS at 4.23 V is 2.96 V. Motor inductance, freewheel voltage, the existing capacitor and mechanical load change the actual waveform and heating. There is no current or stall sensor. Check the real motor before increasing duty.
- D2 is a [strapping pin](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/peripherals/gpio.html) and D6 is serial TX. Standby uses [ESP-IDF timer wakeup](https://docs.espressif.com/projects/esp-idf/en/v5.2.1/esp32s3/api-reference/system/sleep_modes.html) and the existing D0 divider.
