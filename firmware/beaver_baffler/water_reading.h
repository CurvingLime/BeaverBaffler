// water_reading.h
//
// One set of measurements, taken at the same moment.
// The main program fills this in, then hands it to the Notecard code
// to save and send.

#ifndef WATER_READING_H
#define WATER_READING_H

// Error codes. They are "bit flags": each problem has its own number, and
// we add them together. For example err = 3 means 1 + 2 (both sensors failed).
const int ERR_NONE        = 0;
const int ERR_DISTANCE    = 1;   // no good reading from the ultrasonic sensor
const int ERR_TEMPERATURE = 2;   // no good reading from the DS18B20 probe

struct WaterReading {
  // Distance from the sensor down to the water.
  bool  distanceOk;
  float distanceCm;

  // How high the water is above the dam crest (negative = below the crest).
  // We can only work this out if we have a distance AND know the crest.
  bool  levelOk;
  float levelCm;

  // Water temperature.
  bool  temperatureOk;
  float temperatureC;

  // Battery voltage. "batteryOk" is false if there is no battery or the
  // Notecard couldn't read it.
  bool  batteryOk;
  float batteryVolts;

  // ERR_NONE, or the error flags added together.
  int errorCode;
};

#endif  // WATER_READING_H
