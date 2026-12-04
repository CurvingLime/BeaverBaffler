# Testing and field install

## Bench tests (before going to the dam)

For tests 2–5, use the bench settings in `config.h`: `USE_PERIODIC_SYNC false`, `USE_DEEP_SLEEP false`, `SAMPLE_INTERVAL_MIN 1` and `SYNC_INTERVAL_MIN 5`. The defaults in `config.example.h` are the settings for the dam.

1. **Sensor:** flash [`firmware/tests/ultrasonic_test`](../firmware/tests/ultrasonic_test/ultrasonic_test.ino) to print raw distances. Hold a book at known distances (30, 100, 200 cm) and check within ±2 cm.
2. **Bucket test:** sensor over a tote of water. On first boot the main program calibrates: the water level you start with counts as "the crest" (level 0). Add or remove water and check that `level_cm` changes by the same amount as a ruler shows.
3. **Temperature:** flash [`firmware/tests/temperature_test`](../firmware/tests/temperature_test/temperature_test.ino) to print the DS18B20 reading every 2 seconds. Room air should read about 18–25 °C. Hold the tip in your hand and it should climb. In a cup of ice water (stirred, wait 1 minute), it should read 0 °C ± 0.5 °C. If it can't find the probe, it prints a wiring checklist.
4. **Notehub:** confirm `data.qo` events arrive in the Notehub project. See [notehub.md](notehub.md#6-check-that-it-worked).
5. **Battery:** confirm the `vbat` field looks sane (3.5–4.2 V).
6. **Power saving:** set `USE_DEEP_SLEEP true` and `USE_PERIODIC_SYNC true` (the defaults), flash, and check that readings still arrive in Notehub every `SAMPLE_INTERVAL_MIN` with no `err`. If the distance fails after the sensors wake up, make `SENSOR_WARMUP_MS` longer in `beaver_baffler.ino`.
7. **Over-the-air update:** change something you can see (for example the welcome message in `setup()`), build and send it from Notehub ([developer-setup.md](developer-setup.md#9-over-the-air-update)), and check the Host Firmware tab says **Completed** and the serial monitor shows the change.
8. **Calibrate from Notehub:** with the bucket at a new level, send a `calibrate.qi` Note (see [Crest calibration](software.md#crest-calibration)) and check that a new `cal.qo` event shows up and `level_cm` goes back to about 0.
9. **Solar (optional):** measure the panel's USB-C output in full sun (≤ 5.5 V), plug it in and watch `vbat` rise.

## Field install checklist

- [ ] City approval and mounting location confirmed
- [ ] Bench tests 1–8 passed
- [ ] `config.h` set to field values (the defaults in `config.example.h`): `USE_PERIODIC_SYNC true`, `USE_DEEP_SLEEP true`, `POWER_OFF_SENSORS true`, `SAMPLE_INTERVAL_MIN 15`, `SYNC_INTERVAL_MIN 60`
- [ ] Old crest calibration from bench testing cleared (see [Crest calibration](software.md#crest-calibration)): `{"req":"env.default","name":"crest_cm"}` in the Notecard terminal, and no `crest_cm` left in Notehub
- [ ] Box powered up for the first time at the dam **while the water is exactly at the crest**, and the `cal.qo` event checked in Notehub
- [ ] Sensor pointing straight down, with a clear 60° cone (about 1.15 m wide at 1 m height) and no walls, sticks or plants inside it
- [ ] At least 30 cm between the sensor and the highest expected water
- [ ] Glands facing down, drip loops, desiccant in the box, box above the flood line
- [ ] Panel facing south at about 40° tilt
- [ ] Staff gauge photographed at install
- [ ] Box labeled with "Beacon Hill MS FLL science project" and a city contact
