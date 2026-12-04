// Every pin, tunable constant, and track number lives here (spec section 12).
#ifndef CONFIG_H
#define CONFIG_H

// Two boards (spec section 2):
//   ESP32-2432S028R ("CYD"): runs the game and screen, and reads the
//     Garmin watch over Bluetooth LE.
//   Arduino Uno: reads the joystick and flag button and streams them to the
//     CYD, and plays sounds on a DFPlayer Mini when the CYD asks
//     (src/uno/controller.cpp).

// ---- CYD pins (fixed by the board) ----
#define PIN_TFT_SCK 14   // screen on the HSPI bus
#define PIN_TFT_MOSI 13
#define PIN_TFT_MISO 12
#define PIN_TFT_CS 15
#define PIN_TFT_DC 2
#define PIN_TFT_RST -1   // tied to the ESP32 reset on the board
#define PIN_TFT_BL 21    // backlight, HIGH = on
#define TFT_SPI_HZ 40000000UL  // drop to 27000000 if the picture glitches
#define TFT_INVERT 0  // set 1 if colors show inverted (some CYD panels)
#define PIN_LINK_RX 27   // CN1 connector: Uno D1 (TX) through a 1k/2k divider
#define PIN_LINK_TX 22   // CN1 connector: straight to Uno D0 (RX)

// ---- Uno controller pins ----
#define PIN_JOY_X A0
#define PIN_JOY_Y A1
#define PIN_JOY_SW 5
#define PIN_FLAG 4
#define PIN_DF_RX 2      // Uno receives from DFPlayer TX
#define PIN_DF_TX 3      // Uno -> 1 kOhm -> DFPlayer RX

// ---- Uno <-> CYD link ----
// Uno -> CYD every LINK_PERIOD_MS: "S <x> <y> <reveal> <flag> <audio>\n":
// raw joystick readings (0-1023), button states (1 = down), and 1 if the
// DFPlayer and its SD card answered at startup.
// CYD -> Uno when needed: "P <track>\n" plays /mp3/<track>.mp3 on the
// DFPlayer, "V <0-30>\n" sets its volume.
#define LINK_BAUD 115200
#define LINK_PERIOD_MS 20
#define LINK_LOST_MS 250UL  // no line this long: stick centered, buttons up

// Board (Normal mode). The largest board; it fills the screen.
#define COLS 16
#define ROWS 11
#define CELL_PX 20
#define STATUS_H 20
#define MINE_COUNT 28
#define ENABLE_CHORD 1

// Easy mode: fewer, bigger squares (centered on screen) and more time per move.
#define EASY_COLS 10
#define EASY_ROWS 6
#define EASY_CELL_PX 32
#define EASY_MINE_COUNT 8
#define EASY_T_MAX_MS 15000L
#define EASY_T_MIN_MS 6000L
#define EASY_FIXED_MOVE_MS 12000L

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

// Audio: DFPlayer Mini on the Uno. SD card: /mp3/0001.mp3 ... 0006.mp3, and
// copies of 0001-0005 in /ADVERT (effects played over the music).
#define AUDIO_VOLUME 17       // DFPlayer volume, 0-30 (the Uno sets it at startup)
#define AUDIO_MIN_GAP_MS 60UL // drop non-critical sounds sent closer together than this
#define TRK_REVEAL 1
#define TRK_FLAG 2
#define TRK_EXPLODE 3
#define TRK_LOSE 4
#define TRK_WIN 5
#define TRK_MUSIC 6           // background music, looped during a game
#define MUSIC_ENABLE 1        // 0 = no background music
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
