// Uno controller: pio run -e uno_controller -t upload
// (pull the CYD IO22 -> Uno D0 jumper first, put it back after)
//
// 1. Reads the joystick and flag button and streams their raw state to the
//    CYD (ESP32-2432S028R) every LINK_PERIOD_MS as one text line on its
//    hardware TX (D1):
//
//      S <x> <y> <reveal> <flag> <audio>\n     e.g. "S 512 498 0 1 1"
//
//    x, y: analogRead of A0, A1 (0-1023). reveal, flag: 1 while held.
//    audio: 1 if the DFPlayer and its SD card answered at startup.
//    All filtering (dead zone, auto-repeat, debounce) happens on the CYD.
//
// 2. Plays sounds on a DFPlayer Mini (SoftwareSerial on D2/D3) when the CYD
//    sends, on the Uno's hardware RX (D0):
//
//      P <track>\n   play /mp3/<track>.mp3 (cuts off the current sound)
//      A <track>\n   play /ADVERT/<track>.mp3 over the music; the music
//                    pauses and resumes where it left off
//      M <track>\n   loop /mp3/<track>.mp3 as background music; M 0 stops it
//      V <0-30>\n    set the volume
//
// Wiring: Uno D1 -> 1 kOhm -> CYD GPIO27 (CN1), 2 kOhm from GPIO27 to GND.
// CYD GPIO22 (CN1) -> Uno D0 directly. Uno GND -> CYD GND.
// DFPlayer TX -> D2, D3 -> 1 kOhm -> DFPlayer RX, speaker on SPK_1/SPK_2.
#include <Arduino.h>
#include <DFRobotDFPlayerMini.h>
#include <SoftwareSerial.h>

#include "config.h"

static SoftwareSerial dfSerial(PIN_DF_RX, PIN_DF_TX);
static DFRobotDFPlayerMini dfPlayer;
static bool dfOk;

static uint32_t lastSend;

static char cmd[12];
static uint8_t cmdLen;
static bool cmdOverflow;

static void runCommand() {
  cmd[cmdLen] = '\0';
  char op = cmd[0];
  if ((op != 'P' && op != 'A' && op != 'M' && op != 'V') || cmd[1] != ' ') return;
  const char *p = cmd + 2;
  if (*p < '0' || *p > '9') return;
  int v = 0;
  while (*p >= '0' && *p <= '9') {
    v = v * 10 + (*p - '0');
    if (v > 255) return;
    p++;
  }
  if (*p != '\0' || !dfOk) return;
  // Each command is 10 bytes over SoftwareSerial (~10 ms with interrupts
  // off) plus the library's short pause. The CYD rate-limits its requests,
  // so link bytes are not lost meanwhile.
  if (op == 'P') {
    if (v >= 1) dfPlayer.playMp3Folder(v);
  } else if (op == 'A') {
    if (v >= 1) dfPlayer.advertise(v);
  } else if (op == 'M') {
    if (v >= 1) {
      dfPlayer.playMp3Folder(v);
      dfPlayer.enableLoop();  // repeat the current track
    } else {
      dfPlayer.stop();
    }
  } else {
    dfPlayer.volume(v > 30 ? 30 : v);
  }
}

static void pollCommands() {
  while (Serial.available() > 0) {
    char c = (char)Serial.read();
    if (c == '\n') {
      if (!cmdOverflow && cmdLen) runCommand();
      cmdLen = 0;
      cmdOverflow = false;
    } else if (c != '\r') {
      if (cmdLen < sizeof cmd - 1) {
        cmd[cmdLen++] = c;
      } else {
        cmdOverflow = true;
      }
    }
  }
}

void setup() {
  pinMode(PIN_JOY_SW, INPUT_PULLUP);
  pinMode(PIN_FLAG, INPUT_PULLUP);
  Serial.begin(LINK_BAUD);

  dfSerial.begin(9600);
  // isACK=false: the library never waits for replies during play. With ACK
  // off, begin() always returns true, so check the player's startup message
  // ourselves to see whether the module and SD card are there. With
  // doReset=true this waits for the module to boot (about 1-2 s; longer if
  // it is missing).
  dfPlayer.begin(dfSerial, /*isACK=*/false, /*doReset=*/true);
  uint8_t type = dfPlayer.readType();
  dfOk = type == DFPlayerCardOnline || type == DFPlayerUSBOnline ||
         type == DFPlayerCardUSBOnline;
  if (dfOk) dfPlayer.volume(AUDIO_VOLUME);

  // Drop anything the CYD sent while the DFPlayer was starting up.
  while (Serial.available() > 0) Serial.read();
}

void loop() {
  pollCommands();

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
  Serial.print(' ');
  Serial.print(dfOk ? '1' : '0');
  Serial.print('\n');
}
