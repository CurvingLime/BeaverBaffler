// temp_sensor.h
//
// The DFRobot waterproof DS18B20 temperature probe (on pin D5).

#ifndef TEMP_SENSOR_H
#define TEMP_SENSOR_H

// readWaterTempC() returns this when it couldn't get a good reading.
// (-127 is also what the DallasTemperature library uses for "no answer".)
const float TEMP_READ_FAILED = -127.0;

// Start the 1-Wire bus and look for the probe. Call it each time the
// probe has just been powered on.
void tempSensorBegin();

// Measure the water temperature in degrees C.
// Returns TEMP_READ_FAILED if the probe didn't answer or the value
// looks wrong. Takes up to about 1 second.
float readWaterTempC();

#endif  // TEMP_SENSOR_H
