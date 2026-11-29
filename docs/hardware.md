# Hardware (physical setup)

## Parts

| Part | Notes |
| --- | --- |
| Blues **Solution Kit** for Cell+WiFi | Notecard Cell+WiFi + **Notecarrier CX**, which has an onboard STM32L433CC host MCU, the same chip as the Blues Cygnet |
| DFRobot **A02YYUW** (SEN0311) | Waterproof ultrasonic sensor, 3–450 cm, UART 9600 baud, 3.3–5 V, 60° beam |
| Adafruit **DS18B20** waterproof probe (#381) | 1-Wire temperature, needs a 4.7 kΩ pull-up to 3V3 |
| Adafruit 3.7 V **10,050 mAh** Li-ion (#5035) | Plugs into the CX JST battery jack |
| **Orayafid 6 W** USB-C solar panel | Plugs into the CX USB-C port. Check that it measures ≤ 5.5 V in sun first |
| TICONN IP67 box, PG7/PG9/PG11 glands, desiccant | Enclosure |

## Wiring (Notecarrier CX header pins)

| From | Wire | To on CX |
| --- | --- | --- |
| A02YYUW | VCC / GND | `3V3_OUT` / `GND` |
| A02YYUW | TX (data out) | `RX` (host UART receive) |
| A02YYUW | RX (mode select) | Leave unconnected. See the [DFRobot wiki](https://wiki.dfrobot.com/_A02YYUW_Waterproof_Ultrasonic_Sensor_SKU_SEN0311) |
| DS18B20 | red / black | `3V3_OUT` / `GND` |
| DS18B20 | yellow (data) | `D5`, plus a 4.7 kΩ resistor from `D5` to `3V3_OUT` |
| Battery | JST-PH | Battery jack (check that the + marking matches the red wire) |
| Solar panel | USB-C | CX USB-C port |

The Notecard talks to the STM32 over **I2C** on the board itself, so it needs no wiring.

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
