# Hardware (physical setup)

## Parts

| Part | Notes |
| --- | --- |
| Blues **Solution Kit** for Cell+WiFi | Notecard Cell+WiFi + **Notecarrier CX**, which has an onboard STM32L433CC host MCU, the same chip as the Blues Cygnet |
| DFRobot **A02YYUW** (SEN0311) | Waterproof ultrasonic sensor, 3–450 cm, UART 9600 baud, 3.3–5 V, 60° beam |
| DFRobot **Gravity Waterproof DS18B20 Kit** (KIT0021) | DFR0198 waterproof probe + Plugable Terminal V2 adapter board (DFR0055, terminals labeled A/B/C) + 3-wire Gravity cable (FIT0011). 1-Wire temperature, 3.0–5.5 V, ±0.5 °C from −10 to +85 °C, about 90 cm probe cable. The adapter has the pull-up resistor. See [DS18B20 kit wiring](#ds18b20-kit-wiring) |
| Adafruit 3.7 V **10,050 mAh** Li-ion (#5035) | Plugs into the CX JST battery jack |
| **Orayafid 6 W** USB-C solar panel | Plugs into the CX USB-C port. Check that it measures ≤ 5.5 V in sun first |
| TICONN IP67 box, PG7/PG9/PG11 glands, desiccant | Enclosure |

## Wiring (Notecarrier CX header pins)

| From | Wire | To on CX |
| --- | --- | --- |
| A02YYUW | VCC / GND | `3V3_OUT` / `GND` |
| A02YYUW | TX (data out) | `RX` (host UART receive) |
| A02YYUW | RX (mode select) | Leave unconnected. See the [DFRobot wiki](https://wiki.dfrobot.com/_A02YYUW_Waterproof_Ultrasonic_Sensor_SKU_SEN0311) |
| DS18B20 adapter | Gravity cable, VCC (red) | `3V3_OUT` |
| DS18B20 adapter | Gravity cable, GND (black) | `GND` |
| DS18B20 adapter | Gravity cable, signal (green) | `D5` |
| Battery | JST-PH | Battery jack (check that the + marking matches the red wire) |
| Solar panel | USB-C | CX USB-C port |

The Notecard talks to the STM32 over **I2C** on the board itself, so it needs no wiring.

### Sharing 3V3_OUT and GND between both sensors

Both sensors need `3V3_OUT` and `GND`, but the CX's main header has only **one** `3V3_OUT` pin and **one** `GND` pin. So run one wire from each pin to a splice, then split it out to the two sensors:

```
CX 3V3_OUT ──1 wire──► [splice] ──► A02YYUW VCC
                                └─► DS18B20 adapter VCC (red)

CX GND     ──1 wire──► [splice] ──► A02YYUW GND
                                └─► DS18B20 adapter GND (black)
```

How to make the splice (pick one):

- **Lever connectors (easiest, recommended):** two 3-port lever connectors (for example WAGO 221-413). One holds the 3V3 wires, the other holds the GND wires. Strip about 11 mm of each wire, lift the lever, push the wire in, close the lever. They need no solder or tools, you can undo them on the bench, and they hold tight in the box.
- **Solder + heat-shrink:** twist the three wires together, solder them, and cover the joint with heat-shrink. This is the smallest option, but harder to change later.
- **Perfboard "power bus":** solder a 3V3 strip and a GND strip on a small piece of perfboard. This is a good choice if you end up adding the extra 4.7 kΩ pull-up resistor, since it can sit on the same board.

Tips:

- **Use a different wire color for each job:** red for 3V3, black for GND. Wrap a piece of tape on the 3V3 splice so it can't be confused with GND.
- **Don't push two wires into one header socket.** They work loose, especially when the box gets bumped during install.
- **Don't use `VIO` or `VMAIN` as a second power pin.** `VMAIN` is an output from the battery charger (see [power rules](#power-rules)). `VIO` on the AUX header is always on, so the firmware couldn't turn the sensors off to save battery. The AUX header *does* have a spare `GND`, but using the splice for both wires is simpler.
- **Power budget:** the two sensors together draw well under 20 mA. That is a small load for `3V3_OUT`, so sharing it is fine.

**`3V3_OUT` is switched.** The STM32 can turn `3V3_OUT` on and off with its `ENABLE_3V3` (`PH0`) pin (see the [CX v1.7 datasheet](https://dev.blues.io/datasheets/notecarrier-datasheet/notecarrier-cx-v1-7/#notecarrier-cx-dual-16-pin-headers)). The STM32duino Cygnet core turns it **on** at startup (`initVariant()` in `variant_CYGNET.cpp`), so the test sketches don't need to do anything. Later, the main firmware can turn it off between readings to save battery. Both sensors then lose power together, so wake them up and wait before reading.

### DS18B20 kit wiring

The kit has two connections: **probe → adapter board**, then **adapter board → Notecarrier CX**.

```
DS18B20 probe ──3 wires──► adapter terminals A/B/C ──Gravity cable──► CX: D5 / 3V3_OUT / GND
                           (jumper on "Pull up")
```

**1. Probe wires into the adapter's gray push terminals.** Press a terminal's gray tab down, push the bare wire into the lower hole, and let go. The letters are printed under the terminals:

| Terminal | Meaning | Probe wire |
| --- | --- | --- |
| **A** | Data signal | the data wire (see [wire colors](#ds18b20-wire-colors)) |
| **B** | VIN (power) | red |
| **C** | GND | the ground wire |

**2. Set the jumper to "Pull up".** The small 2-position jumper next to the terminals is labeled *Pull down* (top) and *Pull up* (bottom). 1-Wire needs a pull-**up**, so the jumper cap must be on **Pull up**. On *Pull down*, or with no cap, the sensor won't be found and the code will read −127 °C.

**3. Adapter to the CX with the 3-wire Gravity cable.** Plug the cable into the white connector on the adapter, then wire the other end: red to `3V3_OUT`, black to `GND`, green (signal) to `D5`. TODO(verify): the cable colors match these pins on our cable, and check whether its far end fits the CX header or needs jumper wires.

**Why 3.3 V is OK:** the adapter is rated "+5 V", but it's only terminals, a jumper and resistors with no chips on it, so it works the same at 3.3 V. The probe itself is rated 3.0–5.5 V.

**About the pull-up value:** DFRobot says the adapter's pull-up is 10 kΩ. The DS18B20 usually uses 4.7 kΩ, but 10 kΩ is normally fine for one sensor on a cable this short. If readings are flaky (−127 °C, or a stuck 85 °C), add a 4.7 kΩ resistor from `D5` to `3V3_OUT` *as well*. Together with the 10 kΩ, that gives about 3.2 kΩ, which is a strong, safe pull-up.

### DS18B20 wire colors

DFRobot ships the DFR0198 probe with two different color codes, so look at your probe before putting it in the terminals:

| Your probe's wires | VCC | GND | Data |
| --- | --- | --- | --- |
| Red, black, yellow (Type A) | red | black | **yellow** |
| Red, yellow, green (Type B) | red | **yellow** | **green** |

Simple rule: **if there is a green wire, green is data.** Otherwise, yellow is data. Red is always VCC, and the wire that's left is ground.

The rule matters because on a Type B probe, yellow is *ground*, not data. (DFRobot's kit wiki lists Type B as red, black, green instead. The rule still works for that.) TODO(verify): write down which type our probe is.

## Power rules

- Never feed power into the `VMAIN` pin. It's an output.
- The `VBAT` pin must stay ≤ 4.2 V. Just use the JST jack.
- Unplug the solar panel before connecting a laptop to USB-C, because they share the port.

## Board switches and buttons

- **DIP switch next to USB-C:** `HST` connects USB to the STM32 (for flashing and serial debug). `NC` connects USB to the Notecard instead.
- **`BOOT` + `RST`:** used to put the STM32 into its bootloader for flashing. See [developer-setup.md](developer-setup.md#5-flash-over-usb-c-dfu).

## References

- Notecarrier CX quickstart: <https://dev.blues.io/quickstart/notecarrier-cx-quickstart/>
- Notecarrier CX datasheet: <https://dev.blues.io/datasheets/notecarrier-datasheet/notecarrier-cx-v1-7/>
- A02YYUW wiki: <https://wiki.dfrobot.com/_A02YYUW_Waterproof_Ultrasonic_Sensor_SKU_SEN0311>
- DS18B20 probe (DFR0198) wiki: <https://wiki.dfrobot.com/Waterproof_DS18B20_Digital_Temperature_Sensor__SKU_DFR0198_>
- DS18B20 kit with adapter (KIT0021) wiki: <https://wiki.dfrobot.com/kit0021/>
- Terminal adapter (DFR0055) wiki, with the A/B/C pinout picture: <https://wiki.dfrobot.com/dfr0055/>
