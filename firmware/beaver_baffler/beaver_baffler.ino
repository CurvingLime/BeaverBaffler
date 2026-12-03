// beaver_baffler.ino
//
// Beaver Baffler water-level monitor - main program.
// FLL innovation project, Programming Penguins.
//
// Every SAMPLE_INTERVAL_MIN minutes this program does three steps:
//
//   1. GET the data:   water distance (ultrasonic), water temperature
//                      (DS18B20) and battery voltage (from the Notecard).
//   2. SAVE the data:  hand it to the Notecard, which stores it in its own
//                      memory. It stays safe even if there's no cell signal.
//   3. SEND the data:  the Notecard uploads everything it saved to the cloud
//                      every SYNC_INTERVAL_MIN minutes, all by itself.
//                      High-water alerts are sent right away instead.
//
// Between readings it saves battery: the sensors are switched off, and
// (if USE_DEEP_SLEEP is true) the STM32 goes into deep sleep.
//
// The settings (timing, alert level, Product UID) are in config.h.
// Copy config.example.h to config.h first. See docs/software.md.

#include <STM32LowPower.h>   // "STM32duino Low Power" library: deep sleep
#include "config.h"
#include "water_reading.h"
#include "level_sensor.h"
#include "temp_sensor.h"
#include "notecard_manager.h"

// "Serial" is the USB cable to the computer (for printing messages).
#define DEBUG_SERIAL Serial
const long DEBUG_BAUD = 115200;

// How long to wait for the serial monitor to open before starting anyway.
const unsigned long SERIAL_WAIT_MS = 5000;

// A LiPo battery is always between about 3.0 V (empty) and 4.2 V (full).
// A reading outside this range means something is wrong, so we don't send it.
const float MIN_BATTERY_VOLTS = 2.5;
const float MAX_BATTERY_VOLTS = 4.5;

// Minutes -> milliseconds, because millis() counts in milliseconds.
const unsigned long SAMPLE_INTERVAL_MS = (unsigned long)SAMPLE_INTERVAL_MIN * 60UL * 1000UL;

// After switching the sensors on, wait this long before reading them.
// The ultrasonic sensor needs a moment to start up and begin sending.
// TODO(verify): check the A02YYUW start-up time in the DFRobot datasheet.
// If the first reading after waking often fails, make this longer.
const unsigned long SENSOR_WARMUP_MS = 2000;

// true while the water is high and we have already sent an alert.
// It goes back to false once the water drops ALERT_RESET_CM below the line.
bool alertActive = false;


// ---------------------------------------------------------------------------
// The dam crest (automatic calibration)
//
// To turn "distance to the water" into "water level", we need to know the
// distance from the sensor down to the dam crest. We work it out ourselves:
//
//   - FIRST BOOT: we assume the water is exactly at the crest (just
//     spilling over), so the distance we measure IS the crest distance.
//     We save it in the Notecard, so later boots reuse it.
//   - LATER BOOTS: we use the saved value.
//   - FROM THE CLOUD: if the team sets "crest_cm" in Notehub, the Notecard
//     downloads it and we use that instead. Good for fixing a bad
//     calibration without opening the box.
// ---------------------------------------------------------------------------

// Distance from the sensor down to the dam crest (cm).
// CREST_NOT_SAVED until we have calibrated or loaded it.
float crestCm = CREST_NOT_SAVED;

// true after the team asked (from Notehub) for a new calibration, until
// one works. Then a failed try is tried again at the next reading.
bool recalibrateRequested = false;

// For calibration we take several readings a few seconds apart and average
// them, so one wave or ripple can't spoil the calibration.
const int CALIBRATION_READINGS = 5;
const int CALIBRATION_READINGS_NEEDED = 3;
const unsigned long CALIBRATION_GAP_MS = 2000;

// The sensor only works from 30 to 450 cm, so a crest outside that range
// must be a mistake (for example, a typo in Notehub).
const float MIN_CREST_CM = 30.0;
const float MAX_CREST_CM = 450.0;


bool isSensibleCrest(float valueCm) {
  return valueCm >= MIN_CREST_CM && valueCm <= MAX_CREST_CM;
}


// Ask the Notecard for the saved (or cloud) crest value.
// We do this before every reading, so a new value from Notehub is used
// as soon as the Notecard has downloaded it. No reboot needed.
void loadCrestFromNotecard() {
  float savedCm = notecardGetCrestCm();

  if (savedCm == CREST_NOT_SAVED) {
    return;   // nothing saved yet
  }

  if (!isSensibleCrest(savedCm)) {
    DEBUG_SERIAL.print("!! crest_cm in the Notecard is not sensible: ");
    DEBUG_SERIAL.print(savedCm, 1);
    DEBUG_SERIAL.println(" cm. Fix it in Notehub. Ignoring it.");
    return;
  }

  if (savedCm != crestCm) {
    DEBUG_SERIAL.print("Using crest distance: ");
    DEBUG_SERIAL.print(savedCm, 1);
    DEBUG_SERIAL.println(" cm");
  }
  crestCm = savedCm;
}


// Measure the crest distance. Assumes the water is exactly at the crest.
// Returns DISTANCE_READ_FAILED if the sensor didn't give enough readings.
float measureCrestCm() {
  float total = 0;
  int goodCount = 0;

  for (int i = 0; i < CALIBRATION_READINGS; i++) {
    float distanceCm = readDistanceCm();
    if (distanceCm != DISTANCE_READ_FAILED) {
      total = total + distanceCm;
      goodCount++;
    }
    delay(CALIBRATION_GAP_MS);
  }

  if (goodCount < CALIBRATION_READINGS_NEEDED) {
    return DISTANCE_READ_FAILED;
  }
  return total / goodCount;   // the average
}


// Did the team ask for a new calibration from Notehub? (See
// docs/software.md, "Crest calibration".) If so, forget the old crest so
// calibrateCrestIfNeeded() measures it again.
void checkForCalibrateCommand() {
  if (notecardCalibrateRequested()) {
    DEBUG_SERIAL.println("Notehub asked for a new crest calibration.");
    recalibrateRequested = true;
  }

  if (recalibrateRequested) {
    crestCm = CREST_NOT_SAVED;
  }
}


// If a crest_cm variable is set in Notehub, it always wins over the value
// we just measured. Warn about it, because otherwise the new calibration
// seems to do nothing.
void warnIfNotehubOverridesCrest() {
  float winningCm = notecardGetCrestCm();
  if (winningCm == CREST_NOT_SAVED) {
    return;
  }
  // Compare with a little room for rounding (we save 1 decimal place).
  if (winningCm < crestCm - 0.1 || winningCm > crestCm + 0.1) {
    DEBUG_SERIAL.print("!! Notehub has crest_cm = ");
    DEBUG_SERIAL.print(winningCm, 1);
    DEBUG_SERIAL.println(" cm, which wins over the new value.");
    DEBUG_SERIAL.println("   Delete crest_cm in Notehub to use the new calibration.");
  }
}


// If we still don't know the crest, calibrate now.
void calibrateCrestIfNeeded() {
  if (crestCm != CREST_NOT_SAVED) {
    return;   // already known
  }

  DEBUG_SERIAL.println("No crest distance saved yet. Calibrating...");
  DEBUG_SERIAL.println("(This assumes the water is exactly at the dam crest right now.)");

  float measuredCm = measureCrestCm();
  if (measuredCm == DISTANCE_READ_FAILED) {
    DEBUG_SERIAL.println("!! Calibration failed: no good distance readings. Will try again next time.");
    return;
  }

  crestCm = measuredCm;
  DEBUG_SERIAL.print("Calibrated crest distance: ");
  DEBUG_SERIAL.print(crestCm, 1);
  DEBUG_SERIAL.println(" cm");

  recalibrateRequested = false;   // done

  if (!notecardSaveCrestCm(crestCm)) {
    // We still use it until the next reboot, and then calibrate again.
    DEBUG_SERIAL.println("!! Could not save the crest distance in the Notecard.");
    return;
  }
  warnIfNotehubOverridesCrest();
}


// ---------------------------------------------------------------------------
// Step 1: GET the data
// ---------------------------------------------------------------------------

void readDistance(WaterReading &reading) {
  float distanceCm = readDistanceCm();

  if (distanceCm == DISTANCE_READ_FAILED) {
    reading.distanceOk = false;
    reading.errorCode = reading.errorCode + ERR_DISTANCE;
    return;
  }

  reading.distanceOk = true;
  reading.distanceCm = distanceCm;

  // We can only work out the level once we know where the crest is.
  if (crestCm == CREST_NOT_SAVED) {
    return;
  }

  // The sensor measures DOWN to the water. The closer the water, the
  // higher it is. Positive = above the dam crest, negative = below it.
  reading.levelOk = true;
  reading.levelCm = crestCm - distanceCm;
}


void readTemperature(WaterReading &reading) {
  float tempC = readWaterTempC();

  if (tempC == TEMP_READ_FAILED) {
    reading.temperatureOk = false;
    reading.errorCode = reading.errorCode + ERR_TEMPERATURE;
    return;
  }

  reading.temperatureOk = true;
  reading.temperatureC = tempC;
}


void readBattery(WaterReading &reading) {
  reading.batteryOk = false;

  // No battery plugged in? Then there's nothing to report.
  if (!BATTERY_CONNECTED) {
    return;
  }

  float volts = notecardReadBatteryVolts();
  if (volts < MIN_BATTERY_VOLTS || volts > MAX_BATTERY_VOLTS) {
    return;   // read failed, or the number makes no sense
  }

  reading.batteryOk = true;
  reading.batteryVolts = volts;
}


WaterReading takeReading() {
  WaterReading reading;
  reading.distanceOk = false;
  reading.distanceCm = 0;
  reading.levelOk = false;
  reading.levelCm = 0;
  reading.temperatureOk = false;
  reading.temperatureC = 0;
  reading.batteryOk = false;
  reading.batteryVolts = 0;
  reading.errorCode = ERR_NONE;

  readDistance(reading);
  readTemperature(reading);
  readBattery(reading);

  return reading;
}


void printReading(const WaterReading &reading) {
  DEBUG_SERIAL.print("distance: ");
  if (reading.distanceOk) {
    DEBUG_SERIAL.print(reading.distanceCm, 1);
    DEBUG_SERIAL.print(" cm");
  } else {
    DEBUG_SERIAL.print("FAILED");
  }

  DEBUG_SERIAL.print("   level: ");
  if (reading.levelOk) {
    DEBUG_SERIAL.print(reading.levelCm, 1);
    DEBUG_SERIAL.print(" cm");
  } else {
    DEBUG_SERIAL.print("unknown");
  }

  DEBUG_SERIAL.print("   temp: ");
  if (reading.temperatureOk) {
    DEBUG_SERIAL.print(reading.temperatureC, 2);
    DEBUG_SERIAL.print(" C");
  } else {
    DEBUG_SERIAL.print("FAILED");
  }

  DEBUG_SERIAL.print("   battery: ");
  if (reading.batteryOk) {
    DEBUG_SERIAL.print(reading.batteryVolts, 2);
    DEBUG_SERIAL.print(" V");
  } else if (!BATTERY_CONNECTED) {
    DEBUG_SERIAL.print("none");
  } else {
    DEBUG_SERIAL.print("FAILED");
  }

  DEBUG_SERIAL.print("   err: ");
  DEBUG_SERIAL.println(reading.errorCode);
}


// ---------------------------------------------------------------------------
// Steps 2 and 3: SAVE the data, and SEND an alert if the water is high
// ---------------------------------------------------------------------------

void saveReading(const WaterReading &reading) {
  if (notecardSaveReading(reading)) {
    DEBUG_SERIAL.println("Saved. The Notecard will upload it at the next sync.");
  } else {
    DEBUG_SERIAL.println("!! Could not save the reading to the Notecard.");
  }
}


void checkForHighWater(const WaterReading &reading) {
  // No level = no idea how high the water is, so don't change anything.
  if (!reading.levelOk) {
    return;
  }

  // Water just went over the line: send one alert.
  if (!alertActive && reading.levelCm >= ALERT_LEVEL_CM) {
    DEBUG_SERIAL.println("*** HIGH WATER! Sending alert now. ***");
    if (notecardSendAlert(reading.levelCm, ALERT_LEVEL_CM)) {
      alertActive = true;
    }
    // If sending failed, alertActive stays false, so we try again next time.
    return;
  }

  // Water dropped well below the line: allow the next alert.
  if (alertActive && reading.levelCm <= ALERT_LEVEL_CM - ALERT_RESET_CM) {
    DEBUG_SERIAL.println("Water is back down. Alert reset.");
    alertActive = false;
  }
}


// ---------------------------------------------------------------------------
// Saving battery
//
// Both sensors get their power from the CX's 3V3_OUT pin, and the STM32
// can switch that pin on and off. The ultrasonic sensor uses about 8 mA,
// which is a lot when it runs all day, so we only switch the sensors on
// for the few seconds we need them.
//
// The Notecard does NOT use 3V3_OUT, so it keeps running (it has to, to
// upload on its schedule).
// ---------------------------------------------------------------------------

void sensorsOn() {
  if (!POWER_OFF_SENSORS) {
    return;   // they are always on, nothing to do
  }
  // ENABLE_3V3_REGULATOR() comes from the Cygnet board files.
  ENABLE_3V3_REGULATOR();
  delay(SENSOR_WARMUP_MS);

  // A sensor that was off forgot everything, so start it up again.
  levelSensorBegin();
  tempSensorBegin();
}


void sensorsOff() {
  if (!POWER_OFF_SENSORS) {
    return;
  }
  levelSensorEnd();
  DISABLE_3V3_REGULATOR();
}


// Wait until it's time for the next reading.
// busyMs is how long this reading took, so we don't drift later each time.
void waitForNextSample(unsigned long busyMs) {
  if (busyMs >= SAMPLE_INTERVAL_MS) {
    return;   // the reading took longer than the interval: go again now
  }
  unsigned long waitMs = SAMPLE_INTERVAL_MS - busyMs;

  if (!USE_DEEP_SLEEP) {
    // Stay awake. Uses more battery, but the serial monitor keeps working.
    delay(waitMs);
    return;
  }

  DEBUG_SERIAL.print("Deep sleep for ");
  DEBUG_SERIAL.print(waitMs / 1000);
  DEBUG_SERIAL.println(" s. (The serial monitor stops working now.)");
  delay(100);   // give the message time to get out over USB

  // Deep sleep ("STOP" mode): the STM32 stops almost everything and uses
  // only a few microamps. A timer wakes it up after waitMs, and the
  // program carries on from here. USB doesn't survive this, which is why
  // the serial monitor goes quiet.
  LowPower.deepSleep((uint32_t)waitMs);
}


// Do all three steps once.
void doOneSample() {
  DEBUG_SERIAL.println();
  DEBUG_SERIAL.println("--- Taking a reading ---");

  sensorsOn();

  checkForCalibrateCommand();             // "calibrate again" from Notehub?
  if (!recalibrateRequested) {
    loadCrestFromNotecard();              // saved or cloud value, if any
  }
  calibrateCrestIfNeeded();               // first boot, or when asked

  WaterReading reading = takeReading();   // step 1: get
  sensorsOff();                           // done with the sensors

  printReading(reading);
  saveReading(reading);                   // step 2: save (step 3, send, is automatic)
  checkForHighWater(reading);             // alerts are sent right away
}


// ---------------------------------------------------------------------------
// setup() and loop()
// ---------------------------------------------------------------------------

void setup() {
  DEBUG_SERIAL.begin(DEBUG_BAUD);

  // Wait a few seconds for the serial monitor to open, so we don't
  // miss the first messages. Then carry on anyway (at the dam there's
  // no computer plugged in).
  unsigned long startMs = millis();
  while (!DEBUG_SERIAL && millis() - startMs < SERIAL_WAIT_MS) {
    delay(10);
  }

  DEBUG_SERIAL.println();
  DEBUG_SERIAL.println("=== Beaver Baffler water-level monitor ===");
  DEBUG_SERIAL.print("Reading every ");
  DEBUG_SERIAL.print(SAMPLE_INTERVAL_MIN);
  DEBUG_SERIAL.print(" min, uploading every ");
  DEBUG_SERIAL.print(SYNC_INTERVAL_MIN);
  DEBUG_SERIAL.println(" min.");

  if (USE_DEEP_SLEEP) {
    LowPower.begin();   // get deep sleep ready
  }

  // If we switch the sensors on and off, sensorsOn() starts them before
  // each reading. Otherwise start them once here.
  if (!POWER_OFF_SENSORS) {
    levelSensorBegin();
    tempSensorBegin();
  }

  if (!notecardBegin()) {
    // Keep going anyway: readings may still be saved once the Notecard
    // wakes up, and the serial monitor still shows the sensor values.
    DEBUG_SERIAL.println("!! Notecard setup had a problem. See the messages above.");
  }

  // loop() takes the first reading right away, so we don't wait
  // 15 minutes to find out if everything works.
}


void loop() {
  // Take a reading, then sleep until the next one. Repeat forever.
  // (We can't just watch millis() for the time, because millis() stops
  // counting while the STM32 is in deep sleep.)
  unsigned long startMs = millis();
  doOneSample();
  unsigned long busyMs = millis() - startMs;

  waitForNextSample(busyMs);
}
