// Stage 3 audio test: pio run -e test_audio -t upload
//
// Needs: the Uno running uno_controller with the DFPlayer Mini, its SD card
// (/mp3/0001.mp3 ... 0005.mp3) and the speaker on SPK_1/SPK_2, and both link
// wires (Uno D1 -> CYD IO27, CYD IO22 -> Uno D0). Serial (USB) at 115200
// prints every action and whether the Uno reports its DFPlayer working.
// The screen is not used.
//
//   Flag button     -> play the next sound (1, 2, 3, 4, 5, 1, ...)
//   Joystick press  -> replay the current sound
//   Joystick up     -> volume +1        Joystick down -> volume -1
//   Joystick right  -> explosion (3), then lose jingle (4) after EXPLOSION_SOUND_MS
//   Joystick left   -> five reveal sounds in a row (rate limit: only the first plays)
//
// Find a comfortable volume and set AUDIO_VOLUME in config.h to it.
#include <Arduino.h>

#include "audio.h"
#include "config.h"
#include "input.h"

static uint8_t track = 0;
static uint8_t volume = AUDIO_VOLUME;

static const char *const NAMES[] = {"", "reveal", "flag", "explosion", "lose", "win"};

static void play(uint8_t t) {
  Serial.print(F("Play sound "));
  Serial.print(t);
  Serial.print(F(" ("));
  Serial.print(NAMES[t]);
  Serial.println(F(")"));
  audioPlay(t);
}

void setup() {
  Serial.begin(115200);
  Serial.println(F("BOOT: stage 3 audio test"));
  inputInit();

  audioInit();
  Serial.print(F("Volume "));
  Serial.println(volume);
}

static int8_t audioWasOk = -1;

void loop() {
  inputUpdate();
  audioUpdate();

  if ((int8_t)audioOk() != audioWasOk) {
    audioWasOk = audioOk();
    if (audioWasOk) {
      Serial.println(F("AUDIO OK: the Uno reports DFPlayer + SD card ready"));
    } else if (inputLinkOk()) {
      Serial.println(F("AUDIO DOWN: link up, but the Uno found no DFPlayer or SD card"));
    } else {
      Serial.println(F("AUDIO DOWN: no link from the Uno"));
    }
  }

  if (inputFlagPressed()) {
    track = track % 5 + 1;
    play(track);
  }
  if (inputRevealPressed() && track) play(track);

  switch (inputDir()) {
    case DIR_UP:
    case DIR_DOWN: {
      bool up = inputDir() == DIR_UP;
      if (up && volume < 30) volume++;
      if (!up && volume > 0) volume--;
      audioSetVolume(volume);
      Serial.print(F("Volume "));
      Serial.println(volume);
      break;
    }
    case DIR_RIGHT:
      play(TRK_EXPLODE);
      audioPlayAfter(TRK_LOSE, EXPLOSION_SOUND_MS);
      Serial.println(F("  lose jingle queued"));
      break;
    case DIR_LEFT:
      Serial.println(F("Five reveal requests in a row (expect one sound)"));
      for (uint8_t i = 0; i < 5; i++) audioPlay(TRK_REVEAL);
      break;
    default:
      break;
  }
}
