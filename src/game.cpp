#include "game.h"

#include <Arduino.h>
#include <esp_random.h>

#include "audio.h"
#include "board.h"
#include "config.h"
#include "display.h"
#include "heart.h"
#include "input.h"

// Debug output on the CYD's USB serial (spec 11).
#if DEBUG_SERIAL
#define DBG(x) Serial.print(x)
#define DBGLN(x) Serial.println(x)
#else
#define DBG(x)
#define DBGLN(x)
#endif

#define CAL_DRAW_MS 250UL
#define TIMER_DRAW_MS 100UL
#define RECAL_HOLD_MS 2000UL

enum State : uint8_t {
  ST_BOOT, ST_CALIBRATE, ST_CAL_FAIL, ST_READY, ST_PLAYING, ST_EXPLODING, ST_LOST, ST_WON,
  ST_MODE_SELECT
};

// ---------- modes ----------

struct Mode {
  uint8_t cols, rows, cellPx, mines;
  uint32_t tMaxMs, tMinMs, fixedMs;
};

static const Mode MODES[] = {
  {COLS, ROWS, CELL_PX, MINE_COUNT, T_MAX_MS, T_MIN_MS, FIXED_MOVE_MS},
  {EASY_COLS, EASY_ROWS, EASY_CELL_PX, EASY_MINE_COUNT, EASY_T_MAX_MS, EASY_T_MIN_MS, EASY_FIXED_MOVE_MS},
};
#define MODE_COUNT 2

static_assert(EASY_COLS * EASY_ROWS <= COLS * ROWS, "Easy board must not be bigger than Normal");
static_assert(EASY_COLS * EASY_CELL_PX <= 320 && EASY_ROWS * EASY_CELL_PX <= 240 - STATUS_H,
              "Easy board must fit on the screen");

static uint8_t mode = 0;  // index into MODES; Normal at power-on

static void applyMode(uint8_t m) {
  mode = m;
  const Mode &md = MODES[m];
  boardSetSize(md.cols, md.rows);
  displaySetLayout(md.cols, md.rows, md.cellPx);
  heartSetMoveTimes(md.tMaxMs, md.tMinMs, md.fixedMs);
}

// ---------- menus ----------

static const __FlashStringHelper *const END_ITEMS[] = {F("PLAY AGAIN"), F("CHANGE MODE")};
static const __FlashStringHelper *const MODE_ITEMS[] = {F("NORMAL"), F("EASY")};
#define END_PLAY_AGAIN 0
#define END_CHANGE_MODE 1

static uint8_t menuSel;
static bool menuShown;
static bool openingMenu;  // mode menu at power-on: calibrate after choosing

// Up/down (or left/right) moves the highlight.
static void menuNavigate(uint8_t count) {
  Dir d = inputDir();
  uint8_t sel = menuSel;
  if ((d == DIR_UP || d == DIR_LEFT) && sel > 0) sel--;
  if ((d == DIR_DOWN || d == DIR_RIGHT) && sel + 1 < count) sel++;
  if (sel != menuSel) {
    displayMenuSelect(menuSel, sel);
    menuSel = sel;
  }
}

static State state;
static uint32_t stateAt;   // millis() when the current state began
static uint32_t lastDraw;  // last calibration-screen or timer-bar update

static uint8_t cursor;

// Move timer (spec 7.3): set at the start of each move.
static uint32_t deadline;
static uint32_t moveTotal;
static bool linkWasOk;
static uint32_t linkLostAt;

static uint32_t gameStart;  // first reveal, for the CLEARED time

// Explosion (EXPLODING state).
static uint8_t blastIdx;   // where the fireball is centered
static uint8_t lostIdx;    // the mine that was hit, NO_CELL on a timeout
static bool timedOut;
static uint8_t frame;
static uint32_t frameAt;

static bool recalArmed;  // both buttons were released since the last recalibration

static void enter(State s);

// ---------- move timer ----------

static void startMove(uint32_t now) {
  moveTotal = heartMoveTimeMs();
  deadline = now + moveTotal;
  DBG(F("move "));
  DBG(moveTotal);
  DBGLN(heartUsingFallback() ? F(" ms (fixed)") : F(" ms"));
}

// Freezes the timer while the Uno link is down (Uno unplugged or resetting):
// the player cannot move, so the time they lose is added back.
static void pauseTimerWhileLinkDown(uint32_t now) {
  bool ok = inputLinkOk();
  if (!ok && linkWasOk) linkLostAt = now;
  if (ok && !linkWasOk) deadline += now - linkLostAt;
  linkWasOk = ok;
}

static void drawTimer(uint32_t now) {
  if (now - lastDraw < TIMER_DRAW_MS) return;
  lastDraw = now;
  uint32_t at = linkWasOk ? now : linkLostAt;  // frozen while the link is down
  uint32_t left = (int32_t)(deadline - at) > 0 ? deadline - at : 0;
  displayTimerBar(left, moveTotal, heartUsingFallback());
  displayStatusHeart(heartBpm());
}

// ---------- cursor ----------

static void moveCursor(Dir d) {
  uint8_t r = cellRow(cursor), c = cellCol(cursor);
  if (d == DIR_UP && r > 0) r--;
  else if (d == DIR_DOWN && r < boardRows - 1) r++;
  else if (d == DIR_LEFT && c > 0) c--;
  else if (d == DIR_RIGHT && c < boardCols - 1) c++;
  else return;  // at the edge: no wrap
  cursor = cellIndex(r, c);
  displaySetCursor(cursor);
}

// ---------- moves ----------

static void lose(uint8_t mineIdx, bool timeout) {
  lostIdx = mineIdx;
  timedOut = timeout;
  blastIdx = timeout ? cursor : mineIdx;
  enter(ST_EXPLODING);
}

// Handles a reveal or chord result. Returns true if the game ended.
static bool afterReveal(RevealResult r, uint8_t mineIdx, uint32_t now) {
  if (r == REVEAL_NONE) return false;
  if (r == REVEAL_MINE) {
    lose(mineIdx, false);
    return true;
  }
  if (boardIsWon()) {
    // Only the win sound: the DFPlayer drops a command sent right after another.
    enter(ST_WON);
    return true;
  }
  audioPlay(TRK_REVEAL);
  startMove(now);
  return false;
}

static void doFlag(uint32_t now, bool timed) {
  if (!boardToggleFlag(cursor)) return;
  displayDrawCell(cursor);
  displayStatusMines(boardMinesLeft());
  audioPlay(TRK_FLAG);
  if (timed) startMove(now);  // flags count as a move (spec 5.3)
}

// ---------- states ----------

static void enter(State s) {
  state = s;
  stateAt = lastDraw = millis();

  switch (s) {
    case ST_BOOT:
      // Opening screen: title and the mode menu.
      DBGLN(F("state BOOT"));
      displayOpeningScreen();
      openingMenu = true;
      enter(ST_MODE_SELECT);
      return;

    case ST_CALIBRATE:
      DBGLN(F("state CALIBRATE"));
      displayCalibrateScreen();
      displayCalibrateUpdate(heartBpm(), 0, 0);
      heartCalStart();
      break;

    case ST_CAL_FAIL:
      DBGLN(F("state CAL_FAIL"));
      displayCalFailScreen();
      break;

    case ST_READY:
      DBGLN(F("state READY"));
      boardReset();
      cursor = cellIndex(boardRows / 2, boardCols / 2);
      displayNewGame(cursor);
      displayStatusMines(boardMinesLeft());
      displayStatusHeart(heartBpm());
      audioMusic(true);
      displayTimerBarEmpty();
      break;

    case ST_PLAYING:
      DBGLN(F("state PLAYING"));
      gameStart = stateAt;
      linkWasOk = true;
      break;

    case ST_EXPLODING:
      DBGLN(timedOut ? F("state EXPLODING (timeout)") : F("state EXPLODING (mine)"));
      displaySetCursor(NO_CELL);
      audioPlay(TRK_EXPLODE);
      audioPlayAfter(TRK_LOSE, EXPLOSION_SOUND_MS);
      frame = 0;
      frameAt = stateAt;
      break;

    case ST_LOST:
      DBGLN(F("state LOST"));
      menuSel = END_PLAY_AGAIN;
      menuShown = false;  // shown once the board has been seen briefly
      break;

    case ST_MODE_SELECT:
      DBGLN(F("state MODE_SELECT"));
      menuSel = mode;
      displayMenu(openingMenu ? F("CHOOSE MODE") : F("MODE"), MODE_ITEMS, MODE_COUNT, menuSel);
      break;

    case ST_WON: {
      DBGLN(F("state WON"));
      displaySetCursor(NO_CELL);
      boardFlagAllMines(displayDrawCell);
      displayStatusMines(boardMinesLeft());
      uint32_t secs = (stateAt - gameStart) / 1000;
      displayBanner(F("CLEARED"), secs > 32767 ? 32767 : (int16_t)secs);
      audioPlay(TRK_WIN);
      menuSel = END_PLAY_AGAIN;
      menuShown = false;
      break;
    }
  }
}

// Both buttons held RECAL_HOLD_MS in READY, LOST, or WON reruns calibration.
static bool checkRecalibrate() {
  uint32_t held = inputBothHeldMs();
  if (held == 0) {
    recalArmed = true;
    return false;
  }
  if (!recalArmed || held < RECAL_HOLD_MS) return false;
  recalArmed = false;
  audioCancelQueued();
  enter(ST_CALIBRATE);
  return true;
}

static void updateReady(uint32_t now) {
  if (checkRecalibrate()) return;
  Dir d = inputDir();
  if (d != DIR_NONE) moveCursor(d);

  // While the other button is down the player may be starting the
  // two-button recalibration hold, so a press does nothing.
  if (inputFlagPressed() && !inputBothHeldMs()) doFlag(now, false);

  if (inputRevealPressed() && !inputBothHeldMs() && !isFlagged(cursor)) {
    boardPlaceMines(cursor, MODES[mode].mines, esp_random());
    uint8_t mineIdx = NO_CELL;
    RevealResult r = boardReveal(cursor, displayDrawCell, &mineIdx);
    enter(ST_PLAYING);
    afterReveal(r, mineIdx, now);
  }
}

static void updatePlaying(uint32_t now) {
  pauseTimerWhileLinkDown(now);

  Dir d = inputDir();
  if (d != DIR_NONE) moveCursor(d);

  if (inputRevealPressed()) {
    uint8_t mineIdx = NO_CELL;
    RevealResult r;
#if ENABLE_CHORD
    if (isRevealed(cursor)) {
      r = boardChord(cursor, displayDrawCell, &mineIdx);
    } else
#endif
    {
      r = boardReveal(cursor, displayDrawCell, &mineIdx);
    }
    if (afterReveal(r, mineIdx, now)) return;
  }

  if (inputFlagPressed()) doFlag(now, true);

  if (linkWasOk && (int32_t)(now - deadline) >= 0) {
    displayTimerBar(0, moveTotal, heartUsingFallback());
    lose(NO_CELL, true);
    return;
  }
  drawTimer(now);
}

static void updateExploding(uint32_t now) {
  if (frame > 0 && now - frameAt < EXPLOSION_FRAME_MS) return;
  frameAt = now;
  if (displayExplosionFrame(blastIdx, frame)) {
    displayGameOver(lostIdx);
    boardRevealAllMines(displayDrawCell);
    displayBanner(timedOut ? F("TOO SLOW") : F("BOOM"), -1);
    enter(ST_LOST);
    return;
  }
  frame++;
}

static void updateCalibrate(uint32_t now) {
  if (heartCalibrating()) {
    if (now - lastDraw >= CAL_DRAW_MS) {
      lastDraw = now;
      displayCalibrateUpdate(heartBpm(), heartCalProgress(), heartCalBeats());
    }
    return;
  }
  bool ok = heartCalSucceeded();
  DBG(F("calibration "));
  DBG(ok ? F("OK, rest BPM ") : F("FAILED, readings "));
  DBGLN(ok ? heartRestBpm() : heartCalBeats());
  if (ok) {
    heartSetFixedTimer(false);
    enter(ST_READY);
  } else {
    enter(ST_CAL_FAIL);
  }
}

// After a win or loss: the finished board stays visible for END_MENU_DELAY_MS,
// then a menu offers PLAY AGAIN or CHANGE MODE.
#define END_MENU_DELAY_MS 1500UL

static void updateEndMenu(uint32_t now) {
  if (checkRecalibrate()) return;
  if (!menuShown) {
    // A press skips the wait.
    if (now - stateAt < END_MENU_DELAY_MS && !inputRevealPressed()) return;
    menuShown = true;
    displayMenu(state == ST_WON ? F("YOU WIN") : F("GAME OVER"), END_ITEMS, 2, menuSel);
    return;
  }
  menuNavigate(2);
  if (inputRevealPressed() && !inputBothHeldMs()) {
    if (menuSel == END_PLAY_AGAIN) {
      enter(ST_READY);
    } else {
      enter(ST_MODE_SELECT);
    }
  }
}

// ---------- public ----------

void gameInit() {
  recalArmed = true;
  applyMode(0);
  enter(ST_BOOT);
}

void gameUpdate() {
  uint32_t now = millis();

  switch (state) {
    case ST_BOOT:  // passes straight to ST_MODE_SELECT
      break;

    case ST_CALIBRATE:
      updateCalibrate(now);
      break;

    case ST_CAL_FAIL:
      if (inputRevealPressed()) {
        enter(ST_CALIBRATE);
      } else if (inputFlagPressed()) {
        heartSetFixedTimer(true);
        enter(ST_READY);
      }
      break;

    case ST_READY:
      updateReady(now);
      break;

    case ST_PLAYING:
      updatePlaying(now);
      break;

    case ST_EXPLODING:
      updateExploding(now);
      break;

    case ST_LOST:
    case ST_WON:
      updateEndMenu(now);
      break;

    case ST_MODE_SELECT:
      menuNavigate(MODE_COUNT);
      if (inputRevealPressed()) {
        DBG(F("mode "));
        DBGLN(menuSel == 0 ? F("NORMAL") : F("EASY"));
        applyMode(menuSel);
        if (openingMenu) {
          openingMenu = false;
          enter(ST_CALIBRATE);
        } else {
          enter(ST_READY);
        }
      }
      break;
  }
}
