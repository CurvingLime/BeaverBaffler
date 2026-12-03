# Software (firmware and cloud)

How the firmware works and how the data gets to the dashboard.

## What the firmware does

The program has three steps: **get** the data, **save** it, **send** it.

Every 15 minutes (`SAMPLE_INTERVAL_MIN`), and once right after power-up, the board:

1. **Gets** the data:
   - Takes about 10 distance readings and keeps the **median**.
   - Works out the water level: **level above dam crest (cm) = crest distance − measured distance (cm)**. A negative value means the water is below the crest. The crest distance is measured automatically (see [Crest calibration](#crest-calibration)).
   - Reads the water temperature.
   - Reads the battery voltage, if `BATTERY_CONNECTED` is `true`.
2. **Saves** it: adds a Note to `data.qo`. The Notecard stores it in its own flash memory, so it's safe even when there's no cell signal.
3. **Sends** it: the Notecard uploads all saved Notes by itself every `SYNC_INTERVAL_MIN` minutes (60). The STM32 doesn't have to do anything.
4. If the level is past the alert threshold, sends an alert Note right away.

## Timing

| What | Bench testing | At the dam | Why |
| --- | --- | --- | --- |
| Measure (`SAMPLE_INTERVAL_MIN`) | 1 min | **15 min** | Water behind a dam rises over hours, not seconds. 15 minutes still catches a fast rise from a storm, and gives 96 readings a day for nice graphs. Measuring is cheap: the sensors only take about 3 s. |
| Upload (`SYNC_INTERVAL_MIN`) | 5 min | **60 min** | Turning on the cell radio is the biggest battery cost. Saving 4 readings and sending them together uses roughly a quarter of the energy of sending each one. The dashboard is never more than an hour behind. |
| Alerts | right away | **right away** | An alert uses `"sync": true`, so it doesn't wait for the hourly upload. |
| Check for cloud messages (`INBOUND_SYNC_MIN`) | 60 min | **720 min** (12 h) | Nothing sends commands to the device yet, so twice a day is enough. |
| Sync mode (`USE_PERIODIC_SYNC`) | `false` (continuous) | **`true`** (periodic) | Continuous keeps the radio on, which is easy to debug but drains the battery. |

Ideas to try later:

- If 60 minutes feels slow, 30 minutes is a fair middle ground. Going below 15 minutes costs a lot of battery for little gain.
- The Notecard can change the upload speed based on battery voltage (`voutbound` in `hub.set`), for example every 30 min when the battery is full and every 4 h when it's low. This is part of the [power plan](#power-plan-do-this-last).

## Code files

| File | Job |
| --- | --- |
| `beaver_baffler.ino` | `setup()`/`loop()`: schedule, get, save, alert |
| `config.example.h` | Settings template. Copy to `config.h` (gitignored) |
| `water_reading.h` | The `WaterReading` struct (one set of measurements) and the error codes |
| `notecard_manager.h/.cpp` | **All** Notecard code lives here |
| `level_sensor.h/.cpp` | A02YYUW UART parsing + median filter |
| `temp_sensor.h/.cpp` | DS18B20 via OneWire/DallasTemperature |

## Distance sensor: A02YYUW (UART, 9600 8N1)

- The sensor streams 4-byte frames: `0xFF, DATA_H, DATA_L, SUM`.
  - `distance_mm = DATA_H * 256 + DATA_L`
  - The frame is valid only if `SUM == (0xFF + DATA_H + DATA_L) & 0xFF`.
- Throw away old bytes in the serial buffer first (they can be 15 minutes old), then read up to 10 valid frames in at most 3 s and use the **median**, which rejects ripples and leaves.
- Treat readings outside 30–450 cm as invalid. If fewer than 5 readings are valid, the Note leaves out `dist_cm` and `level_cm` and has `err` 1.
- **Serial port:** the sensor goes to the CX header `RX`/`TX`. Check which `HardwareSerial` object maps to those pins in the STM32duino **Cygnet** variant (`variant_CYGNET.h`). It's probably `Serial1`, but confirm. `Serial` is USB CDC (debug).

## Crest calibration

To turn "distance to the water" into "water level", the program needs the distance from the sensor down to the dam crest. It works this out by itself, so nobody has to hold a tape measure over the water.

1. **First boot:** before the first reading, the program asks the Notecard for `crest_cm`. If there is none, it assumes the water is **exactly at the crest** right now. It takes 5 distance readings 2 s apart, averages them, and that average is the crest distance. It needs at least 3 good readings, or it tries again at the next sample.
2. **Save:** it stores the value in the Notecard with `env.default` (name `crest_cm`) and adds a Note to `cal.qo` (`{ "crest_cm": 14.1 }`), so the team can see in Notehub when it calibrated and what it measured.
3. **Later boots:** `env.get crest_cm` returns the saved value, so it doesn't calibrate again. It's kept in the Notecard's flash, so a power cut or a new firmware upload doesn't lose it.
4. **From the cloud:** set an environment variable `crest_cm` (in cm, like `183.4`) on the device in Notehub. A Notehub value always wins over the device's own `env.default` value. The Notecard downloads it at its next inbound sync (`INBOUND_SYNC_MIN`), and the program checks `crest_cm` before every reading, so no reboot is needed. Values outside 30–450 cm are ignored.

Until the crest is known, Notes have `dist_cm` but no `level_cm`, and no alerts are sent.

**Start over** (for example after bench testing, or if the sensor is moved): the saved value has to be cleared, or the box will keep using it.

- Delete any `crest_cm` variable in Notehub.
- Clear the device's own value: flip the DIP switch to `NC`, open <https://dev.blues.io/terminal> and send `{"req":"env.default","name":"crest_cm"}` (no `text` deletes it). Flip the switch back to `HST`.
- Power-cycle the box **while the water is at the crest**.

## Temperature: DS18B20

- On pin `D5`, using OneWire + DallasTemperature, in °C.
- Optional speed-of-sound correction (stretch goal): sound travels at about `331.3 + 0.606 × T(°C)` m/s. Scale the distance by `c(T) / c(T_assumed)`. Find out what temperature the sensor assumes before using this.

## Notecard (via note-arduino, I2C)

- **Init (`hub.set`):** `product` = `PRODUCT_UID`, `outbound` = `SYNC_INTERVAL_MIN`, `inbound` = `INBOUND_SYNC_MIN`.
  - `USE_PERIODIC_SYNC false` sends `mode:"continuous"`, for easy debugging.
  - `USE_PERIODIC_SYNC true` sends `mode:"periodic"`, for the field.
- The **first** request after boot uses `sendRequestWithRetry()`, which covers a cold-boot race.
- **Templates** (`note.template`): create one for each Notefile before adding Notes. They are sent again on every boot, which is fine because they don't change.
  - `data.qo`: `{ "level_cm": 14.1, "dist_cm": 14.1, "temp_c": 14.1, "vbat": 14.1, "err": 11 }`
  - `alert.qo`: `{ "level_cm": 14.1, "threshold_cm": 14.1 }`
  - `cal.qo`: `{ "crest_cm": 14.1 }`
- **Every sample:** `note.add` to `data.qo`, without `sync`, so it waits for the next upload.
  - Any value that couldn't be read is **left out** of the Note.
  - `err` is a sum of flags: `1` = distance failed, `2` = temperature failed, `3` = both.
  - Templates drop fields that are exactly `0` ("omitempty"), so `err` only shows in Notehub when something went wrong. A level of exactly `0.0` cm would also be dropped, but that's very unlikely with a float.
- **Battery voltage:** the `card.voltage` request. On the CX the Notecard is powered from the charger chip's output, which follows the battery voltage when the LiPo is plugged in. With no battery (USB only) it would report the charger's voltage instead, which is why `BATTERY_CONNECTED` exists: the Notecard can't reliably tell on its own whether a battery is there. Values outside 2.5–4.5 V are not sent. A LiPo is roughly full at 4.2 V and nearly empty at 3.3 V. TODO(verify): compare with a multimeter on the battery.
- **Alert:** when `level_cm >= ALERT_LEVEL_CM`, `note.add` to `alert.qo` with `"sync": true`. Don't re-alert until the level has dropped at least `ALERT_RESET_CM` (5 cm) below the threshold (hysteresis), so it doesn't spam. If sending the alert fails, it is tried again at the next reading.
- **Time and location:** the Notecard adds timestamps automatically, so no RTC code is needed.

## Cloud setup

1. **Notehub** (notehub.io): create a project to get the Product UID. The Notecard joins the project by itself on its first sync. Step by step: [notehub.md](notehub.md).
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
