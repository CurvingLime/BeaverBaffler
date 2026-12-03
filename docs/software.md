# Software (firmware and cloud)

How the firmware works and how the data gets to the dashboard.

## What the firmware does

The program has three steps: **get** the data, **save** it, **send** it.

Every 15 minutes (`SAMPLE_INTERVAL_MIN`), and once right after power-up, the board:

1. Switches the sensors on, and checks whether Notehub asked for a new crest calibration.
2. **Gets** the data:
   - Takes about 10 distance readings and keeps the **median**.
   - Works out the water level: **level above dam crest (cm) = crest distance − measured distance (cm)**. A negative value means the water is below the crest. The crest distance is measured automatically (see [Crest calibration](#crest-calibration)).
   - Reads the water temperature.
   - Reads the battery voltage, if `BATTERY_CONNECTED` is `true`.
3. **Saves** it: adds a Note to `data.qo`. The Notecard stores it in its own flash memory, so it's safe even when there's no cell signal.
4. **Sends** it: the Notecard uploads all saved Notes by itself every `SYNC_INTERVAL_MIN` minutes (60). The STM32 doesn't have to do anything.
5. If the level is past the alert threshold, sends an alert Note right away.
6. Switches the sensors off and sleeps until the next reading (see [Saving power](#saving-power)).

## Timing

| What | Bench testing | At the dam | Why |
| --- | --- | --- | --- |
| Measure (`SAMPLE_INTERVAL_MIN`) | 1 min | **15 min** | Water behind a dam rises over hours, not seconds. 15 minutes still catches a fast rise from a storm, and gives 96 readings a day for nice graphs. Measuring is cheap: the sensors only take about 3 s. |
| Upload (`SYNC_INTERVAL_MIN`) | 5 min | **60 min** | Turning on the cell radio is the biggest battery cost. Saving 4 readings and sending them together uses roughly a quarter of the energy of sending each one. The dashboard is never more than an hour behind. |
| Alerts | right away | **right away** | An alert uses `"sync": true`, so it doesn't wait for the hourly upload. |
| Check for cloud messages (`INBOUND_SYNC_MIN`) | 60 min | **720 min** (12 h) | The only cloud messages are a new `crest_cm` or a "calibrate again" command, and those can wait. Lower it if you need them to arrive faster: each check costs a little battery. |
| Sync mode (`USE_PERIODIC_SYNC`) | `false` (continuous) | **`true`** (periodic) | Continuous keeps the radio on, which is easy to debug but drains the battery. |

Ideas to try later:

- If 60 minutes feels slow, 30 minutes is a fair middle ground. Going below 15 minutes costs a lot of battery for little gain.
- The Notecard can change the upload speed based on battery voltage (`voutbound` in `hub.set`), for example every 30 min when the battery is full and every 4 h when it's low. See [Saving power](#saving-power).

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

### Resetting the crest from Notehub

There are two ways, and neither needs the box opened.

**A. Type in the right number (best when you know it).** Find a `data.qo` event from a time when the water was exactly at the crest, and copy its `dist_cm`. Then set the device's environment variable `crest_cm` to that number in Notehub (step 4 above). This works even if the water isn't at the crest right now.

**B. Tell the box to measure again.** The box measures the crest at its next reading, the same way as on its first boot, so the water must be **exactly at the crest when that reading happens**.

1. In Notehub, delete any `crest_cm` environment variable on the device, fleet or project. A Notehub value always wins, so the new measurement would be ignored. (The serial monitor prints a warning if this happens.)
2. Go to **Devices**, select the box, and click **+ Note**.
3. Notefile: `calibrate.qi`. Body: `{"calibrate": true}`. Click **Add Note**.
4. The Notecard downloads the Note at its next inbound sync. That can take up to `INBOUND_SYNC_MIN` minutes (12 h at the dam, 1 h on the bench). TODO(verify): check whether the hourly upload brings it down sooner.
5. At the next reading after that, the program reads the Note, deletes it (so it only runs once), measures, saves the new value with `env.default` and sends a new `cal.qo` event. Check for that event in Notehub. If the measurement fails, it tries again at the next reading.

Because of the delay in step 4, option B is best on the bench, or when the water will stay at the crest for a while. A command like this uses an inbound Note (`.qi`) instead of an environment variable because it should happen once, not stay set.

**Start over by hand** (for example after bench testing, with a laptop next to the box): the saved value has to be cleared, or the box will keep using it.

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
  - `calibrate.qi` has **no** template. It comes *down* from Notehub (see [Resetting the crest from Notehub](#resetting-the-crest-from-notehub)), and the Notecard only allows templates on outbound (`.qo`) Notefiles. It answers `notefile templates are only allowed on outbound queues` if you try.
- **Before every sample:** `note.get` on `calibrate.qi` with `"delete": true`. "No Note waiting" comes back as a `{note-noexist}` error, which is the normal case, so it isn't printed.
- **Every sample:** `note.add` to `data.qo`, without `sync`, so it waits for the next upload.
  - Any value that couldn't be read is **left out** of the Note.
  - `err` is a sum of flags: `1` = distance failed, `2` = temperature failed, `3` = both.
  - Templates drop fields that are exactly `0` ("omitempty"), so `err` only shows in Notehub when something went wrong. A level of exactly `0.0` cm would also be dropped, but that's very unlikely with a float.
- **Battery voltage:** the `card.voltage` request. On the CX the Notecard is powered from the charger chip's output, which follows the battery voltage when the LiPo is plugged in. With no battery (USB only) it would report the charger's voltage instead, which is why `BATTERY_CONNECTED` exists: the Notecard can't reliably tell on its own whether a battery is there. Values outside 2.5–4.5 V are not sent. A LiPo is roughly full at 4.2 V and nearly empty at 3.3 V. TODO(verify): compare with a multimeter on the battery.
- **Alert:** when `level_cm >= ALERT_LEVEL_CM`, `note.add` to `alert.qo` with `"sync": true`. Don't re-alert until the level has dropped at least `ALERT_RESET_CM` (5 cm) below the threshold (hysteresis), so it doesn't spam. If sending the alert fails, it is tried again at the next reading.
- **Time and location:** the Notecard adds timestamps automatically, so no RTC code is needed.
- **Over-the-air updates (`card.dfu`):** sent on every boot with `"name":"stm32"`, `"on":true`, `"mode":"altdfu"`. See [Over-the-air updates](#over-the-air-updates).

## Over-the-air updates

The Notecard can install a new program on the STM32 over cellular, so the box doesn't have to come back from the dam for a fix. Blues calls this **Notecard Outboard Firmware Update**.

1. The team uploads the new program to Notehub and picks which device gets it.
2. At its next inbound sync (`INBOUND_SYNC_MIN`: up to 12 h at the dam, 1 h on the bench), the Notecard downloads it into its own memory.
3. The Notecard resets the STM32 into its built-in bootloader (the same one `BOOT` + `RST` starts), writes the new program, checks it, and restarts the board.

The STM32's own program doesn't have to help, so even a program that crashes or sleeps can be replaced. It only has to have sent `card.dfu` once to switch the feature on, which `notecardBegin()` does at every boot. The CX's STM32 is wired to the Notecard's `ALT_DFU` pins, which is why the mode is `altdfu`.

Good to know:

- **`config.h` is built into the program.** Changing a setting like `USE_DEEP_SLEEP` at the dam means sending a new program. `crest_cm` is the exception: it lives in the Notecard, so you change it in Notehub.
- **Size:** the wrapped program is about 85 KB (binpack compresses it a little). That's tiny compared to the Notecard's 500 MB of data, but downloading it uses some battery, so send updates when the battery is well charged.
- **The crest calibration survives** an update, because it's stored in the Notecard, not the STM32.
- **Try it on the bench first**, before the box is installed.

How to build and send an update: [developer-setup.md](developer-setup.md#9-over-the-air-update).

## Cloud setup

1. **Notehub** (notehub.io): create a project to get the Product UID. The Notecard joins the project by itself on its first sync. Step by step: [notehub.md](notehub.md).
2. **Route** to a dashboard (Datacake or Ubidots have Blues integrations) or a Google Sheet. Chart `level_cm`, `temp_c` and `vbat`.
3. **Alerts:** set up email/text rules in the dashboard tool on `alert.qo` events.

## Saving power

Three settings in `config.h` save battery. Get everything working first with all of them off, then turn them on one at a time.

| Setting | What it does | Why it helps |
| --- | --- | --- |
| `USE_PERIODIC_SYNC true` | The Notecard only turns on its cell radio to upload, every `SYNC_INTERVAL_MIN` | The radio is the biggest user of power when it's on |
| `POWER_OFF_SENSORS true` | `3V3_OUT` (both sensors) is switched off between readings, and switched on `SENSOR_WARMUP_MS` (2 s) before each one | The A02YYUW draws about 8 mA all the time when powered |
| `USE_DEEP_SLEEP true` | The STM32 goes into deep sleep ("STOP" mode, a few µA) between readings, using the STM32duino Low Power library | Awake and waiting, the STM32 draws several mA |

How it works:

- `3V3_OUT` is switched by the STM32's `ENABLE_3V3` pin (`PH0`). The code uses `ENABLE_3V3_REGULATOR()` and `DISABLE_3V3_REGULATOR()` from the Cygnet board files.
- The Notecard isn't powered from `3V3_OUT`, and it has its own I2C pull-ups, so switching the sensors off doesn't affect it. It keeps running and uploads on its own schedule while the STM32 sleeps.
- After switching the sensors on, the program starts their serial port and 1-Wire bus again, because a sensor that was off has forgotten everything.
- `loop()` takes a reading, then sleeps for the rest of the interval. It doesn't watch `millis()`, because `millis()` stops counting during deep sleep.
- USB doesn't survive deep sleep, so the serial monitor stops after the first reading. Use `USE_DEEP_SLEEP false` on the bench.

Ideas to try later:

- Voltage-based uploads (`voutbound` in `hub.set`): upload less often when the battery is low.
- Measure the real current with a USB power meter or multimeter and update the battery-life estimate.

Targets: about **600 mAh/day** when simple and awake (about 2 weeks on 10 Ah), and about **70 mAh/day** with all three settings on (months). Solar covers either.

## References

- Notecard API: <https://dev.blues.io/api-reference/notecard-api/introduction/>
- note-arduino: <https://github.com/blues/note-arduino>
