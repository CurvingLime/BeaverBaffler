// temperature_test.ino
//
// Bench test for the DFRobot waterproof DS18B20 temperature probe (KIT0021).
// It does NOT use the Notecard. It only reads the probe and prints
// temperatures to the USB serial monitor so we can check the wiring and
// do the "cup test" in docs/testing-and-install.md.
//
// Wiring (see docs/hardware.md, "DS18B20 kit wiring"):
//   Probe -> adapter terminals:  A = data, B = red (VIN), C = ground
//   Adapter jumper:              on "Pull up"
//   Adapter -> CX:               signal -> D5, VCC -> 3V3_OUT, GND -> GND
//
// How to use:
//   1. Flash this sketch (see docs/developer-setup.md).
//   2. Open the serial monitor at 115200 baud.
//   3. Room air should read about 18-25 C.
//      Hold the probe tip in your hand: it should climb toward 30-35 C.
//      Put it in ice water: it should settle near 0 C (within 0.5 C).
//
// Power note: 3V3_OUT is switched by the STM32 (pin PH0, "ENABLE_3V3").
// The STM32duino Cygnet core turns it ON at startup (initVariant() in
// variant_CYGNET.cpp), so this sketch doesn't need to do anything.

#include <OneWire.h>
#include <DallasTemperature.h>

// ----- Serial port -----
// "Serial" is the USB cable to the computer (for printing messages).
#define DEBUG_SERIAL  Serial
const long DEBUG_BAUD = 115200;

// ----- Probe pin -----
// D5 on the CX header is STM32 pin PB8 (checked in variant_CYGNET.h).
const int TEMP_PIN = D5;

// ----- Settings -----
// 12-bit resolution = steps of 0.0625 C. It is the most precise setting,
// and it takes up to 750 ms per reading. That's fine for a river.
const int RESOLUTION_BITS = 12;

// How long to wait between readings.
const unsigned long READING_INTERVAL_MS = 2000;

// The water and air at the dam should stay inside this range.
// Anything outside it is probably a bad reading.
const float MIN_SENSIBLE_C = -10.0;
const float MAX_SENSIBLE_C = 50.0;

// OneWire talks the 1-Wire protocol on our pin.
// DallasTemperature knows how to ask a DS18B20 for the temperature.
OneWire oneWire(TEMP_PIN);
DallasTemperature probes(&oneWire);

// The probe's unique 8-byte ID, found during setup.
DeviceAddress probeAddress;
bool probeFound = false;

// Counters so we can see how healthy the data is.
unsigned long goodReadings = 0;
unsigned long badReadings = 0;


// Print an 8-byte 1-Wire address as hex, like 28-FF-64-1E-0F-...
void printAddress(DeviceAddress address) {
  for (int i = 0; i < 8; i++) {
    if (address[i] < 16) {
      DEBUG_SERIAL.print("0");
    }
    DEBUG_SERIAL.print(address[i], HEX);
    if (i < 7) {
      DEBUG_SERIAL.print("-");
    }
  }
}


void printWiringHelp() {
  DEBUG_SERIAL.println("!! No DS18B20 found on D5. Check:");
  DEBUG_SERIAL.println("   - Adapter jumper is on 'Pull up' (not 'Pull down', not missing)");
  DEBUG_SERIAL.println("   - Probe data wire in terminal A, red in B, ground in C");
  DEBUG_SERIAL.println("     (green wire = data; no green wire = yellow is data)");
  DEBUG_SERIAL.println("   - Adapter signal -> D5, VCC -> 3V3_OUT, GND -> GND");
}


// Look for the probe on the wire. Returns true if we found a DS18B20.
bool findProbe() {
  probes.begin();

  int count = probes.getDeviceCount();
  DEBUG_SERIAL.print("Devices found on D5: ");
  DEBUG_SERIAL.println(count);

  if (count == 0) {
    return false;
  }

  // Get the ID of the first (and only) probe.
  if (!probes.getAddress(probeAddress, 0)) {
    return false;
  }

  DEBUG_SERIAL.print("Probe ID: ");
  printAddress(probeAddress);
  DEBUG_SERIAL.println();

  // The first byte of the ID is the "family code". 0x28 means DS18B20.
  if (probeAddress[0] != 0x28) {
    DEBUG_SERIAL.println("!! That device is not a DS18B20 (family code is not 0x28).");
    return false;
  }

  probes.setResolution(probeAddress, RESOLUTION_BITS);
  return true;
}


void setup() {
  DEBUG_SERIAL.begin(DEBUG_BAUD);

  // Wait up to 5 seconds for the serial monitor to open, so we don't
  // miss the first messages. Then carry on anyway.
  unsigned long startMs = millis();
  while (!DEBUG_SERIAL && millis() - startMs < 5000) {
    delay(10);
  }

  DEBUG_SERIAL.println();
  DEBUG_SERIAL.println("=== Beaver Baffler: DS18B20 temperature probe test ===");

  probeFound = findProbe();
  if (probeFound) {
    DEBUG_SERIAL.println("Probe ready. One reading every 2 seconds.");
  } else {
    printWiringHelp();
  }
}


void loop() {
  // If the probe wasn't there, keep looking. That way you can fix the
  // wiring without pressing reset.
  if (!probeFound) {
    delay(READING_INTERVAL_MS);
    probeFound = findProbe();
    if (!probeFound) {
      printWiringHelp();
    }
    return;
  }

  // Ask the probe to measure, then read the answer.
  // requestTemperatures() waits until the measurement is done.
  probes.requestTemperatures();
  float tempC = probes.getTempC(probeAddress);

  // -127 C is the library's way of saying "the probe didn't answer".
  if (tempC == DEVICE_DISCONNECTED_C) {
    badReadings++;
    DEBUG_SERIAL.println("!! Probe stopped answering (-127 C). Wire came loose?");
    probeFound = false;   // go back to searching for it
    return;
  }

  float tempF = tempC * 9.0 / 5.0 + 32.0;

  DEBUG_SERIAL.print("temp: ");
  DEBUG_SERIAL.print(tempC, 2);
  DEBUG_SERIAL.print(" C  (");
  DEBUG_SERIAL.print(tempF, 1);
  DEBUG_SERIAL.print(" F)");

  // 85.00 C is the value the probe holds right after it powers up,
  // before its first real measurement. If we keep seeing exactly 85,
  // the probe is probably losing power (weak pull-up or loose wire).
  if (tempC == 85.0) {
    badReadings++;
    DEBUG_SERIAL.print("  (85.00 = power-up value, probably not real)");
  } else if (tempC < MIN_SENSIBLE_C || tempC > MAX_SENSIBLE_C) {
    badReadings++;
    DEBUG_SERIAL.print("  (outside -10..50 C, suspicious)");
  } else {
    goodReadings++;
  }

  DEBUG_SERIAL.print("   [good: ");
  DEBUG_SERIAL.print(goodReadings);
  DEBUG_SERIAL.print(", bad: ");
  DEBUG_SERIAL.print(badReadings);
  DEBUG_SERIAL.println("]");

  delay(READING_INTERVAL_MS);
}
