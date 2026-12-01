// Joystick and button input (spec section 10). The joystick and flag button
// are wired to the Uno, which streams them to the CYD over Serial2.
// Serial2 also sends sound commands to the Uno (audio.cpp).
// Call inputUpdate() once per loop(); the event getters then report what
// happened during that update. Events are cleared at the start of the next
// inputUpdate(), so read them in the same loop pass.
#ifndef INPUT_H
#define INPUT_H

#include <stdint.h>

enum Dir : uint8_t { DIR_NONE, DIR_UP, DIR_DOWN, DIR_LEFT, DIR_RIGHT };

// Starts the Uno link on Serial2 (both directions). Safe to call twice.
// The joystick's resting position is sampled as its center from the first
// link lines, so leave the stick untouched at power-on.
void inputInit();

// True while link lines are arriving from the Uno (one at least every
// LINK_LOST_MS). While false, the stick reads centered and buttons up.
bool inputLinkOk();
uint32_t inputLinkLines();  // good lines received since boot (for tests)

// True while the link is up and the Uno reports its DFPlayer and SD card
// answered at startup.
bool inputLinkAudioOk();

void inputUpdate();

// True on the update where the button's debounced press edge happened.
bool inputRevealPressed();  // joystick push
bool inputFlagPressed();    // flag button

// One cursor step: fires at once when the stick leaves the dead zone, then
// auto-repeats (JOY_REPEAT_DELAY_MS, then every JOY_REPEAT_RATE_MS) while
// held. Only the dominant axis counts, so there are no diagonal steps.
Dir inputDir();

// How long both buttons have been held together (0 if not both down).
uint32_t inputBothHeldMs();

// Raw axis readings after swap/invert, and the calibrated center (for tests).
int16_t inputRawX();
int16_t inputRawY();
int16_t inputCenterX();
int16_t inputCenterY();

#endif
