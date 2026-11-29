// ultrasonic_test.ino
//
// Bench test for the DFRobot A02YYUW ultrasonic distance sensor.
// It does NOT use the Notecard. It only reads the sensor and prints
// distances to the USB serial monitor so we can check the wiring and
// do the "book test" in docs/testing-and-install.md.
//
// Wiring (see docs/hardware.md):
//   A02YYUW VCC -> 3V3_OUT     A02YYUW GND -> GND
//   A02YYUW TX  -> RX          A02YYUW RX  -> not connected
//
// How to use:
//   1. Flash this sketch (see docs/developer-setup.md).
//   2. Open the serial monitor at 115200 baud.
//   3. Hold a book flat under the sensor at 30, 100 and 200 cm.
//      The "median" line should be within about 2 cm of the tape measure.

// ----- Serial ports -----
// "Serial" is the USB cable to the computer (for printing messages).
// "Serial1" is the RX/TX header pins (PA10/PA9) where the sensor is wired.
// We checked this in the STM32duino Cygnet variant file (variant_CYGNET.h).
#define DEBUG_SERIAL   Serial
#define SENSOR_SERIAL  Serial1

const long DEBUG_BAUD  = 115200;
const long SENSOR_BAUD = 9600;   // the A02YYUW always talks at 9600

// ----- Sensor limits -----
// The sensor can't see closer than 3 cm or farther than 450 cm.
// The project only trusts 30-450 cm (see docs/software.md), so we mark
// anything outside that range as "out of range".
const float MIN_GOOD_CM = 30.0;
const float MAX_GOOD_CM = 450.0;

// If no bytes arrive for this long, the wiring is probably wrong.
const unsigned long NO_DATA_WARNING_MS = 2000;

// We collect this many readings, then print the median (middle value).
// The median ignores a few crazy readings, like a leaf or a ripple.
const int READINGS_PER_MEDIAN = 10;

float readings[READINGS_PER_MEDIAN];
int readingCount = 0;

// Counters so we can see how healthy the data is.
unsigned long goodFrames = 0;
unsigned long badChecksums = 0;
unsigned long lastByteTimeMs = 0;


// Wait for one byte from the sensor. Returns -1 if none arrives in time.
int readSensorByte(unsigned long timeoutMs) {
  unsigned long startMs = millis();
  while (millis() - startMs < timeoutMs) {
    if (SENSOR_SERIAL.available() > 0) {
      lastByteTimeMs = millis();
      return SENSOR_SERIAL.read();
    }
  }
  return -1;
}


// Try to read one 4-byte frame from the sensor.
// A frame looks like: 0xFF, DATA_H, DATA_L, SUM
// Returns the distance in millimeters, or -1 if there was no good frame.
long readDistanceMm() {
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
    badChecksums++;
    return -1;
  }

  goodFrames++;
  return (long)high * 256 + low;
}


// Sort the readings and return the middle one.
// (A simple "bubble sort" is fine for 10 numbers.)
float medianOfReadings() {
  float sorted[READINGS_PER_MEDIAN];
  for (int i = 0; i < readingCount; i++) {
    sorted[i] = readings[i];
  }

  for (int i = 0; i < readingCount - 1; i++) {
    for (int j = 0; j < readingCount - 1 - i; j++) {
      if (sorted[j] > sorted[j + 1]) {
        float temp = sorted[j];
        sorted[j] = sorted[j + 1];
        sorted[j + 1] = temp;
      }
    }
  }

  return sorted[readingCount / 2];
}


void printWiringHelp() {
  DEBUG_SERIAL.println("!! No data from the sensor for 2 seconds. Check:");
  DEBUG_SERIAL.println("   - Sensor VCC on 3V3_OUT and GND on GND");
  DEBUG_SERIAL.println("   - Sensor TX wire goes to the CX 'RX' pin (not TX)");
  DEBUG_SERIAL.println("   - Sensor RX wire is NOT connected");
}


void setup() {
  DEBUG_SERIAL.begin(DEBUG_BAUD);

  // Wait up to 5 seconds for the serial monitor to open, so we don't
  // miss the first messages. Then carry on anyway.
  unsigned long startMs = millis();
  while (!DEBUG_SERIAL && millis() - startMs < 5000) {
    delay(10);
  }

  SENSOR_SERIAL.begin(SENSOR_BAUD);
  lastByteTimeMs = millis();

  DEBUG_SERIAL.println();
  DEBUG_SERIAL.println("=== Beaver Baffler: A02YYUW ultrasonic sensor test ===");
  DEBUG_SERIAL.println("Each line is one reading. Every 10 readings we print the median.");
}


void loop() {
  long distanceMm = readDistanceMm();

  if (distanceMm >= 0) {
    float distanceCm = distanceMm / 10.0;

    DEBUG_SERIAL.print("distance: ");
    DEBUG_SERIAL.print(distanceCm, 1);
    DEBUG_SERIAL.print(" cm");
    if (distanceCm < MIN_GOOD_CM || distanceCm > MAX_GOOD_CM) {
      DEBUG_SERIAL.print("  (out of range, ignored)");
    } else {
      readings[readingCount] = distanceCm;
      readingCount++;
    }
    DEBUG_SERIAL.println();

    if (readingCount == READINGS_PER_MEDIAN) {
      DEBUG_SERIAL.print(">> median of 10: ");
      DEBUG_SERIAL.print(medianOfReadings(), 1);
      DEBUG_SERIAL.print(" cm   (good frames: ");
      DEBUG_SERIAL.print(goodFrames);
      DEBUG_SERIAL.print(", bad checksums: ");
      DEBUG_SERIAL.print(badChecksums);
      DEBUG_SERIAL.println(")");
      readingCount = 0;
    }
  }

  // Warn if the sensor has gone quiet.
  if (millis() - lastByteTimeMs > NO_DATA_WARNING_MS) {
    printWiringHelp();
    lastByteTimeMs = millis();  // so we only warn every 2 seconds
  }
}
