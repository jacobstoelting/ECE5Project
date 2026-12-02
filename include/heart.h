// Heart-rate wrapper: calibration and the move-time formula (spec section 7),
// fed by a Garmin watch over Bluetooth LE (read directly by the CYD's ESP32).
// "Beats" below means watch readings (about one per second).
#ifndef HEART_H
#define HEART_H

#include <stdint.h>

#include "config.h"

// Watch readings a calibration window needs to succeed.
#define HEART_CAL_MIN BLE_CAL_MIN_READINGS

// Starts the Bluetooth task that finds the watch and keeps reconnecting.
void heartInit();

// True while the watch is connected (it may still have no reading yet).
bool heartConnected();

// Call every loop(): collects new beats, drops stale ones, runs calibration.
void heartUpdate();

// True while a recent, plausible reading is available (less than HR_LOST_MS old).
bool heartValid();

// Latest watch BPM, or -1 if not valid.
int16_t heartBpm();

// ---- Calibration (spec 7.2) ----

// Starts a CAL_MS window that averages every good beat as BPM_rest.
void heartCalStart();
bool heartCalibrating();
uint16_t heartCalProgress();  // 0..1000 of the window
uint8_t heartCalBeats();      // good beats so far in this window

// After the window ends: true if at least HEART_CAL_MIN good beats were seen.
// On success BPM_rest is updated; on failure the old value is kept.
bool heartCalSucceeded();

int16_t heartRestBpm();  // -1 until a calibration succeeds

// ---- Move timer (spec 7.3 and 7.4) ----

// Forces the fixed timer (player chose it after a failed calibration).
void heartSetFixedTimer(bool fixed);

// True when the move time comes from FIXED_MOVE_MS instead of the formula:
// fixed mode chosen, no calibration yet, or the signal is lost.
bool heartUsingFallback();

// Sets the move-time range and the fixed-timer length (defaults: T_MAX_MS,
// T_MIN_MS, FIXED_MOVE_MS). Easy mode uses longer ones.
void heartSetMoveTimes(uint32_t maxMs, uint32_t minMs, uint32_t fixedMs);

// Time allowed for the move starting now, in ms.
uint32_t heartMoveTimeMs();

// Latest watch BPM (0 if none), for the test sketch's plotter output.
int16_t heartRawSignal();

#endif
