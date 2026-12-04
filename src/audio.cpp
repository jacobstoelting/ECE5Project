#include "audio.h"

#include <Arduino.h>

#include "config.h"
#include "input.h"

// The speaker hangs off a DFPlayer Mini on the Uno. This side only sends
// short text commands on Serial2's TX (PIN_LINK_TX -> Uno D0):
//   "P <track>\n"  play /mp3/<track>.mp3 (cuts off the current sound)
//   "A <track>\n"  play /ADVERT/<track>.mp3 over the music (music resumes)
//   "M <track>\n"  loop /mp3/<track>.mp3 as background music; "M 0" stops it
//   "V <0-30>\n"   set the volume
// Nothing here blocks: each command is a few bytes into the UART buffer.

static uint32_t lastSentAt;
static bool sentAny;

static bool musicOn;

static uint8_t queuedTrack;  // 0 = nothing queued
static uint32_t queuedAt;

bool audioInit() {
  inputInit();  // starts Serial2 in both directions; no-op if already started
  return true;
}

bool audioOk() { return inputLinkAudioOk(); }

static bool important(uint8_t track) {
  return track == TRK_EXPLODE || track == TRK_LOSE || track == TRK_WIN;
}

void audioPlay(uint8_t track) {
  if (track == 0 || track > TRK_WIN) return;
  uint32_t now = millis();
  if (sentAny && now - lastSentAt < AUDIO_MIN_GAP_MS && !important(track)) return;
  lastSentAt = now;
  sentAny = true;
  // Over the music, small sounds play as DFPlayer "adverts" so the music
  // resumes afterward. The end-of-game sounds replace the music.
  if (musicOn && !important(track)) {
    Serial2.print(F("A "));
    Serial2.print(track);
    Serial2.print('\n');
    return;
  }
  musicOn = false;
  Serial2.print(F("P "));
  Serial2.print(track);
  Serial2.print('\n');
}

void audioMusic(bool on) {
#if !MUSIC_ENABLE
  on = false;
#endif
  if (on == musicOn) return;
  musicOn = on;
  Serial2.print(F("M "));
  Serial2.print(on ? TRK_MUSIC : 0);
  Serial2.print('\n');
}

void audioPlayAfter(uint8_t track, uint32_t ms) {
  queuedTrack = track;
  queuedAt = millis() + ms;
}

void audioCancelQueued() { queuedTrack = 0; }

void audioUpdate() {
  if (queuedTrack && (int32_t)(millis() - queuedAt) >= 0) {
    uint8_t t = queuedTrack;
    queuedTrack = 0;
    audioPlay(t);
  }
}

void audioSetVolume(uint8_t volume) {
  if (volume > 30) volume = 30;
  Serial2.print(F("V "));
  Serial2.print(volume);
  Serial2.print('\n');
}
