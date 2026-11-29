# Beaver Baffler Water-Level Monitor

FLL innovation project, **Programming Penguins**, 2026 season.

This is a solar-powered cellular sensor that measures the water level behind a man-made dam where a beaver dam is pushing the water too high. It reports every 15 minutes to a cloud dashboard, and the city and the team can get alerts when the water nears the top of the dam.

> **For Claude Code / AI assistants:** read this whole file before writing code. The **Notes for AI assistants** section at the bottom has the project rules. The team are middle schoolers, so keep code simple and well commented.

---

## 1. How it works

```
A02YYUW ultrasonic ──UART──┐
DS18B20 temp probe ─1-Wire─┤
                           ├─► Notecarrier CX (STM32L433 runs this firmware)
10,050 mAh LiPo ───JST─────┤        │ I2C
Orayafid 5 V USB-C panel ──┘        ▼
                              Notecard Cell+WiFi ──cellular──► Notehub ──route──► Dashboard + alerts
```

- The sensor is mounted above open water, pointing straight down, and measures the distance to the water surface.
- **Level above dam crest (cm) = `SENSOR_TO_CREST_CM` − measured distance (cm).** A negative value means the water is below the crest.
- Every 15 minutes the firmware wakes, takes a median of about 10 readings, reads the temperature and battery voltage, and queues a Note. The Notecard uploads the queue about once an hour.
- If the level passes the alert threshold, the firmware sends an alert Note that syncs immediately.

## 2. Hardware

| Part | Notes |
| --- | --- |
| Blues **Solution Kit** for Cell+WiFi | Notecard Cell+WiFi + **Notecarrier CX**, which has an onboard STM32L433CC host MCU, the same chip as the Blues Cygnet |
| DFRobot **A02YYUW** (SEN0311) | Waterproof ultrasonic sensor, 3–450 cm, UART 9600 baud, 3.3–5 V, 60° beam |
| Adafruit **DS18B20** waterproof probe (#381) | 1-Wire temperature, needs a 4.7 kΩ pull-up to 3V3 |
| Adafruit 3.7 V **10,050 mAh** Li-ion (#5035) | Plugs into the CX JST battery jack |
| **Orayafid 6 W** USB-C solar panel | Plugs into the CX USB-C port. Check that it measures ≤ 5.5 V in sun first |
| TICONN IP67 box, PG7/PG9/PG11 glands, desiccant | Enclosure |

### Wiring (Notecarrier CX header pins)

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

**Power rules:** never feed power into the `VMAIN` pin (it's an output). The `VBAT` pin must stay ≤ 4.2 V; just use the JST jack. Unplug the solar panel before connecting a laptop to USB-C, because they share the port.

---

## 3. Development environment setup

The project builds with the **Arduino CLI** and the **STM32duino** core. The Arduino IDE 2 works too; both are described below.

### 3.1 Install tools

**macOS (Homebrew):**

```bash
brew install arduino-cli
```

**Windows:** `winget install ArduinoSA.CLI`, or download from <https://arduino.github.io/arduino-cli/latest/installation/>.

**Linux:** follow the install script at the link above.

**STM32 flashing tools (required to upload):** install **STM32CubeCLT** from ST
(<https://www.st.com/en/development-tools/stm32cubeclt.html>). It provides `STM32_Programmer_CLI`, which the STM32duino core uses for both DFU (USB) and SWD uploads. Make sure `STM32_Programmer_CLI` is on your `PATH`:

```bash
STM32_Programmer_CLI --version
```

### 3.2 Install the board core and libraries

```bash
arduino-cli config init   # only the first time
arduino-cli config add board_manager.additional_urls \
  https://github.com/stm32duino/BoardManagerFiles/raw/main/package_stmicroelectronics_index.json
arduino-cli core update-index
arduino-cli core install STMicroelectronics:stm32      # needs version 2.9.0 or newer

arduino-cli lib install "Blues Wireless Notecard"      # note-arduino
arduino-cli lib install "OneWire"
arduino-cli lib install "DallasTemperature"
# Later, for deep sleep:
# arduino-cli lib install "STM32duino Low Power"
```

Check it:

```bash
arduino-cli core list          # STMicroelectronics:stm32 >= 2.9.0
arduino-cli lib list           # Blues Wireless Notecard, OneWire, DallasTemperature
```

### 3.3 Arduino IDE 2 (alternative for students)

1. **Settings → Additional boards manager URLs:** add the STM32duino URL above.
2. **Boards Manager:** install *STM32 MCU based boards*.
3. **Library Manager:** install *Blues Wireless Notecard*, *OneWire* and *DallasTemperature*.
4. **Tools → Board → STM32 MCU based boards → Blues boards**, then **Board part number → Cygnet**. The CX uses the same chip as the Cygnet.
5. **Tools → USB support → CDC (generic 'Serial' supersede U(S)ART)**.
6. **Tools → Upload method → STM32CubeProgrammer (DFU)**, or **(SWD)** with an STLINK.

### 3.4 Secrets / config

Copy the example config and fill in the Notehub Product UID:

```bash
cp firmware/beaver_baffler/config.example.h firmware/beaver_baffler/config.h
```

`config.h` is in `.gitignore` and must never be committed.

| Setting | Meaning |
| --- | --- |
| `PRODUCT_UID` | From notehub.io → your project, e.g. `com.gmail.someone:beaver_baffler` |
| `SENSOR_TO_CREST_CM` | Tape-measured at install: sensor face down to the dam crest |
| `ALERT_LEVEL_CM` | Level above the crest that triggers an alert (agree it with the city) |
| `SAMPLE_INTERVAL_MIN` | Default `15` |

---

## 4. Build, flash, monitor

**Board FQBN** (used by every command):

```bash
export FQBN="STMicroelectronics:stm32:Blues:pnum=CYGNET,usb=CDCgen,upload_method=dfuMethod"
# Using an STLINK-V3MINI instead? Use upload_method=swdMethod
```

### Build (compile only, no hardware needed)

```bash
arduino-cli compile --fqbn "$FQBN" firmware/beaver_baffler
```

### Flash over USB-C (DFU)

1. Set the **DIP switch next to the CX's USB-C port to `HST`**. In the `NC` position, USB goes to the Notecard instead of the STM32, and no DFU device appears.
2. Unplug the solar panel and connect USB-C to the computer.
3. Enter the bootloader: **hold `BOOT`, press and release `RST`, release `BOOT`**. Repeat this before every upload.
4. Upload:

```bash
arduino-cli upload --fqbn "$FQBN" firmware/beaver_baffler
```

If the CLI asks for a port, run `arduino-cli board list` and add `-p <port>`.

### Serial monitor (debug output)

After upload, press `RST`. Then:

```bash
arduino-cli board list                                  # find the port, e.g. /dev/cu.usbmodem*
arduino-cli monitor -p <port> -c baudrate=115200
```

### Talking to the Notecard directly (optional)

Flip the DIP switch to `NC` and USB-C connects to the Notecard instead. Use the in-browser terminal at <https://dev.blues.io/terminal> to send JSON requests like `{"req":"card.version"}`. Flip it back to `HST` to flash the STM32.

### Bench tests before field install

1. **Sensor:** print raw distances. Hold a book at known distances (30, 100, 200 cm) and check within ±2 cm.
2. **Bucket test:** sensor over a tote of water. Add or remove water and compare the level against a ruler.
3. **Notehub:** confirm `data.qo` events arrive in the Notehub project.
4. **Battery:** confirm the `vbat` field looks sane (3.5–4.2 V).
5. **Solar (optional):** measure the panel's USB-C output in full sun (≤ 5.5 V), plug it in and watch `vbat` rise.

---

## 5. Repository layout

```
.
├── README.md
├── .gitignore                 # includes firmware/**/config.h, build/
├── .github/workflows/build.yml  # CI: arduino-cli compile on every push
├── firmware/
│   └── beaver_baffler/
│       ├── beaver_baffler.ino   # setup()/loop(): schedule, read, decide, send
│       ├── config.example.h     # copy to config.h (gitignored)
│       ├── notecard_manager.h/.cpp  # ALL Notecard code lives here
│       ├── level_sensor.h/.cpp      # A02YYUW UART parsing + median filter
│       └── temp_sensor.h/.cpp       # DS18B20 via OneWire/DallasTemperature
└── docs/                       # photos, wiring pictures, judging notes
```

### Suggested CI (`.github/workflows/build.yml`)

```yaml
name: build
on: [push, pull_request]
jobs:
  compile:
    runs-on: ubuntu-latest
    steps:
      - uses: actions/checkout@v4
      - uses: arduino/setup-arduino-cli@v2
      - run: |
          arduino-cli config init
          arduino-cli config add board_manager.additional_urls https://github.com/stm32duino/BoardManagerFiles/raw/main/package_stmicroelectronics_index.json
          arduino-cli core update-index
          arduino-cli core install STMicroelectronics:stm32
          arduino-cli lib install "Blues Wireless Notecard" "OneWire" "DallasTemperature"
          cp firmware/beaver_baffler/config.example.h firmware/beaver_baffler/config.h
          arduino-cli compile --fqbn "STMicroelectronics:stm32:Blues:pnum=CYGNET,usb=CDCgen" firmware/beaver_baffler
```

---

## 6. Firmware design

### Sensor: A02YYUW (UART, 9600 8N1)

- The sensor streams 4-byte frames: `0xFF, DATA_H, DATA_L, SUM`.
  - `distance_mm = DATA_H * 256 + DATA_L`
  - The frame is valid only if `SUM == (0xFF + DATA_H + DATA_L) & 0xFF`.
- Read about 10 valid frames over about 2 s and use the **median**, which rejects ripples and leaves.
- Treat readings outside 30–450 cm as invalid. If there are no valid readings, send the Note with `dist_cm` missing or `-1` and `err:1`.
- **Serial port:** the sensor goes to the CX header `RX`/`TX`. Check which `HardwareSerial` object maps to those pins in the STM32duino **Cygnet** variant (`variant_CYGNET.h`). It's probably `Serial1`, but confirm. `Serial` is USB CDC (debug).

### Temperature: DS18B20

- On pin `D5`, using OneWire + DallasTemperature, in °C.
- Optional speed-of-sound correction (stretch goal): sound travels at about `331.3 + 0.606 × T(°C)` m/s. Scale the distance by `c(T) / c(T_assumed)`. Find out what temperature the sensor assumes before using this.

### Notecard (via note-arduino, I2C)

- **Init (`hub.set`):** `product` = `PRODUCT_UID`.
  - During development, use `mode:"continuous"` for easy debugging.
  - For the field, use `mode:"periodic"`, `outbound:60` (minutes), `inbound:720`.
- The **first** request after boot uses `sendRequestWithRetry()`, which covers a cold-boot race.
- **Templates** (`note.template`): create one for each Notefile before adding Notes.
  - `data.qo`: `{ "level_cm": 14.1, "dist_cm": 14.1, "temp_c": 14.1, "vbat": 14.1, "err": 11 }`
  - `alert.qo`: `{ "level_cm": 14.1, "threshold_cm": 14.1 }`
- **Every sample:** `note.add` to `data.qo`.
- **Battery voltage:** use the `card.voltage` request.
- **Alert:** when `level_cm >= ALERT_LEVEL_CM`, `note.add` to `alert.qo` with `"sync": true`. Don't re-alert until the level has dropped at least 5 cm below the threshold (hysteresis), so it doesn't spam.
- **Time and location:** the Notecard adds timestamps automatically, so no RTC code is needed.

### Cloud

- **Notehub** (notehub.io): create a project to get the Product UID, and claim the device.
- **Route** to a dashboard (Datacake or Ubidots have Blues integrations) or a Google Sheet. Chart `level_cm`, `temp_c` and `vbat`.
- **Alerts:** set up email/text rules in the dashboard tool on `alert.qo` events.

### Power plan (do this last)

1. Get everything working first, with the board awake and `continuous` mode.
2. Then switch to `periodic` mode.
3. Then add STM32 deep sleep between samples (STM32duino Low Power).
4. Then power the sensor only while reading, from a spare GPIO or a load switch. The A02YYUW draws about 8 mA when powered, which is the biggest drain if left on.

Targets: about **600 mAh/day** when simple and awake (about 2 weeks on 10 Ah), and about **70 mAh/day** when optimized (months). Solar covers either.

---

## 7. Field install checklist

- [ ] City approval and mounting location confirmed
- [ ] Bench tests 1–4 passed
- [ ] `SENSOR_TO_CREST_CM` measured with a tape at install and flashed
- [ ] Sensor pointing straight down, with a clear 60° cone (about 1.15 m wide at 1 m height) and no walls, sticks or plants inside it
- [ ] At least 30 cm between the sensor and the highest expected water
- [ ] Glands facing down, drip loops, desiccant in the box, box above the flood line
- [ ] Panel facing south at about 40° tilt
- [ ] Staff gauge photographed at install
- [ ] Box labeled with "Beacon Hill MS FLL science project" and a city contact

---

## 8. Notes for AI assistants (Claude Code)

- **Audience:** middle-school students will read and modify this code. Use short functions, descriptive names and plenty of comments that explain *why*. Avoid clever C++.
- **Keep all Notecard code in `notecard_manager.*`.** `beaver_baffler.ino` and the sensor modules must not call `notecard.*` or note-c `J*` functions directly.
- **Use Note templates** for every Notefile. Use I2C for the Notecard.
- **Validate Notecard requests** against the Notecard API (Blues docs/MCP `api_validate`) before committing.
- **Never commit `config.h`** or a real Product UID. Keep `config.example.h` up to date when adding settings.
- **Make sure it compiles** with the `arduino-cli compile` command in section 4 before saying a change is done.
- **Don't change power-related behavior** (sleep, sync mode, sensor power switching) unless asked. It is a deliberate final step.
- **Hardware facts not to "fix":**
  - The board is a Notecarrier CX, built as the `Cygnet` part number.
  - The sensor runs at 9600 baud.
  - The DS18B20 is on `D5`.
  - The battery goes in the JST jack.
  - Nothing feeds `VMAIN`.
- **If something is uncertain** (pin mapping, serial object name), check the STM32duino Cygnet variant files or the Blues docs (<https://dev.blues.io>) rather than guessing, and write a `TODO(verify)` comment.

## References

- Notecarrier CX quickstart: <https://dev.blues.io/quickstart/notecarrier-cx-quickstart/>
- Notecarrier CX datasheet: <https://dev.blues.io/datasheets/notecarrier-datasheet/notecarrier-cx-v1-7/>
- note-arduino: <https://github.com/blues/note-arduino>
- Notecard API: <https://dev.blues.io/api-reference/notecard-api/introduction/>
- A02YYUW wiki: <https://wiki.dfrobot.com/_A02YYUW_Waterproof_Ultrasonic_Sensor_SKU_SEN0311>
- STM32duino core: <https://github.com/stm32duino/Arduino_Core_STM32>
