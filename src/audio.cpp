#include "audio.h"

#include <Arduino.h>

#include "config.h"

// Sound effects as short tone sequences on the CYD's onboard amplifier
// (GPIO26 -> "SPEAK" connector). A PWM square wave from the ESP32's LEDC
// peripheral drives the amplifier; no SD card or MP3 files are needed.
// audioUpdate() steps through the notes, so nothing blocks.

struct Note {
  uint16_t hz;  // 0 = rest; NOISE = random pitch each step (explosion)
  uint16_t ms;
};

#define NOISE 0xFFFF
#define END {0, 0}

static const Note SND_REVEAL[] = {{1320, 25}, {1760, 25}, END};
static const Note SND_FLAG[] = {{880, 30}, {0, 15}, {660, 40}, END};
static const Note SND_EXPLODE[] = {
  {NOISE, 400}, {NOISE, 400}, {NOISE, 350}, {NOISE, 300}, END};
static const Note SND_LOSE[] = {
  {523, 180}, {0, 30}, {466, 180}, {0, 30}, {392, 180}, {0, 30}, {262, 500}, END};
static const Note SND_WIN[] = {
  {523, 120}, {659, 120}, {784, 120}, {1047, 250}, {0, 60}, {784, 120}, {1047, 400}, END};

static const Note *const SOUNDS[] = {nullptr, SND_REVEAL, SND_FLAG, SND_EXPLODE, SND_LOSE, SND_WIN};
#define SOUND_COUNT 6

#define LEDC_CH 0
#define LEDC_BITS 10
#define NOISE_STEP_MS 12  // new random pitch this often during NOISE

static uint16_t duty;  // 0..512 (512 = 50%, loudest square wave)

static const Note *playing;  // nullptr = silent
static uint32_t noteEnd;
static uint32_t nextNoise;
static uint16_t noiseHz;     // explosion pitch, falls as the sound goes on

static uint32_t lastSentAt;
static bool sentAny;

static uint8_t queuedTrack;  // 0 = nothing queued
static uint32_t queuedAt;

static void toneOut(uint32_t hz) {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  if (hz == 0) {
    ledcWrite(PIN_SPEAKER, 0);
    return;
  }
  ledcChangeFrequency(PIN_SPEAKER, hz, LEDC_BITS);
  ledcWrite(PIN_SPEAKER, duty);
#else
  if (hz == 0) {
    ledcWrite(LEDC_CH, 0);
    return;
  }
  ledcSetup(LEDC_CH, hz, LEDC_BITS);
  ledcWrite(LEDC_CH, duty);
#endif
}

static void startNote(uint32_t now) {
  if (playing->ms == 0) {  // END
    playing = nullptr;
    toneOut(0);
    return;
  }
  noteEnd = now + playing->ms;
  if (playing->hz == NOISE) {
    nextNoise = now;  // audioUpdate() picks pitches
  } else {
    toneOut(playing->hz);
  }
}

bool audioInit() {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcAttachChannel(PIN_SPEAKER, 1000, LEDC_BITS, LEDC_CH);
#else
  ledcSetup(LEDC_CH, 1000, LEDC_BITS);
  ledcAttachPin(PIN_SPEAKER, LEDC_CH);
#endif
  audioSetVolume(AUDIO_VOLUME);
  toneOut(0);
  return true;
}

bool audioOk() { return true; }

static bool important(uint8_t track) {
  return track == TRK_EXPLODE || track == TRK_LOSE || track == TRK_WIN;
}

void audioPlay(uint8_t track) {
  if (track == 0 || track >= SOUND_COUNT) return;
  uint32_t now = millis();
  if (sentAny && now - lastSentAt < AUDIO_MIN_GAP_MS && !important(track)) return;
  lastSentAt = now;
  sentAny = true;
  playing = SOUNDS[track];  // cuts off whatever was playing
  noiseHz = 900;
  startNote(now);
}

void audioPlayAfter(uint8_t track, uint32_t ms) {
  queuedTrack = track;
  queuedAt = millis() + ms;
}

void audioCancelQueued() { queuedTrack = 0; }

void audioUpdate() {
  uint32_t now = millis();

  if (queuedTrack && (int32_t)(now - queuedAt) >= 0) {
    uint8_t t = queuedTrack;
    queuedTrack = 0;
    audioPlay(t);
  }

  if (!playing) return;
  if ((int32_t)(now - noteEnd) >= 0) {
    playing++;
    startNote(now);
    return;
  }
  if (playing->hz == NOISE && (int32_t)(now - nextNoise) >= 0) {
    nextNoise = now + NOISE_STEP_MS;
    if (noiseHz > 120) noiseHz -= 4;  // rumble sinks over the explosion
    toneOut(random(noiseHz / 3, noiseHz));
  }
}

void audioSetVolume(uint8_t volume) {
  if (volume > 30) volume = 30;
  // Square-wave loudness grows with duty up to 50%; square it for a more even feel.
  duty = (uint16_t)((uint32_t)volume * volume * 512 / 900);
  if (playing && playing->hz != NOISE && playing->hz != 0) toneOut(playing->hz);
}
