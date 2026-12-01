// Every pin, tunable constant, and track number lives here (spec section 12).
#ifndef CONFIG_H
#define CONFIG_H

// Two boards (spec section 2):
//   ESP32-2432S028R ("CYD"): runs the game, screen, sound, and reads the
//     Garmin watch over Bluetooth LE.
//   Arduino Uno: input controller only. Reads the joystick and flag button
//     and streams them to the CYD over one serial wire (src/uno/controller.cpp).

// ---- CYD pins (fixed by the board) ----
#define PIN_TFT_SCK 14   // screen on the HSPI bus
#define PIN_TFT_MOSI 13
#define PIN_TFT_MISO 12
#define PIN_TFT_CS 15
#define PIN_TFT_DC 2
#define PIN_TFT_RST -1   // tied to the ESP32 reset on the board
#define PIN_TFT_BL 21    // backlight, HIGH = on
#define PIN_SPEAKER 26   // onboard amplifier -> "SPEAK" connector
#define TFT_SPI_HZ 40000000UL  // drop to 27000000 if the picture glitches
#define TFT_INVERT 0  // set 1 if colors show inverted (some CYD panels)
#define PIN_LINK_RX 27   // CN1 connector: Uno D1 (TX) through a 1k/2k divider

// ---- Uno controller pins ----
#define PIN_JOY_X A0
#define PIN_JOY_Y A1
#define PIN_JOY_SW 4
#define PIN_FLAG 5

// ---- Uno -> CYD link ----
// The Uno sends "S <x> <y> <reveal> <flag>\n" every LINK_PERIOD_MS: raw
// joystick readings (0-1023) and button states (1 = down).
#define LINK_BAUD 115200
#define LINK_PERIOD_MS 20
#define LINK_LOST_MS 250UL  // no line this long: stick centered, buttons up

// Board
#define COLS 16
#define ROWS 11
#define CELL_PX 20
#define STATUS_H 20
#define MINE_COUNT 28
#define ENABLE_CHORD 1

// Heart timer
#define CAL_MS 15000UL
#define IBI_MIN_MS 300
#define IBI_MAX_MS 1500
#define HR_LOST_MS 3000UL
#define T_MAX_MS 10000L
#define T_MIN_MS 3000L
#define T_SLOPE_MS_PER_BPM 200L
#define FIXED_MOVE_MS 8000L

// Garmin watch over Bluetooth LE (standard Heart Rate service 0x180D).
// Connect only to a device whose advertised name contains WATCH_NAME;
// "" = the first heart-rate broadcaster found.
#define WATCH_NAME ""
#define BLE_CAL_MIN_READINGS 10 // watch readings (about 1 per second) needed in CAL_MS
#define BLE_BPM_MIN 40          // readings outside this range count as "no signal"
#define BLE_BPM_MAX 200

// Audio: tones on the CYD's onboard amplifier (GPIO26), no SD card.
#define AUDIO_VOLUME 20       // 0-30; maps to PWM duty, so it is a rough loudness
#define AUDIO_MIN_GAP_MS 60UL // drop non-critical sounds sent closer together than this
#define TRK_REVEAL 1
#define TRK_FLAG 2
#define TRK_EXPLODE 3
#define TRK_LOSE 4
#define TRK_WIN 5
#define EXPLOSION_SOUND_MS 1500UL

// Explosion animation: frames x frame time ~ EXPLOSION_SOUND_MS
#define EXPLOSION_FRAMES 8
#define EXPLOSION_FRAME_MS 190UL

// Input
#define JOY_DEADZONE 200
#define JOY_REPEAT_DELAY_MS 350
#define JOY_REPEAT_RATE_MS 120
#define BTN_DEBOUNCE_MS 25
#define JOY_INVERT_X 0
#define JOY_INVERT_Y 0
#define JOY_SWAP_XY 0

#define DEBUG_SERIAL 0

#endif
