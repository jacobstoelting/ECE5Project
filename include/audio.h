// Sound effects (spec 8). The CYD sends "P <track>" commands over the link to
// the Uno, which plays /mp3/<track>.mp3 on the DFPlayer Mini. Includes a
// non-blocking one-slot delay queue.
#ifndef AUDIO_H
#define AUDIO_H

#include <stdint.h>

// Starts the link (same as inputInit(); either order works). Returns true.
bool audioInit();

// True while the Uno reports its DFPlayer and SD card are working.
bool audioOk();

// Plays sound <track> (TRK_* in config.h) now. While the music is on, the
// reveal and flag sounds play over it; the explosion, lose, and win tracks stop
// the music. Requests less than AUDIO_MIN_GAP_MS after the previous one are
// dropped, except the explosion, lose, and win tracks.
void audioPlay(uint8_t track);

// Starts (true) or stops (false) the looping background music TRK_MUSIC.
// Does nothing if it is already in that state or MUSIC_ENABLE is 0.
void audioMusic(bool on);

// Queues one track to play `ms` from now (replaces any queued track).
void audioPlayAfter(uint8_t track, uint32_t ms);

// Cancels a queued track.
void audioCancelQueued();

// Call every loop(): fires the queued track when its time comes.
void audioUpdate();

// Changes the DFPlayer volume (0-30) at runtime; used by the stage 3 test.
// The Uno starts at AUDIO_VOLUME after each reset.
void audioSetVolume(uint8_t volume);

#endif
