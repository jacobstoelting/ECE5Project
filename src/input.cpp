#include "input.h"

#include <Arduino.h>

#include "config.h"

// The joystick and flag button are wired to the Uno, which streams their raw
// state to the CYD as "S <x> <y> <reveal> <flag> <audio>\n" lines on Serial2
// (PIN_LINK_RX). Everything else (dead zone, repeat, debounce) runs here.
// Serial2's TX (PIN_LINK_TX) carries sound commands back; see audio.cpp.

struct Button {
  bool rawDown;       // last raw reading
  bool down;          // debounced state
  uint32_t changedAt; // when rawDown last changed
  bool pressed;       // press edge this update
};

static Button reveal = {false, false, 0, false};
static Button flag = {false, false, 0, false};

static int16_t centerX = 512, centerY = 512;
static int16_t rawX = 512, rawY = 512;

// Latest link values (already swapped/inverted) and when they arrived.
static int16_t linkX = 512, linkY = 512;
static bool linkReveal, linkFlag, linkAudio;
static uint32_t lastLine;
static bool everLinked;
static uint32_t lineCount;

// Center calibration from the first samples after the link comes up.
#define CENTER_SAMPLES 8
static uint8_t centerN;
static int32_t centerSumX, centerSumY;

static bool linkStarted;

static char line[28];
static uint8_t lineLen;
static bool lineOverflow;

static Dir heldDir = DIR_NONE;
static Dir stepDir = DIR_NONE;
static uint32_t nextRepeat;

static uint32_t bothSince;
static bool bothDown;

static void applyAxes(int16_t &a, int16_t &b) {
#if JOY_SWAP_XY
  int16_t t = a; a = b; b = t;
#endif
#if JOY_INVERT_X
  a = 1023 - a;
#endif
#if JOY_INVERT_Y
  b = 1023 - b;
#endif
}

// Reads up to n unsigned decimal numbers separated by single spaces.
static bool parseNumbers(const char *p, int16_t *out, uint8_t n) {
  for (uint8_t i = 0; i < n; i++) {
    if (*p != ' ') return false;
    p++;
    if (*p < '0' || *p > '9') return false;
    int32_t v = 0;
    while (*p >= '0' && *p <= '9') {
      v = v * 10 + (*p - '0');
      if (v > 1023) return false;
      p++;
    }
    out[i] = (int16_t)v;
  }
  return *p == '\0';
}

static void parseLine(uint32_t now) {
  line[lineLen] = '\0';
  if (line[0] != 'S') return;  // ignore anything else (Uno boot noise)
  // 5 fields; also accept the older 4-field line (no audio flag).
  int16_t v[5];
  if (parseNumbers(line + 1, v, 5)) {
    linkAudio = v[4] != 0;
  } else if (parseNumbers(line + 1, v, 4)) {
    linkAudio = false;
  } else {
    return;
  }
  int16_t x = v[0], y = v[1];
  applyAxes(x, y);
  linkX = x;
  linkY = y;
  linkReveal = v[2] != 0;
  linkFlag = v[3] != 0;
  lastLine = now;
  everLinked = true;
  lineCount++;

  if (centerN < CENTER_SAMPLES) {
    centerSumX += x;
    centerSumY += y;
    if (++centerN == CENTER_SAMPLES) {
      centerX = centerSumX / CENTER_SAMPLES;
      centerY = centerSumY / CENTER_SAMPLES;
      // If the stick was held when the link came up, use the nominal center.
      if (centerX < 312 || centerX > 712) centerX = 512;
      if (centerY < 312 || centerY > 712) centerY = 512;
    }
  }
}

static void pollLink(uint32_t now) {
  while (Serial2.available() > 0) {
    char c = (char)Serial2.read();
    if (c == '\n') {
      if (!lineOverflow && lineLen) parseLine(now);
      lineLen = 0;
      lineOverflow = false;
    } else if (c != '\r') {
      if (lineLen < sizeof line - 1) {
        line[lineLen++] = c;
      } else {
        lineOverflow = true;  // drop the rest of an over-long line
      }
    }
  }
}

static void updateButton(Button &b, bool raw, uint32_t now) {
  b.pressed = false;
  if (raw != b.rawDown) {
    b.rawDown = raw;
    b.changedAt = now;
  }
  if (raw != b.down && now - b.changedAt >= BTN_DEBOUNCE_MS) {
    b.down = raw;
    if (raw) b.pressed = true;
  }
}

static Dir dominantDir(int16_t x, int16_t y) {
  int16_t dx = x - centerX, dy = y - centerY;
  int16_t ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
  if (ax <= JOY_DEADZONE && ay <= JOY_DEADZONE) return DIR_NONE;
  if (ax >= ay) return dx > 0 ? DIR_RIGHT : DIR_LEFT;
  return dy > 0 ? DIR_DOWN : DIR_UP;
}

void inputInit() {
  if (linkStarted) return;  // audioInit() may have started it already
  linkStarted = true;
  Serial2.begin(LINK_BAUD, SERIAL_8N1, PIN_LINK_RX, PIN_LINK_TX);
}

bool inputLinkAudioOk() { return inputLinkOk() && linkAudio; }

bool inputLinkOk() {
  return everLinked && millis() - lastLine < LINK_LOST_MS;
}

uint32_t inputLinkLines() { return lineCount; }

void inputUpdate() {
  uint32_t now = millis();
  stepDir = DIR_NONE;
  pollLink(now);

  // Lost link (Uno unplugged or resetting): stick centered, buttons up.
  bool ok = inputLinkOk();
  updateButton(reveal, ok && linkReveal, now);
  updateButton(flag, ok && linkFlag, now);

  bool both = reveal.down && flag.down;
  if (both && !bothDown) bothSince = now;
  bothDown = both;

  rawX = ok ? linkX : centerX;
  rawY = ok ? linkY : centerY;
  Dir d = centerN < CENTER_SAMPLES ? DIR_NONE : dominantDir(rawX, rawY);

  if (d != heldDir) {
    heldDir = d;
    if (d != DIR_NONE) {
      stepDir = d;  // first step at once
      nextRepeat = now + JOY_REPEAT_DELAY_MS;
    }
  } else if (d != DIR_NONE && (int32_t)(now - nextRepeat) >= 0) {
    stepDir = d;
    nextRepeat = now + JOY_REPEAT_RATE_MS;
  }
}

bool inputRevealPressed() { return reveal.pressed; }
bool inputFlagPressed() { return flag.pressed; }
Dir inputDir() { return stepDir; }

uint32_t inputBothHeldMs() {
  return bothDown ? millis() - bothSince : 0;
}

int16_t inputRawX() { return rawX; }
int16_t inputRawY() { return rawY; }
int16_t inputCenterX() { return centerX; }
int16_t inputCenterY() { return centerY; }
