/***************************************************************************
  notecard_manager - Library for talking to the Blues Notecard

  This library encapsulates all Notecard functionality for the Beaver
  Baffler water-level monitor.
  This is specific to your project and is NOT A GENERAL PURPOSE LIBRARY.

  THIS FILE SHOULD BE EDITED AFTER GENERATION.
  IT IS PROVIDED AS A STARTING POINT FOR THE USER TO EDIT AND EXTEND.

  RULE: all Notecard code lives in notecard_manager.h / .cpp. The main
  program and the sensor files never call "notecard." or J* functions.
***************************************************************************/

#ifndef NOTECARD_MANAGER_H
#define NOTECARD_MANAGER_H

#include "water_reading.h"

// notecardReadBatteryVolts() returns this when it couldn't read the voltage.
const float BATTERY_READ_FAILED = -1.0;

// Connect to the Notecard, tell it which Notehub project we belong to and
// how often to sync, and set up the Notefile templates.
// Call once in setup(). Returns false if the Notecard didn't answer.
bool notecardBegin();

// Ask the Notecard for the battery voltage (volts).
// Returns BATTERY_READ_FAILED if it couldn't.
float notecardReadBatteryVolts();

// SAVE one reading in the Notecard's memory (the "data.qo" Notefile).
// The Notecard keeps it safe, even with no cell signal, and uploads it
// at the next sync. Returns false if the Notecard refused it.
bool notecardSaveReading(const WaterReading &reading);

// Send a high-water alert ("alert.qo") to the cloud RIGHT NOW,
// without waiting for the next sync. Returns false if it failed.
bool notecardSendAlert(float levelCm, float thresholdCm);

// notecardGetCrestCm() returns this when no crest distance is saved yet.
const float CREST_NOT_SAVED = -1.0;

// Get the saved distance from the sensor down to the dam crest (cm).
// If someone set "crest_cm" in Notehub, that value wins. Otherwise it's
// the value this box measured on its first boot.
// Returns CREST_NOT_SAVED if there is none yet (the very first boot).
float notecardGetCrestCm();

// Save a newly measured crest distance in the Notecard, so later boots
// use it, and tell the cloud about it (a Note in "cal.qo").
// Returns false if something failed.
bool notecardSaveCrestCm(float crestCm);

// Has someone asked (from Notehub) for the crest to be measured again?
// They do this by adding a Note to the "calibrate.qi" Notefile on the
// device page in Notehub. Returns true once per Note, and removes the Note
// so we don't calibrate again and again.
bool notecardCalibrateRequested();

#endif  // NOTECARD_MANAGER_H
