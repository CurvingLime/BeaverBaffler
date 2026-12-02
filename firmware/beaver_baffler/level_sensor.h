// level_sensor.h
//
// The DFRobot A02YYUW ultrasonic distance sensor.
// It hangs above the water and tells us how far away the water surface is.

#ifndef LEVEL_SENSOR_H
#define LEVEL_SENSOR_H

// readDistanceCm() returns this when it couldn't get a good reading.
const float DISTANCE_READ_FAILED = -1.0;

// Start the serial port the sensor is wired to. Call once in setup().
void levelSensorBegin();

// Take several readings and return the median (middle) distance in cm.
// Returns DISTANCE_READ_FAILED if there weren't enough good readings.
// Takes about 1-3 seconds.
float readDistanceCm();

#endif  // LEVEL_SENSOR_H
