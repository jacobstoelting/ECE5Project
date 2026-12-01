// Stage 3 audio test: pio run -e test_audio -t upload
//
// Needs: the 8 Ohm speaker on the CYD's 2-pin "SPEAK" connector, and the Uno
// controller linked for the joystick and buttons. Serial (USB) at 115200
// prints every action. The screen is not used.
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

void loop() {
  inputUpdate();
  audioUpdate();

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
