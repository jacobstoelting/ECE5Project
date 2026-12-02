// Game state machine (spec section 6): ties board, display, input, heart,
// and audio together. Call gameInit() once after the other modules' init
// functions, then gameUpdate() every loop() pass after their update functions.
#ifndef GAME_H
#define GAME_H

void gameInit();
void gameUpdate();

#endif
