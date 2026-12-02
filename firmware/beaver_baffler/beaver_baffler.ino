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
// The settings (timing, dam measurements, Product UID) are in config.h.
// Copy config.example.h to config.h first. See docs/software.md.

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

// When we last took a reading (in millis() time).
unsigned long lastSampleMs = 0;

// true while the water is high and we have already sent an alert.
// It goes back to false once the water drops ALERT_RESET_CM below the line.
bool alertActive = false;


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

  // The sensor measures DOWN to the water. The closer the water, the
  // higher it is. Positive = above the dam crest, negative = below it.
  reading.levelCm = SENSOR_TO_CREST_CM - distanceCm;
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
  DEBUG_SERIAL.print("level: ");
  if (reading.distanceOk) {
    DEBUG_SERIAL.print(reading.levelCm, 1);
    DEBUG_SERIAL.print(" cm (distance ");
    DEBUG_SERIAL.print(reading.distanceCm, 1);
    DEBUG_SERIAL.print(" cm)");
  } else {
    DEBUG_SERIAL.print("FAILED");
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
  // No distance = no idea how high the water is, so don't change anything.
  if (!reading.distanceOk) {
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


// Do all three steps once.
void doOneSample() {
  DEBUG_SERIAL.println();
  DEBUG_SERIAL.println("--- Taking a reading ---");

  WaterReading reading = takeReading();   // step 1: get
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

  levelSensorBegin();
  tempSensorBegin();

  if (!notecardBegin()) {
    // Keep going anyway: readings may still be saved once the Notecard
    // wakes up, and the serial monitor still shows the sensor values.
    DEBUG_SERIAL.println("!! Notecard setup had a problem. See the messages above.");
  }

  // Take the first reading right away, so we don't wait 15 minutes to
  // find out if everything works.
  doOneSample();
  lastSampleMs = millis();
}


void loop() {
  // Is it time for the next reading?
  // "millis() - lastSampleMs" still works when millis() rolls over to 0
  // after about 49 days.
  if (millis() - lastSampleMs >= SAMPLE_INTERVAL_MS) {
    lastSampleMs = millis();
    doOneSample();
  }

  // Nothing else to do yet. Later (the power-saving step), this is where
  // the board will go to deep sleep until the next reading.
}
