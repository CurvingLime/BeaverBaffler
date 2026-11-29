# Testing and field install

## Bench tests (before going to the dam)

1. **Sensor:** flash [`firmware/tests/ultrasonic_test`](../firmware/tests/ultrasonic_test/ultrasonic_test.ino) to print raw distances. Hold a book at known distances (30, 100, 200 cm) and check within ±2 cm.
2. **Bucket test:** sensor over a tote of water. Add or remove water and compare the level against a ruler.
3. **Notehub:** confirm `data.qo` events arrive in the Notehub project.
4. **Battery:** confirm the `vbat` field looks sane (3.5–4.2 V).
5. **Solar (optional):** measure the panel's USB-C output in full sun (≤ 5.5 V), plug it in and watch `vbat` rise.

## Field install checklist

- [ ] City approval and mounting location confirmed
- [ ] Bench tests 1–4 passed
- [ ] `SENSOR_TO_CREST_CM` measured with a tape at install and flashed
- [ ] Sensor pointing straight down, with a clear 60° cone (about 1.15 m wide at 1 m height) and no walls, sticks or plants inside it
- [ ] At least 30 cm between the sensor and the highest expected water
- [ ] Glands facing down, drip loops, desiccant in the box, box above the flood line
- [ ] Panel facing south at about 40° tilt
- [ ] Staff gauge photographed at install
- [ ] Box labeled with "Beacon Hill MS FLL science project" and a city contact
