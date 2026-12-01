// Sound effects on the CYD's onboard speaker amplifier, with a non-blocking
// one-slot delay queue (spec 8). Tracks are built-in tone sequences.
#ifndef AUDIO_H
#define AUDIO_H

#include <stdint.h>

// Sets up the PWM output on PIN_SPEAKER. Always returns true.
bool audioInit();
bool audioOk();

// Plays sound <track> (TRK_* in config.h) now, cutting off whatever is playing. Requests
// less than AUDIO_MIN_GAP_MS after the previous one are dropped, except the
// explosion, lose, and win tracks.
void audioPlay(uint8_t track);

// Queues one track to play `ms` from now (replaces any queued track).
void audioPlayAfter(uint8_t track, uint32_t ms);

// Cancels a queued track.
void audioCancelQueued();

// Call every loop(): fires the queued track when its time comes.
void audioUpdate();

// Changes the volume (0-30) at runtime; used by the stage 3 test.
// 0 = silent.
void audioSetVolume(uint8_t volume);

#endif
