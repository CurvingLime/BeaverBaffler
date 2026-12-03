// level_sensor.cpp
//
// Reads the DFRobot A02YYUW ultrasonic sensor.
// This is the same frame-reading code as firmware/tests/ultrasonic_test,
// tidied up so the main program can call readDistanceCm().
//
// Wiring (see docs/hardware.md):
//   A02YYUW VCC -> 3V3_OUT     A02YYUW GND -> GND
//   A02YYUW TX  -> RX          A02YYUW RX  -> not connected

#include <Arduino.h>
#include "level_sensor.h"

// "Serial1" is the RX/TX header pins (PA10/PA9) where the sensor is wired.
// We checked this in the STM32duino Cygnet variant file (variant_CYGNET.h).
#define SENSOR_SERIAL Serial1

const long SENSOR_BAUD = 9600;   // the A02YYUW always talks at 9600

// The sensor can't see closer than 3 cm or farther than 450 cm.
// The project only trusts 30-450 cm (see docs/software.md).
const float MIN_GOOD_CM = 30.0;
const float MAX_GOOD_CM = 450.0;

// We try to collect this many good readings, then use the middle one.
// The median ignores a few crazy readings, like a leaf or a ripple.
const int READINGS_WANTED = 10;

// If we got fewer good readings than this, we don't trust the answer.
const int READINGS_NEEDED = 5;

// Give up collecting after this long, even if we don't have 10 yet.
// The sensor sends about 10 frames per second, so 3 s is plenty.
const unsigned long COLLECT_TIMEOUT_MS = 3000;


void levelSensorBegin() {
  SENSOR_SERIAL.begin(SENSOR_BAUD);
}


void levelSensorEnd() {
  SENSOR_SERIAL.end();
}


// Wait for one byte from the sensor. Returns -1 if none arrives in time.
static int readSensorByte(unsigned long timeoutMs) {
  unsigned long startMs = millis();
  while (millis() - startMs < timeoutMs) {
    if (SENSOR_SERIAL.available() > 0) {
      return SENSOR_SERIAL.read();
    }
  }
  return -1;
}


// Try to read one 4-byte frame from the sensor.
// A frame looks like: 0xFF, DATA_H, DATA_L, SUM
// Returns the distance in millimeters, or -1 if there was no good frame.
static long readOneFrameMm() {
  // Step 1: find the start byte 0xFF. Skip anything else.
  int startByte = readSensorByte(200);
  if (startByte != 0xFF) {
    return -1;
  }

  // Step 2: read the other three bytes.
  int high = readSensorByte(50);
  int low  = readSensorByte(50);
  int sum  = readSensorByte(50);
  if (high < 0 || low < 0 || sum < 0) {
    return -1;
  }

  // Step 3: check the checksum. If one bit got scrambled on the wire,
  // the sum won't match and we throw the frame away.
  int expectedSum = (0xFF + high + low) & 0xFF;
  if (sum != expectedSum) {
    return -1;
  }

  return (long)high * 256 + low;
}


// Sort the readings (smallest first) and return the middle one.
// A simple "bubble sort" is fine for 10 numbers.
static float medianOf(float values[], int count) {
  for (int i = 0; i < count - 1; i++) {
    for (int j = 0; j < count - 1 - i; j++) {
      if (values[j] > values[j + 1]) {
        float temp = values[j];
        values[j] = values[j + 1];
        values[j + 1] = temp;
      }
    }
  }
  return values[count / 2];
}


// Throw away old bytes that piled up while we weren't listening.
// Between samples the sensor keeps talking, so the oldest bytes in the
// buffer could be many minutes old.
static void clearOldBytes() {
  while (SENSOR_SERIAL.available() > 0) {
    SENSOR_SERIAL.read();
  }
}


float readDistanceCm() {
  float readings[READINGS_WANTED];
  int goodCount = 0;

  clearOldBytes();

  unsigned long startMs = millis();
  while (goodCount < READINGS_WANTED && millis() - startMs < COLLECT_TIMEOUT_MS) {
    long distanceMm = readOneFrameMm();
    if (distanceMm < 0) {
      continue;   // bad frame, try again
    }

    float distanceCm = distanceMm / 10.0;
    if (distanceCm >= MIN_GOOD_CM && distanceCm <= MAX_GOOD_CM) {
      readings[goodCount] = distanceCm;
      goodCount++;
    }
  }

  if (goodCount < READINGS_NEEDED) {
    return DISTANCE_READ_FAILED;
  }

  return medianOf(readings, goodCount);
}
