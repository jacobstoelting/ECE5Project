// Heart-Rate Minesweeper on the ESP32-2432S028R ("CYD").
// The Uno (src/uno/controller.cpp) streams the joystick and flag button and
// plays the sounds; the Garmin watch is read over Bluetooth LE.
// Game logic lives in game.cpp; this file only starts and runs the modules.
#include <Arduino.h>

#include "audio.h"
#include "display.h"
#include "game.h"
#include "heart.h"
#include "input.h"

void setup();
void loop();

void setup() {
  Serial.begin(115200);
  inputInit();
  audioInit();
  displayInit();
  heartInit();
  gameInit();
}

void loop() {
  inputUpdate();
  heartUpdate();
  audioUpdate();
  gameUpdate();
}
