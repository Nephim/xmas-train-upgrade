# Wiring the Christmas train

**Start with the battery unplugged and USB removed.** This is a proposed circuit for the purchased parts. It has not been powered on a bench. Keep the motor and speaker disconnected through the first checks. Remove the old toy PCB and battery holder from the circuit. Retain the little capacitor across the motor.

[Print both wiring diagrams (A4 landscape)](bench-sheet.pdf) · [Breadboard checks](#breadboard-checks) · [Transfer to stripboard](#transfer-to-stripboard)

**VM is the red board's power input.** Follow battery positive through switch A to VM. Battery negative is the shared ground (GND). The XIAO's 3V3 pin goes only through switch B to D10. A and B are two separate contact pairs on one switch.

## 1. Wire the power first

Look down at the **chip side** of the red board with the yellow component at the top. VM is top left. The two BAT pads in the small box belong to the underside of the same XIAO. For the first meter test, leave the red board disconnected and measure at the loose VM wire.

![Power wiring from battery to XIAO BAT pads and through the switch to VM, with D0 sensing and D10 wake](power.svg)

## 2. Add the controls and loads

Keep all the wires from step 1. Follow each coloured line from hole to hole. The black STBY wire crosses D4 and D5 without connecting to either. Follow the [staged tests](#breadboard-checks) before attaching the speaker or motor.

![Connections between XIAO pins and driver inputs, motor, speaker and optional LED](signals.svg)

## Do I need spare capacitors?

You can test the switch, XIAO and voltage divider with resistors alone. The drawings assume the assembled driver provides its own supply capacitors. Leave the existing motor capacitor in place. It reduces electrical noise at the motor and cannot substitute for the driver's supply filtering.

- **Driver power.** [TI specifies at least 10 µF ceramic between VM and GND](https://www.ti.com/lit/ds/symlink/drv8833.pdf) close to the chip. The [module photo](https://ardustore.dk/wp-content/uploads/2026/03/DRV8833-2-kanals-DC-Motor-Driver-Module-Top.webp) shows fitted components but cannot confirm the circuit or ratings. Ask the seller for the schematic if in doubt. Keep power leads short. If motor start causes resets or supply spikes, stop and check wiring, current and VM filtering before continuing. Extra bulk capacitance depends on the load and wiring.
- **Battery reading.** Start with just the two equal 100 kΩ resistors. Compare the app reading with a meter before attaching loads. If readings jump or cause false battery lockouts, check connections and consider a 100 nF ceramic from D0 to GND close to the XIAO. [Espressif describes this noise filter and multisampling](https://docs.espressif.com/projects/esp-idf/en/v5.2.1/esp32s3/api-reference/peripherals/adc_calibration.html#minimize-noise). Firmware already averages eight samples.

## What to gather

| Part | Quantity and purpose |
|---|---|
| XIAO ESP32-S3, antenna and data-capable USB-C cable | Fit the antenna before BLE tests. Leave access to BOOT, RESET and USB. |
| Red ArduStore DRV8833, two rows of eight | Confirm the labels against the drawing. Headers for breadboarding. |
| Japcell JCLME103040 and mating JST PH 2.0 mm header | Protected 1S 1200 mAh pack. Mount the 2 mm header on an adapter or insulated pigtail. Breadboard holes are 2.54 mm apart. |
| Latching **DPST ON/OFF** switch | Two independent circuits with a common lever. Choose contacts rated for DC motor loads and at least 2 A at 5 V DC. A DPDT also works using the two commons and the two throws closed together in RUN. |
| 100 kΩ 1% × 2 | Voltage measurement |
| 10 kΩ × 2 | Pull D10 and STBY low during reset |
| 47 Ω **1 W** × 1 | In series with the 8 Ω 0.25 W speaker |
| 330 Ω and optional small warm-white indicator LED | Headlight |
| Multimeter, insulated wire, heat shrink, removable load connectors | Use short power leads and strain relief. A current-limited bench supply and scope are useful for first motor tests. |

## Power and charging

One switch operates **two electrically separate contacts**. Use continuity mode on the loose switch to identify each pair. Both pairs must open in OFF and close in RUN. Never bridge the poles. The 3V3 output must stay isolated from pack positive.

```text
 Japcell through JST                XIAO underside battery pads
 PACK + ─────────●───────────────── BAT+
                 │
                 └── A IN  o/ o  A OUT ──●── VM on driver
                                         └── R1 (see below)
 PACK − ─────────●───────────────── BAT−
                 └───────────────── driver GND and all GND symbols

 XIAO 3V3 ────────── B IN  o/ o  B OUT ──●── XIAO D10 (GPIO9)
                                         └── 10 kΩ ── GND

 A and B are mechanically linked. Both shown OFF.
```

[Seeed's battery diagram](https://wiki.seeedstudio.com/xiao_esp32s3_getting_started/#battery-usage) shows the underside. BAT− is nearer USB and BAT+ farther away on the specified XIAO. Confirm against your board. Measure polarity at the JST breakout before connecting it to the XIAO. A positive meter reading with red probe on the planned + terminal confirms orientation. Never use resistance or continuity mode on a connected battery. Keep the XIAO 5V pin empty.

| Switch | USB | What should happen |
|---|---|---|
| OFF | Unplugged | VM disconnected, D10 low, XIAO sleeps. Battery remains attached. Unplug JST for soldering and long storage. |
| OFF | Connected | The XIAO charger can charge through BAT pads. Look for its red charge LED. Firmware may disappear from the USB serial port while asleep. |
| RUN | Unplugged | VM receives pack voltage, D10 rises to 3.3 V, XIAO boots and advertises. Start at neutral. |
| RUN | Connected | Avoid driving or charging this way. Isolate loads for programming. USB can power the XIAO independently. |

**Charge indication.** Route light from the onboard red LED through clear plastic fibre to a front window. Seeed describes red during charging and off at completion. The D9 headlamp stays dark in sleep. No charge-status wire or third bridge is required. Do not join the two LED circuits. Charge under supervision on a nonflammable surface within the pack's 0–45 °C charging range. Stop using a hot, swollen or damaged pack.

## Signal and load connections

**Back-side reference only.** Flip the driver sideways to read the printed labels. The following table and [solder-side pin map](pin-map.svg) match the [rear photo](https://ardustore.dk/wp-content/uploads/2026/03/DRV8833-2-kanals-DC-Motor-Driver-Module-Bund.webp). VM is now top right. Flip back to the chip side before following the coloured diagrams.

| Row | Left hole | Goes to | Right hole | Goes to |
|---:|---|---|---|---|
| 1 | NC | Leave open | VM | A OUT |
| 2 | AIN2 | D8 / GPIO7 | NC | Leave open |
| 3 | AIN1 | D1 / GPIO2 | GND | Common ground |
| 4 | STBY | D3 / GPIO4 and 10 kΩ to ground | AO1 | Motor lead 1 |
| 5 | BIN1 | D4 / GPIO5 | AO2 | Motor lead 2 |
| 6 | BIN2 | D5 / GPIO6 | BO2 | Speaker − |
| 7 | NC | Leave open | BO1 | 47 Ω 1 W then speaker + |
| 8 | GND | Common ground | GND | Common ground |

Check that the GND holes share continuity before wiring. One short, adequately rated driver return to pack negative suffices if they are common. Keep the return out of the sensitive D0 wiring.

```text
 A OUT / VM ── R1 100 kΩ ──●── R2 100 kΩ ── GND
                           └── D0 / GPIO1

 D9 / GPIO8 ── 330 Ω ── LED anode (+) → cathode (flat side) ── GND

 AO1 ──●──── 3 V motor ──────●── AO2
       └─ original capacitor ┘

 BO1 ── 47 Ω 1 W ── 8 Ω speaker ── BO2
```

**Both motor leads and both speaker leads float.** Never tie a bridge output to GND, VM, another channel or a grounded scope clip. Use a differential probe or measure both outputs relative to circuit ground and subtract channels. Swap AO1/AO2 with power removed if forward goes backwards.

## Breadboard checks

1. **Dry fit.** Put each module across its own centre gap with separate numbered rows. Many split power rails have a break halfway along. Use labelled rails for GND, pack +, switched VM and 3V3. Keep battery and motor current off solderless breadboard contacts using separate power leads and a terminal block. Test for shorts with all sources out.
2. **Flash the bare XIAO** following the [build guide](../README.md#firmware). A temporary D10 to 3V3 jumper simulates RUN for USB-only tests with driver and battery disconnected. With D0 grounded, the UI should show drive locked. Remove the jumper before wiring the switch.
3. **Check switch and divider first.** Leave driver, speaker and motor out. Connect JST after verifying polarity. In RUN expect VM ≈ pack voltage, D10 ≈ 3.3 V and D0 ≈ half VM (e.g. 1.90 V for 3.80 V). In OFF expect D10 low and VM decaying to zero. Check USB charging in OFF and remove USB before RUN.
4. **Logic only.** Disconnect power, add driver and lamp, then reconnect. Compare BLE mV with a meter. Investigate discrepancies over 100 mV before continuing. Drive inhibits below 3.30 V or above 4.25 V and needs at least 3.50 V for recovery. A near-empty or missing pack can prevent operation. STBY should be low at rest, high during commands and low after 500 ms idle.
5. **Audio only.** Power down, attach the speaker through its resistor. Try whistle at 10% volume first. Check for heating, clicks, idle hiss and reset. The switching carrier can heat components even at low software volume. At 4.2 V across an ideal 55 Ω series load, the speaker estimate is 47 mW and resistor estimate 274 mW. Verify on the bench.
6. **Motor last.** Measure unpowered winding resistance at several rotor positions, subtract probe resistance and estimate initial current conservatively with 4.2 V divided by the lowest resistance. Verify startup and running current with a current-limited supply, battery and USB disconnected, wheels lifted. Avoid prolonged stall. If the estimate approaches component limits, stop and establish the real ratings before using the pack. Check direction, coast, STOP, browser disconnect and switch OFF. A stationary humming motor needs immediate STOP.
7. **Loaded trial.** Only after current and temperature checks, run briefly under supervision. Log results in [STATUS](../STATUS.md). Keep the switch accessible. STOP removes drive and the wheels can coast.

## Electrical limits and evidence

- The [seller](https://ardustore.dk/produkt/drv8833-2-kanals-dc-motor-driver-module) describes STBY high to enable. The stock photo appears to read DRV8833. [TI's package table and electrical limits](https://www.ti.com/lit/ds/symlink/drv8833.pdf) distinguish DRV8833 (PWP, 1.5 A RMS per bridge under specified conditions) from 8833PW (PW, 0.5 A RMS). Confirm your marking and cooling. The breakout's sustainable current is unknown. Use 0.5 A as a conservative initial screening limit, never assume 2 A continuous.
- [Japcell data sheet, pages 4–5](https://www.batteribyen.dk/media/blfa_file/Japcell_103040-1200mAh_datasheet.pdf) specifies protection circuitry, 4.20 ± 0.03 V charge endpoint and 1C maximum discharge. **1.2 A total** includes controller, speaker and motor. Pack protection is a last resort.
- At full command the 20 kHz motor duty is 500/1024. Ideal rectangular-pulse RMS at 4.23 V is 2.96 V. Motor inductance, freewheel voltage, the existing capacitor and mechanical load change the actual waveform and heating. There is no current or stall sensor. Check the real motor before increasing duty.
- D2 is a [strapping pin](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/peripherals/gpio.html) and D6 is serial TX. D10 wakes the board through [EXT0](https://docs.espressif.com/projects/esp-idf/en/v5.2.1/esp32s3/api-reference/system/sleep_modes.html). The 10 kΩ external D10 pulldown is required in sleep.

## Transfer to stripboard

Photograph the working prototype. Mark the copper direction and both pin 1 corners on paper. Plan separate tracks for pack +, VM, 3V3 and ground. Cut tracks between opposing header rows where needed and verify every cut and adjacent track with a meter. Socket both boards. Keep the bypass parts next to VM and GND, twist the motor pair and route it away from D0 and the antenna. Insulate copper and JST terminals, strain-relieve cables and keep solder points and screws away from the pouch. Repeat the checks above before closing the train.
