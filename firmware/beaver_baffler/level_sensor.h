// level_sensor.h
//
// The DFRobot A02YYUW ultrasonic distance sensor.
// It hangs above the water and tells us how far away the water surface is.

#ifndef LEVEL_SENSOR_H
#define LEVEL_SENSOR_H

// readDistanceCm() returns this when it couldn't get a good reading.
const float DISTANCE_READ_FAILED = -1.0;

// Start the serial port the sensor is wired to. Call it each time the
// sensor has just been powered on.
void levelSensorBegin();

// Stop using the sensor's serial port. Call this before turning the
// sensor's power off, so the STM32 doesn't hold its pins in a strange state.
void levelSensorEnd();

// Take several readings and return the median (middle) distance in cm.
// Returns DISTANCE_READ_FAILED if there weren't enough good readings.
// Takes about 1-3 seconds.
float readDistanceCm();

#endif  // LEVEL_SENSOR_H
