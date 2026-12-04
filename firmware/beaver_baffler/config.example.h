// config.example.h
//
// Settings for the Beaver Baffler.
//
// HOW TO USE: copy this file to "config.h" in the same folder, then change
// the values in config.h. config.h is NOT saved to git (it's in .gitignore),
// so your real Product UID stays private.
//
// The values here are the ones the box uses AT THE DAM. For testing at your
// desk, change the settings marked "Bench testing" in the tables below, so
// the Serial Monitor keeps working and you don't wait an hour for data.
//
// When you add a new setting, add it here too, so everyone gets it.

#ifndef CONFIG_H
#define CONFIG_H

// ---------------------------------------------------------------------------
// Notehub
// ---------------------------------------------------------------------------

// From notehub.io -> your project. Looks like "com.gmail.someone:beaverbaffler".
// Leave it empty ("") only for a compile test: the data won't reach Notehub.
#define PRODUCT_UID ""

// ---------------------------------------------------------------------------
// The dam
//
// There is no crest setting here: the box measures it by itself on its
// first boot (with the water exactly at the crest) and saves it in the
// Notecard. To change it later, set "crest_cm" in Notehub.
// See docs/software.md, "Crest calibration".
// ---------------------------------------------------------------------------

// Send an alert when the water is this many cm ABOVE the crest.
// Agree this number with the city.
#define ALERT_LEVEL_CM 10.0

// After an alert, the water must drop this many cm below ALERT_LEVEL_CM
// before we are allowed to alert again. This stops a ripple from sending
// dozens of alerts when the water sits right at the line.
#define ALERT_RESET_CM 5.0

// ---------------------------------------------------------------------------
// Timing
//
//                      Bench testing     At the dam
//   SAMPLE_INTERVAL_MIN       1               15
//   SYNC_INTERVAL_MIN         5               60
//   INBOUND_SYNC_MIN         60              720
//   USE_PERIODIC_SYNC       false            true
//
// See docs/software.md, "Timing", for why we picked these.
// ---------------------------------------------------------------------------

// How often to measure the water (minutes).
#define SAMPLE_INTERVAL_MIN 15

// How often the Notecard uploads the saved readings to the cloud (minutes).
// Alerts don't wait for this: they go out right away.
#define SYNC_INTERVAL_MIN 60

// How often the Notecard checks the cloud for messages TO the device (minutes).
#define INBOUND_SYNC_MIN 720

// false = "continuous" mode: the cellular connection stays on. Easy to debug
//         on the bench, but uses much more battery.
// true  = "periodic" mode: the Notecard only connects when it has to upload.
//         Use this at the dam.
#define USE_PERIODIC_SYNC true

// ---------------------------------------------------------------------------
// Saving power
//
//                      Bench testing     At the dam
//   USE_DEEP_SLEEP          false            true
//   POWER_OFF_SENSORS       true             true
//
// See docs/software.md, "Saving power".
// ---------------------------------------------------------------------------

// true  = the STM32 goes into deep sleep between readings. Saves the most
//         battery, but the USB serial monitor stops after the first reading.
// false = the STM32 stays awake and waits. Use this while debugging.
#define USE_DEEP_SLEEP true

// true  = switch the sensors' power (3V3_OUT) off between readings, and on
//         again a couple of seconds before each reading.
// false = keep the sensors on all the time. Try this if readings fail
//         after the sensors wake up.
#define POWER_OFF_SENSORS true

// ---------------------------------------------------------------------------
// Battery
// ---------------------------------------------------------------------------

// true if the LiPo battery is plugged into the JST jack.
// false if the board only runs from USB (on the bench), so we don't send a
// battery voltage that is really the USB charger's voltage.
#define BATTERY_CONNECTED true

// ---------------------------------------------------------------------------
// Debugging
// ---------------------------------------------------------------------------

// true = print every Notecard request and response to the serial monitor.
// Very useful while testing. It doesn't change what gets sent to the cloud.
#define SHOW_NOTECARD_TRAFFIC true

#endif  // CONFIG_H
