/***************************************************************************
  notecard_manager - Library for talking to the Blues Notecard

  This library encapsulates all Notecard functionality for the Beaver
  Baffler water-level monitor.
  This is specific to your project and is NOT A GENERAL PURPOSE LIBRARY.

  THIS FILE SHOULD BE EDITED AFTER GENERATION.
  IT IS PROVIDED AS A STARTING POINT FOR THE USER TO EDIT AND EXTEND.

  How a request works (note-arduino library):
    1. notecard.newRequest("name") makes an empty JSON request.
    2. JAdd...ToObject() adds fields to it.
    3. notecard.requestAndResponse(req) sends it and gives back the answer.
    4. notecard.responseError(rsp) tells us if something went wrong.
    5. notecard.deleteResponse(rsp) frees the memory. ALWAYS do this.
***************************************************************************/

#include <Arduino.h>
#include <Notecard.h>
#include "config.h"
#include "notecard_manager.h"

// "Serial" is the USB cable to the computer (for debug messages).
#define DEBUG_SERIAL Serial

// Notefile names. ".qo" means "queue outbound": Notes go from the device
// up to Notehub. ".qi" means "queue inbound": Notes come DOWN from Notehub
// to the device.
const char *DATA_FILE      = "data.qo";
const char *ALERT_FILE     = "alert.qo";
const char *CAL_FILE       = "cal.qo";
const char *CALIBRATE_FILE = "calibrate.qi";   // "please calibrate again"
// calibrate.qi has no template: the Notecard only allows templates on
// outbound (.qo) Notefiles. It answers "notefile templates are only
// allowed on outbound queues" if you try.

// The name of the environment variable that holds the crest distance.
// Set a variable with this name in Notehub to change it from the cloud.
const char *CREST_VARIABLE = "crest_cm";

// How long to keep retrying the very first request after power-up.
// The Notecard may still be starting up when the STM32 is already running.
const uint32_t FIRST_REQUEST_RETRY_SECONDS = 5;

// The one and only Notecard object. Only this file can see it.
static Notecard notecard;


// Send a request and check the answer. Returns true if it worked.
// Prints the Notecard's error message if it didn't.
// This always frees both the request and the response.
static bool sendAndCheck(J *req, const char *whatForDebug) {
  if (req == NULL) {
    DEBUG_SERIAL.print("!! Out of memory building ");
    DEBUG_SERIAL.println(whatForDebug);
    return false;
  }

  J *rsp = notecard.requestAndResponse(req);
  bool ok = !notecard.responseError(rsp);
  if (!ok) {
    DEBUG_SERIAL.print("!! Notecard request failed: ");
    DEBUG_SERIAL.println(whatForDebug);
    if (rsp != NULL && JHasObjectItem(rsp, "err")) {
      DEBUG_SERIAL.print("   Notecard says: ");
      DEBUG_SERIAL.println(JGetString(rsp, "err"));
    }
  }
  notecard.deleteResponse(rsp);
  return ok;
}


// hub.set: which Notehub project we belong to, and how often to sync.
static bool configureHub() {
  J *req = notecard.newRequest("hub.set");
  if (req == NULL) {
    return false;
  }

  if (PRODUCT_UID[0] != '\0') {
    JAddStringToObject(req, "product", PRODUCT_UID);
  } else {
    DEBUG_SERIAL.println("!! PRODUCT_UID is empty in config.h. Data won't reach Notehub.");
  }

  // "continuous" keeps the cell connection on (good for bench testing).
  // "periodic" only connects to upload (good for battery life at the dam).
  if (USE_PERIODIC_SYNC) {
    JAddStringToObject(req, "mode", "periodic");
  } else {
    JAddStringToObject(req, "mode", "continuous");
  }

  // outbound: upload saved Notes at least this often (minutes).
  // inbound:  check for messages from the cloud this often (minutes).
  JAddNumberToObject(req, "outbound", SYNC_INTERVAL_MIN);
  JAddNumberToObject(req, "inbound", INBOUND_SYNC_MIN);

  // This is the first request after power-up, so retry for a few seconds
  // in case the Notecard is still booting. sendRequestWithRetry() frees req.
  bool ok = notecard.sendRequestWithRetry(req, FIRST_REQUEST_RETRY_SECONDS);
  if (!ok) {
    DEBUG_SERIAL.println("!! hub.set failed. Is the Notecard seated in its socket?");
  }
  return ok;
}


// note.template for data.qo.
// A template tells the Notecard the type of each field, so it can store
// each Note as a small fixed-size record instead of bulky text. That saves
// flash memory and cellular data (which costs money).
//   14.1 = 4-byte decimal number (float)
//   11   = 1-byte whole number (-128 to 127)
static bool createDataTemplate() {
  J *req = notecard.newRequest("note.template");
  if (req == NULL) {
    return false;
  }
  JAddStringToObject(req, "file", DATA_FILE);

  J *body = JAddObjectToObject(req, "body");
  if (body == NULL) {
    JDelete(req);   // free the half-built request
    return false;
  }
  JAddNumberToObject(body, "level_cm", TFLOAT32);
  JAddNumberToObject(body, "dist_cm",  TFLOAT32);
  JAddNumberToObject(body, "temp_c",   TFLOAT32);
  JAddNumberToObject(body, "vbat",     TFLOAT32);
  JAddNumberToObject(body, "err",      TINT8);

  return sendAndCheck(req, "note.template data.qo");
}


// note.template for alert.qo.
static bool createAlertTemplate() {
  J *req = notecard.newRequest("note.template");
  if (req == NULL) {
    return false;
  }
  JAddStringToObject(req, "file", ALERT_FILE);

  J *body = JAddObjectToObject(req, "body");
  if (body == NULL) {
    JDelete(req);
    return false;
  }
  JAddNumberToObject(body, "level_cm",     TFLOAT32);
  JAddNumberToObject(body, "threshold_cm", TFLOAT32);

  return sendAndCheck(req, "note.template alert.qo");
}


// note.template for cal.qo (one Note each time the crest is calibrated).
static bool createCalTemplate() {
  J *req = notecard.newRequest("note.template");
  if (req == NULL) {
    return false;
  }
  JAddStringToObject(req, "file", CAL_FILE);

  J *body = JAddObjectToObject(req, "body");
  if (body == NULL) {
    JDelete(req);
    return false;
  }
  JAddNumberToObject(body, "crest_cm", TFLOAT32);

  return sendAndCheck(req, "note.template cal.qo");
}


// card.dfu: allow over-the-air firmware updates of the STM32.
//
// With this turned on, the team can upload a new program to Notehub and
// the Notecard installs it by itself: it downloads the file, resets the
// STM32 into its built-in bootloader, writes the new program and restarts
// it. The STM32's own program doesn't have to help, so even a broken
// program can be replaced. See docs/software.md, "Over-the-air updates".
//
// "altdfu" is the right mode for the Notecarrier CX: its STM32 is wired to
// the Notecard's special ALT_DFU pins. We send this on every boot. It's
// harmless to repeat, and it makes sure updates stay switched on.
static bool enableFirmwareUpdates() {
  J *req = notecard.newRequest("card.dfu");
  if (req == NULL) {
    return false;
  }
  JAddStringToObject(req, "name", "stm32");
  JAddBoolToObject(req, "on", true);
  JAddStringToObject(req, "mode", "altdfu");

  return sendAndCheck(req, "card.dfu (over-the-air updates)");
}


bool notecardBegin() {
  // Print every request and response to the serial monitor, if turned on.
  if (SHOW_NOTECARD_TRAFFIC) {
    notecard.setDebugOutputStream(DEBUG_SERIAL);
  }

  // The Notecard sits on the CX board's I2C bus, so begin() needs no pins.
  notecard.begin();

  if (!configureHub()) {
    return false;
  }

  bool ok = true;
  if (!createDataTemplate()) {
    ok = false;
  }
  if (!createAlertTemplate()) {
    ok = false;
  }
  if (!createCalTemplate()) {
    ok = false;
  }

  // If this fails, the box still works. Only remote updates are affected,
  // so we print the problem (sendAndCheck does that) but keep going.
  enableFirmwareUpdates();

  return ok;
}


float notecardReadBatteryVolts() {
  // card.voltage reads the Notecard's supply voltage. On the Notecarrier CX
  // that comes from the battery charger chip, so with the LiPo plugged in
  // it follows the battery voltage. By default it is an average over the
  // last 15 minutes, which smooths out dips during cellular transmissions.
  // TODO(verify): compare this with a multimeter on the battery and note
  // how far off it is (the Notecard adds a 0.35 V "calibration" by default).
  J *req = notecard.newRequest("card.voltage");
  if (req == NULL) {
    return BATTERY_READ_FAILED;
  }

  J *rsp = notecard.requestAndResponse(req);
  float volts = BATTERY_READ_FAILED;
  if (!notecard.responseError(rsp)) {
    volts = JGetNumber(rsp, "value");
  }
  notecard.deleteResponse(rsp);
  return volts;
}


bool notecardSaveReading(const WaterReading &reading) {
  J *req = notecard.newRequest("note.add");
  if (req == NULL) {
    return false;
  }
  JAddStringToObject(req, "file", DATA_FILE);

  J *body = JAddObjectToObject(req, "body");
  if (body == NULL) {
    JDelete(req);
    return false;
  }

  // Only add the values we trust. A missing field on the dashboard means
  // "no reading", which is clearer than a made-up number like -1.
  if (reading.distanceOk) {
    JAddNumberToObject(body, "dist_cm", reading.distanceCm);
  }
  if (reading.levelOk) {
    JAddNumberToObject(body, "level_cm", reading.levelCm);
  }
  if (reading.temperatureOk) {
    JAddNumberToObject(body, "temp_c", reading.temperatureC);
  }
  if (reading.batteryOk) {
    JAddNumberToObject(body, "vbat", reading.batteryVolts);
  }
  // Note: templates leave out fields that are 0, so err = 0 (all good)
  // won't show up in Notehub. Only problems appear.
  JAddNumberToObject(body, "err", reading.errorCode);

  // No "sync": the Note waits in the Notecard until the next scheduled
  // upload (every SYNC_INTERVAL_MIN minutes). That saves battery.
  return sendAndCheck(req, "note.add data.qo");
}


bool notecardSendAlert(float levelCm, float thresholdCm) {
  J *req = notecard.newRequest("note.add");
  if (req == NULL) {
    return false;
  }
  JAddStringToObject(req, "file", ALERT_FILE);

  J *body = JAddObjectToObject(req, "body");
  if (body == NULL) {
    JDelete(req);
    return false;
  }
  JAddNumberToObject(body, "level_cm",     levelCm);
  JAddNumberToObject(body, "threshold_cm", thresholdCm);

  // "sync": true means upload right now, don't wait for the schedule.
  // An alert is only useful if it arrives quickly.
  JAddBoolToObject(req, "sync", true);

  return sendAndCheck(req, "note.add alert.qo");
}


// ---------------------------------------------------------------------------
// The dam crest calibration
//
// We keep the crest distance in a Notecard "environment variable" called
// crest_cm. Environment variables are settings that live in the Notecard's
// own memory (so they survive power cuts) AND can be changed from Notehub.
//
//   - env.default sets OUR value. It is only used if Notehub has no value.
//   - A crest_cm set in Notehub (on the device, fleet or project) wins over
//     our value. The Notecard picks it up at its next inbound sync.
//   - env.get gives back whichever value wins.
// ---------------------------------------------------------------------------

float notecardGetCrestCm() {
  J *req = notecard.newRequest("env.get");
  if (req == NULL) {
    return CREST_NOT_SAVED;
  }
  JAddStringToObject(req, "name", CREST_VARIABLE);

  J *rsp = notecard.requestAndResponse(req);
  float crestCm = CREST_NOT_SAVED;
  if (!notecard.responseError(rsp)) {
    // The value comes back as text, like "183.4". If the variable doesn't
    // exist yet, the text is empty.
    const char *text = JGetString(rsp, "text");
    if (text[0] != '\0') {
      // atof() turns text into a number. Text that isn't a number gives 0,
      // which the main program rejects as "not sensible".
      crestCm = atof(text);
    }
  }
  notecard.deleteResponse(rsp);
  return crestCm;
}


bool notecardSaveCrestCm(float crestCm) {
  // Step 1: save it as our default value for crest_cm.
  // The value must be text, so we turn the number into text with
  // 1 decimal place, for example 183.4 -> "183.4".
  String crestText = String(crestCm, 1);

  J *req = notecard.newRequest("env.default");
  if (req == NULL) {
    return false;
  }
  JAddStringToObject(req, "name", CREST_VARIABLE);
  JAddStringToObject(req, "text", crestText.c_str());
  bool saved = sendAndCheck(req, "env.default crest_cm");

  // Step 2: add a Note to cal.qo, so the team can see in Notehub when the
  // box calibrated itself and what it measured. It goes up at the next sync.
  req = notecard.newRequest("note.add");
  if (req == NULL) {
    return false;
  }
  JAddStringToObject(req, "file", CAL_FILE);
  J *body = JAddObjectToObject(req, "body");
  if (body == NULL) {
    JDelete(req);
    return false;
  }
  JAddNumberToObject(body, "crest_cm", crestCm);
  bool noted = sendAndCheck(req, "note.add cal.qo");

  return saved && noted;
}


// ---------------------------------------------------------------------------
// The "calibrate again" command from Notehub
//
// Environment variables are good for SETTINGS (they stay set). A command
// like "calibrate now" should happen only ONCE, so Blues recommends an
// inbound Note instead: the team adds a Note to "calibrate.qi" in Notehub,
// the Notecard downloads it at its next inbound sync, and we read it AND
// delete it in one step ("delete": true), so it is only used once.
// ---------------------------------------------------------------------------

bool notecardCalibrateRequested() {
  J *req = notecard.newRequest("note.get");
  if (req == NULL) {
    return false;
  }
  JAddStringToObject(req, "file", CALIBRATE_FILE);
  JAddBoolToObject(req, "delete", true);   // use it once, then it's gone

  // We don't use sendAndCheck() here, because "no Note waiting" comes back
  // as an error ({note-noexist}), and that's the normal case. We don't want
  // to print a scary message every 15 minutes.
  J *rsp = notecard.requestAndResponse(req);
  bool requested = !notecard.responseError(rsp);
  notecard.deleteResponse(rsp);
  return requested;
}
