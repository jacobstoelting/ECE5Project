// Uno input controller: pio run -e uno_controller -t upload
//
// The Uno no longer drives the screen. It reads the joystick and flag button
// and streams their raw state to the CYD (ESP32-2432S028R) every
// LINK_PERIOD_MS as one text line on its hardware TX (D1):
//
//   S <x> <y> <reveal> <flag>\n     e.g. "S 512 498 0 1"
//
// x, y: analogRead of A0, A1 (0-1023). reveal, flag: 1 while held.
// All filtering (dead zone, auto-repeat, debounce) happens on the CYD.
//
// Wiring: Uno D1 -> 1 kOhm -> CYD GPIO27 (CN1), with 2 kOhm from GPIO27 to
// GND (5 V -> 3.3 V). Uno GND -> CYD GND. Nothing goes from the CYD into the
// Uno, so uploads to the Uno work with the link wire left in place.
#include <Arduino.h>

#include "config.h"

static uint32_t lastSend;

void setup() {
  pinMode(PIN_JOY_SW, INPUT_PULLUP);
  pinMode(PIN_FLAG, INPUT_PULLUP);
  Serial.begin(LINK_BAUD);
}

void loop() {
  uint32_t now = millis();
  if (now - lastSend < LINK_PERIOD_MS) return;
  lastSend = now;

  Serial.print('S');
  Serial.print(' ');
  Serial.print(analogRead(PIN_JOY_X));
  Serial.print(' ');
  Serial.print(analogRead(PIN_JOY_Y));
  Serial.print(' ');
  Serial.print(digitalRead(PIN_JOY_SW) == LOW ? '1' : '0');
  Serial.print(' ');
  Serial.print(digitalRead(PIN_FLAG) == LOW ? '1' : '0');
  Serial.print('\n');
}
