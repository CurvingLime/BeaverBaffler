# Software (firmware and cloud)

How the firmware works and how the data gets to the dashboard.

## What the firmware does

Every 15 minutes the board:

1. Takes about 10 distance readings and keeps the **median**.
2. Reads the water temperature and battery voltage.
3. Works out the water level: **level above dam crest (cm) = `SENSOR_TO_CREST_CM` − measured distance (cm)**. A negative value means the water is below the crest.
4. Queues a Note. The Notecard uploads the queue about once an hour.
5. If the level is past the alert threshold, sends an alert Note right away.

## Code files

| File | Job |
| --- | --- |
| `beaver_baffler.ino` | `setup()`/`loop()`: schedule, read, decide, send |
| `config.example.h` | Settings template. Copy to `config.h` (gitignored) |
| `notecard_manager.h/.cpp` | **All** Notecard code lives here |
| `level_sensor.h/.cpp` | A02YYUW UART parsing + median filter |
| `temp_sensor.h/.cpp` | DS18B20 via OneWire/DallasTemperature |

## Distance sensor: A02YYUW (UART, 9600 8N1)

- The sensor streams 4-byte frames: `0xFF, DATA_H, DATA_L, SUM`.
  - `distance_mm = DATA_H * 256 + DATA_L`
  - The frame is valid only if `SUM == (0xFF + DATA_H + DATA_L) & 0xFF`.
- Read about 10 valid frames over about 2 s and use the **median**, which rejects ripples and leaves.
- Treat readings outside 30–450 cm as invalid. If there are no valid readings, send the Note with `dist_cm` missing or `-1` and `err:1`.
- **Serial port:** the sensor goes to the CX header `RX`/`TX`. Check which `HardwareSerial` object maps to those pins in the STM32duino **Cygnet** variant (`variant_CYGNET.h`). It's probably `Serial1`, but confirm. `Serial` is USB CDC (debug).

## Temperature: DS18B20

- On pin `D5`, using OneWire + DallasTemperature, in °C.
- Optional speed-of-sound correction (stretch goal): sound travels at about `331.3 + 0.606 × T(°C)` m/s. Scale the distance by `c(T) / c(T_assumed)`. Find out what temperature the sensor assumes before using this.

## Notecard (via note-arduino, I2C)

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

## Cloud setup

1. **Notehub** (notehub.io): create a project to get the Product UID, and claim the device.
2. **Route** to a dashboard (Datacake or Ubidots have Blues integrations) or a Google Sheet. Chart `level_cm`, `temp_c` and `vbat`.
3. **Alerts:** set up email/text rules in the dashboard tool on `alert.qo` events.

## Power plan (do this last)

1. Get everything working first, with the board awake and `continuous` mode.
2. Then switch to `periodic` mode.
3. Then add STM32 deep sleep between samples (STM32duino Low Power).
4. Then power the sensor only while reading, from a spare GPIO or a load switch. The A02YYUW draws about 8 mA when powered, which is the biggest drain if left on.

Targets: about **600 mAh/day** when simple and awake (about 2 weeks on 10 Ah), and about **70 mAh/day** when optimized (months). Solar covers either.

## References

- Notecard API: <https://dev.blues.io/api-reference/notecard-api/introduction/>
- note-arduino: <https://github.com/blues/note-arduino>
