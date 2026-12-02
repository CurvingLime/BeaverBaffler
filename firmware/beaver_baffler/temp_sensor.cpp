// temp_sensor.cpp
//
// Reads the DS18B20 water temperature probe.
// See firmware/tests/temperature_test for the bench test and wiring help.
//
// Wiring (see docs/hardware.md, "DS18B20 kit wiring"):
//   Adapter -> CX:  signal -> D5, VCC -> 3V3_OUT, GND -> GND
//   Adapter jumper on "Pull up"

#include <Arduino.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include "temp_sensor.h"

// D5 on the CX header is STM32 pin PB8 (checked in variant_CYGNET.h).
const int TEMP_PIN = D5;

// 12-bit resolution = steps of 0.0625 C. It takes up to 750 ms per
// reading, which is fine because we only measure every few minutes.
const int RESOLUTION_BITS = 12;

// The water at the dam should stay inside this range.
// Anything outside it is probably a bad reading.
const float MIN_SENSIBLE_C = -10.0;
const float MAX_SENSIBLE_C = 50.0;

// 85.00 C is the value the probe holds right after it powers up, before its
// first real measurement. Seeing it usually means the probe lost power.
const float POWER_UP_VALUE_C = 85.0;

// OneWire talks the 1-Wire protocol on our pin.
// DallasTemperature knows how to ask a DS18B20 for the temperature.
static OneWire oneWire(TEMP_PIN);
static DallasTemperature probes(&oneWire);


void tempSensorBegin() {
  probes.begin();
  probes.setResolution(RESOLUTION_BITS);
}


float readWaterTempC() {
  // If the probe wasn't found at startup (or a wire came loose and was
  // fixed), look for it again. That way the device can recover by itself.
  if (probes.getDeviceCount() == 0) {
    tempSensorBegin();
    if (probes.getDeviceCount() == 0) {
      return TEMP_READ_FAILED;
    }
  }

  // Ask the probe to measure, then read the answer.
  // requestTemperatures() waits until the measurement is done.
  probes.requestTemperatures();
  float tempC = probes.getTempCByIndex(0);

  if (tempC == DEVICE_DISCONNECTED_C) {
    return TEMP_READ_FAILED;   // the probe didn't answer
  }
  if (tempC == POWER_UP_VALUE_C) {
    return TEMP_READ_FAILED;   // not a real measurement
  }
  if (tempC < MIN_SENSIBLE_C || tempC > MAX_SENSIBLE_C) {
    return TEMP_READ_FAILED;   // impossible for our river
  }

  return tempC;
}
