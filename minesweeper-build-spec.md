# Build Spec: Heart-Rate Minesweeper (ESP32-2432S028R + Arduino Uno)

> **For Claude Code.** This is a PlatformIO project (`platformio.ini` at the root, code in `src/` and `include/`). Follow the module layout, the pin map, and the rules below. Build and verify in the stages of section 11, and stop after each stage so the hardware can be tested. Where this spec says "tunable", put the value in `include/config.h`.
>
> **Changed 2026-12-01:** the game moved from an Uno driving a separate ILI9341 to the **ESP32-2432S028R** ("CYD": ESP32 with a built-in 2.8" screen and speaker amplifier). The Uno stays as the joystick/flag-button controller. The 74VHC86 level shifter, the resistor-divider screen wiring, the pulse sensor, and the separate ESP32 DevKit heart-rate bridge are all retired.
>
> **Changed again 2026-12-01:** sound moved back to a **DFPlayer Mini on the Uno** (the CYD's SPEAK connector needs a cable we don't have; no soldering). The CYD sends sound commands to the Uno over a second link wire (CYD IO22 → Uno D0). The CYD's SPEAK connector and microSD slot are unused.

---

## 1. Project summary

A handheld Minesweeper game for ECE 5. The player moves a cursor with a joystick, presses the joystick to reveal a cell, and presses a separate button to flag a cell. The twist: every move has a countdown timer, and **the time allowed shrinks as the player's heart rate rises**. Heart rate comes from the player's Garmin watch, read over Bluetooth LE. If the timer runs out, the player loses with the same explosion as hitting a mine.

Two boards:
- **ESP32-2432S028R (CYD)** runs the game: screen, sound (onboard amplifier), and the Bluetooth link to the watch.
- **Arduino Uno** is the input controller: it reads the joystick and flag button and streams their raw state to the CYD over one serial wire. It runs a tiny sketch (`src/uno/controller.cpp`) and no game logic. Using the Uno avoids any soldering on the CYD, which only breaks out three spare GPIOs.

---

## 2. Hardware and pin map

### 2.1 CYD (fixed by the board)

| Function | ESP32 GPIO | Notes |
|---|---|---|
| Screen ILI9341 320×240, HSPI | SCK **14**, MOSI **13**, MISO **12**, CS **15**, DC **2**, RST none (`-1`), backlight **21** (HIGH = on) | Built in, 3.3 V, no level shifting |
| Uno link RX | **27** | On the **CN1** connector (GND, IO22, IO27, 3.3V) |
| Uno link TX | **22** | On **CN1**; straight to Uno D0 (3.3 V reads as high on the Uno) |
| Speaker amp (26), SPEAK connector | 26 | Not used (sound is on the Uno's DFPlayer) |
| Touch (XPT2046) | 25, 32, 39, 33, 36 | Not used |
| SD slot, RGB LED, light sensor | 5/18/19/23, 4/16/17, 34 | Not used |
| Spare | 35 (P3, input only) | Free for later |

**Board version:** this spec assumes the single micro-USB version, which has an ILI9341. The two-port (micro-USB + USB-C) version uses an ST7789 and needs a different driver.

### 2.2 Uno (controller)

| Part | Uno pins | Notes |
|---|---|---|
| Analog joystick | X **A0**, Y **A1**, press **5** | Powered from the Uno 5 V; press is active-low (`INPUT_PULLUP`) |
| Flag push button | **4** | To GND, active-low (`INPUT_PULLUP`) |
| Link to CYD | **D1 (TX)** | D1 → 1 kΩ → CYD GPIO27, with 2 kΩ from GPIO27 to GND (5 V → 3.3 V). Uno GND → CYD GND |
| Link from CYD | **D0 (RX)** | CYD GPIO22 → D0 directly. **Unplug before uploading to the Uno** (D0 is also its USB receive line) |
| DFPlayer Mini | TX → **D2**, **D3** → 1 kΩ → RX | `SoftwareSerial` 9600. VCC/GND from Uno 5V/GND with 470 µF at the module. Speaker on SPK_1/SPK_2 |

### 2.3 Link protocol

Every `LINK_PERIOD_MS` (20 ms) the Uno sends one line at `LINK_BAUD` (115200):

```
S <x> <y> <reveal> <flag> <audio>\n      e.g.  S 512 498 0 1 1
```

`x`, `y` = raw `analogRead` (0–1023). `reveal`, `flag` = 1 while held. `audio` = 1 if the DFPlayer and its SD card answered when the Uno started. The CYD also accepts the older 4-field line (audio = 0) and ignores anything else. If no good line arrives for `LINK_LOST_MS` (250 ms), the CYD treats the stick as centered and both buttons as up.

The CYD sends commands back on the same UART (GPIO22 → Uno D0), only when needed:

```
P <track>\n     play /mp3/<track>.mp3 on the DFPlayer (cuts off the current sound)
A <track>\n     play /ADVERT/<track>.mp3 over the music (the music pauses, then resumes)
M <track>\n     loop /mp3/<track>.mp3 as background music; M 0 stops it
V <0-30>\n      set the DFPlayer volume
```

The CYD IO22 → Uno D0 wire must be unplugged while uploading to the Uno.

### 2.4 Power

Power bank → each board on its own USB cable (two-port bank or a USB splitter). The grounds are joined through the link wiring. Keep the CYD's micro-USB free for uploads and the serial monitor.

---

## 3. Libraries

Declared in `platformio.ini`; PlatformIO installs them.

| Library | Board | Use |
|---|---|---|
| `adafruit/Adafruit GFX Library` | CYD | Drawing primitives and text |
| `adafruit/Adafruit ILI9341` | CYD | Display driver on a custom HSPI bus: `SPIClass tftSpi(HSPI); Adafruit_ILI9341 tft(&tftSpi, 2, 15, -1);` and `tftSpi.begin(14, 12, 13, 15)` before `tft.begin()` |
| `h2zero/NimBLE-Arduino` ^2.1 | CYD | Bluetooth LE client for the watch |
| `dfrobot/DFRobotDFPlayerMini` ^1.0.6 | Uno | DFPlayer Mini over `SoftwareSerial` (D2/D3) |

---

## 4. File and module structure

```
platformio.ini           // envs: cyd (game), test_display/input/audio/heart (stage tests),
                         //       uno_controller (Uno), native (PC unit tests)
include/config.h         // every pin, tunable constant, color, and sound number (both boards)
include/*.h, src/*.cpp   // CYD modules:
  board                  //   pure game logic: cells, mine placement, counts, flood fill, win check.
                         //   NO Arduino or display includes, so it is unit tested on a PC.
  display                //   all drawing: cells, cursor, status bar, screens, explosion animation
  input                  //   reads the Uno link; dead zone, auto-repeat, debouncing
  heart                  //   Garmin watch over BLE (own FreeRTOS task), calibration, move-time formula
  heart_math.h           //   pure move-time math, unit tested on a PC
  audio                  //   sends sound commands to the Uno's DFPlayer, non-blocking
  game                   //   state machine; ties the modules together (stage 5)
src/main.cpp             // CYD setup() and loop() only
src/stages/test_*.cpp    // stage test sketches (section 11)
src/uno/controller.cpp   // the Uno's whole program
test/test_board, test/test_heart_math   // PlatformIO native unit tests
README.md                // wiring, setup, build commands
```

Module rules:
- Each module exposes a small set of plain functions (`displayInit()`, `inputUpdate()`, `heartUpdate()`, …). Avoid `String` and dynamic allocation in the game loop.
- `board.cpp` only knows about cells and indices. The game layer tells `display` which cells changed.

---

## 5. Board and game rules

### 5.1 Layout
- Screen in landscape: `tft.setRotation(1)` → 320×240.
- **Status bar:** top 20 px (y = 0 to 19).
- **Board:** 16 columns × 11 rows of 20×20 px cells, from y = 20 to 239. 16 × 20 = 320, 11 × 20 = 220.
- Mine count: **28** (tunable `MINE_COUNT`). Grid size and cell size are also in `config.h`, but the code may assume they fill the screen.

### 5.1a Modes
Chosen on the opening screen, and from the end-of-game menu. Normal at power-on.

| Mode | Board | Cell | Mines | Move time (rest → floor) | Fixed timer |
|---|---|---|---|---|---|
| **Normal** | 16 × 11 | 20 px | 28 | 10 s → 3 s | 8 s |
| **Easy** | 10 × 6, centered | 32 px | 8 | 15 s → 6 s | 12 s |

Easy values are tunable (`EASY_*` in `config.h`). The board size is set at run time (`boardSetSize()`); `cells[]` stays sized for Normal, the largest board.

### 5.2 Cell storage
One byte per cell, `uint8_t cells[176]`, packed as bit fields:

| Bits | Meaning |
|---|---|
| 0 to 3 | Adjacent mine count (0 to 8) |
| 4 | Mine |
| 5 | Revealed |
| 6 | Flagged |
| 7 | Scratch bit used by flood fill ("queued") |

Use `uint8_t` cell indices (`idx = row * boardCols + col`). Provide inline helpers (`isMine(i)`, `isRevealed(i)`, `setFlag(i)`, …).

### 5.3 Rules
- **First reveal is always safe.** Mines are placed only after the first reveal, avoiding the chosen cell and its 8 neighbors (falls back to avoiding only the cell if the board is too small). Seed with `esp_random()` at that moment.
- **Reveal (joystick press):** no effect on a flagged or already revealed cell. Revealing a mine is a loss. Revealing a 0 floods outward (section 9.3).
- **Chord (optional, behind `ENABLE_CHORD` in config, default on):** pressing reveal on a revealed number whose adjacent flag count equals its number reveals all unflagged neighbors.
- **Flag (flag button):** toggles a flag on an unrevealed cell. Flags count as a move for the timer.
- **Mines-left counter** = mode's mine count − flags placed (may go negative; display it as is).
- **Win:** every non-mine cell is revealed. Auto-flag remaining mines on win.
- **Loss:** revealing a mine, or the move timer reaching 0.

---

## 6. Game state machine

```
BOOT → MODE_SELECT → CALIBRATE → (CAL_FAIL) → READY → PLAYING → EXPLODING → LOST ─┐
                                                 ▲               └──────→ WON ─────┤
                                                 │                                 ▼
                                                 └── PLAY AGAIN ─── end menu ── CHANGE MODE → MODE_SELECT → READY
```

| State | Enters when | Behavior | Leaves when |
|---|---|---|---|
| `BOOT` | Power on | Init display, input, audio, heart. Opening screen: the title. | At once → `MODE_SELECT` |
| `MODE_SELECT` | After boot, or CHANGE MODE | Menu: NORMAL / EASY, chosen with the stick (up/down) and a press. | At boot → `CALIBRATE`; from the end menu → `READY` |
| `CALIBRATE` | After boot, or retry | Screen: "Sit still and breathe normally". Live watch BPM and a 15 s progress bar. Collect watch readings. | 15 s elapsed: enough readings → `READY`; else → `CAL_FAIL` |
| `CAL_FAIL` | Not enough readings | Screen: "No watch found. Press = retry, Flag = play with fixed timer." | Press → `CALIBRATE`; flag → `READY` in fixed-timer mode |
| `READY` | New game | Draw an empty board and the status bar. Cursor at center. No timer yet. | First reveal → place mines, reveal, → `PLAYING` |
| `PLAYING` | First reveal | Cursor, reveal, flag, timer. | Mine or timeout → `EXPLODING`; win → `WON` |
| `EXPLODING` | Loss | Play sound 3, run the explosion animation at the losing cell (or the cursor, on timeout), reveal all mines, mark wrong flags. | Animation done (~1.5 s) → `LOST` |
| `LOST` | After explosion | Play sound 4. Banner "BOOM" or "TOO SLOW" in the status bar. After 1.5 s (or a press), the end menu: PLAY AGAIN / CHANGE MODE. | PLAY AGAIN → `READY` (same mode, keep calibration); CHANGE MODE → `MODE_SELECT` |
| `WON` | All safe cells revealed | Play sound 5 (only: no reveal sound for the winning reveal, since the DFPlayer drops a command sent right after another). Banner "CLEARED" with the elapsed time. End menu as in `LOST`. | As in `LOST` |

Holding **both** buttons for 2 s in `READY`, `LOST`, or `WON` reruns calibration. In `READY`, a press while the other button is already down does nothing, so hold flag first, then the stick.

While the Uno link is down during `PLAYING`, the move timer pauses.

All states are driven from `loop()`; no state may block with `delay()` except the one-time hardware init in `setup()`.

---

## 7. Heart-rate move timer

### 7.1 Watch link (`heart.cpp`)
- The player's Garmin watch (Forerunner 265S) in **Broadcast Heart Rate** mode advertises the standard Bluetooth LE Heart Rate service (`0x180D`); each notification on Heart Rate Measurement (`0x2A37`) carries the current BPM (byte 0 bit 0 set = 16-bit value), about once per second.
- `heartInit()` starts a FreeRTOS task pinned to **core 0** that scans, connects, subscribes, and rescans after a disconnect. Connecting blocks for seconds, so it must never run in `loop()` (core 1). The task shares the latest BPM, its time, a reading counter, and a connected flag through single-word `volatile` variables; no locks needed.
- `WATCH_NAME` in config: connect only to a device whose name contains it (`""` = first heart-rate broadcaster).
- A reading in `BLE_BPM_MIN`–`BLE_BPM_MAX` (40–200) is the current BPM. No averaging: the watch already smooths.
- Signal lost: no reading for `HR_LOST_MS` (3 s), an out-of-range value, or a disconnect → `heartValid() == false`.

### 7.2 Calibration
- 15 s window (`CAL_MS`). Needs at least `BLE_CAL_MIN_READINGS` (10) readings.
- `BPM_rest` = average of the readings in the window. RAM only.

### 7.3 Move time formula

$$T = \operatorname{clamp}\big(10 - 0.2\,(\text{BPM} - \text{BPM}_{\text{rest}}),\ 3,\ 10\big)\ \text{seconds}$$

- Implement in integer milliseconds: `T_ms = 10000 − 200 × (bpm − bpmRest)`, clamped to `[3000, 10000]`. Constants `T_MAX_MS`, `T_MIN_MS`, `T_SLOPE_MS_PER_BPM` in config.
- A heart rate at or below rest gives the full 10 s. +35 BPM above rest reaches the 3 s floor.
- The deadline is set at the **start** of each move: `deadline = millis() + T_ms` using the current BPM when the move begins. It is reset on every reveal or flag (including flag removal). Cursor movement alone does not reset it.
- The timer starts after the first reveal (no timer in `READY`).
- Use `(long)(millis() - deadline) >= 0` style comparisons so `millis()` rollover is safe.

### 7.4 Fixed-timer fallback
Use `FIXED_MOVE_MS` (tunable, default **8000 ms**) when either:
- the player chose fixed mode after a failed calibration, or
- during play, `heartValid()` is false (finger lifted, sensor noise). Switch back to the formula automatically once a valid average returns.

The status bar shows `HR --` and a different color for the timer bar while in fallback, so the player knows.

---

## 8. Sound

Sounds are MP3 files on the DFPlayer Mini's own microSD card, played by the Uno when the CYD sends `P`, `A`, or `M` (section 2.3). Card: FAT32, 32 GB or less, folders `/mp3` and `/ADVERT`.

| File | Event |
|---|---|
| `/mp3/0001.mp3` | Reveal (also chord, flood fill; one sound per action) |
| `/mp3/0002.mp3` | Flag placed or removed |
| `/mp3/0003.mp3` | Explosion (mine or timeout), ~1.5 s |
| `/mp3/0004.mp3` | Lose jingle, played after the explosion finishes (`EXPLOSION_SOUND_MS`, ~1500 ms) |
| `/mp3/0005.mp3` | Win |
| `/mp3/0006.mp3` | Background music, looped from the moment a new board appears until the game ends |
| `/ADVERT/0001.mp3` … `0005.mp3` | Copies of `/mp3/0001` … `0005`, played over the music |

**Background music** (`MUSIC_ENABLE`, default on): `audioMusic(true)` on entering READY sends `M 6`; the Uno plays track 6 and turns on single-track repeat. While the music is on, `audioPlay()` sends the reveal and flag sounds as `A n` (DFPlayer advert: the music pauses and resumes where it left off). The explosion, lose, and win sounds are sent as `P n`, which replaces the music; the next READY starts it again.

`audio.cpp` (CYD):
- `audioPlay(n)` sends `P n` (or `A n` over the music, see above); `P` cuts off the current sound. `audioPlayAfter(n, ms)` queues one delayed sound, fired from `audioUpdate()`.
- Rate limit: ignore a request less than `AUDIO_MIN_GAP_MS` (60 ms) after the previous one, except sounds 3, 4, 5. This also keeps commands from arriving while the Uno's `SoftwareSerial` has interrupts off.
- `audioOk()` = link up and the Uno reports `audio = 1`.
- Volume `AUDIO_VOLUME` (0–30) is set by the Uno at startup; `audioSetVolume()` sends `V n`.

`src/uno/controller.cpp` (Uno): starts the DFPlayer with a reset and checks its startup message for the SD card (a missing module adds ~2 s to boot), then runs the input stream and parses `P`/`A`/`M`/`V` lines from the hardware RX.

---

## 9. Runtime rules (must follow)

### 9.1 Memory
- The ESP32 has plenty of RAM, but keep the board compact (`uint8_t cells[176]`) and avoid `String`/heap use in the loop so timing stays steady.
- **No frame buffer.** Draw straight to the TFT.

### 9.2 Partial redraws
- Draw the full board once per game. After that, redraw only cells whose state changed, plus the old and new cursor cells.
- Cursor = a 2 px colored rectangle inside the cell. Moving it redraws the old cell, then draws the cursor on the new one.
- Status bar: redraw a field only when its value changes. Draw text with `setTextColor(fg, bg)` so it overwrites without a separate clear.
- Timer bar: a horizontal bar that shrinks. Update it at most every 100 ms and only draw the changed slice (fill the strip that just emptied).
- Cell look: unrevealed = raised gray with a lighter top-left edge; revealed = flat darker gray; numbers 1 to 8 in classic distinct colors, size-2 text centered; flag = small red triangle on a black pole; mine = black circle with spikes.

### 9.3 Iterative flood fill
- Use an explicit stack `uint8_t stack[CELLS]` (176 bytes, can be a static local in `board.cpp`). Use bit 7 of each cell as "already queued" so no index is pushed twice, then clear bit 7 at the end.
- The fill reveals cells and records which ones changed. Report them to the display through a callback or by redrawing from a changed list. Do not redraw the whole board.

### 9.4 Non-blocking loop
- `loop()` calls `inputUpdate()`, `heartUpdate()`, `audioUpdate()`, `gameUpdate()` every pass, all timed with `millis()`.
- No `delay()` after `setup()`. Animations are frame steps advanced by time.

### 9.5 Cores and tasks
- `loop()` runs on core 1. Bluetooth (NimBLE host and the `heart` task) runs on core 0.
- Data crosses cores only through the single-word `volatile` values in `heart.cpp`.

---

## 10. Input

- The joystick and buttons are read by the Uno and arrive over the link (section 2.3); `input.cpp` parses them on `Serial2` (RX = GPIO27). Joystick center is averaged from the first 8 link lines, so leave the stick alone at power-on. While the link is lost, no direction and no buttons.
- Joystick axes are raw `analogRead` values from the Uno. Center ~512, dead zone ±200 (tunable `JOY_DEADZONE`). The dominant axis wins, so only one direction per step (no diagonal moves).
- Check the axis directions on hardware; provide `JOY_INVERT_X`, `JOY_INVERT_Y`, `JOY_SWAP_XY` in config.
- Auto-repeat: first step at once, then repeat after 350 ms, then every 120 ms while held (tunable).
- Cursor stops at board edges (no wrap).
- Buttons: 25 ms debounce, events fire on the press edge. Expose `inputRevealPressed()`, `inputFlagPressed()`, `inputDir()`, `inputBothHeldMs()`, `inputLinkOk()`.

---

## 11. Build and test in stages

```
pio run -e cyd                      # game build (CYD)
pio run -e test_display -t upload   # a stage test on the CYD
pio run -e uno_controller -t upload --upload-port <Uno port>
pio test -e native                  # PC unit tests
pio device monitor -b 115200        # CYD debug output over its USB
```

Stop after each stage so the person can upload and confirm on hardware.

| Stage | What to build | How to verify |
|---|---|---|
| **0. Logic on PC** | `board.cpp`, `heart_math.h` + `test/` | `pio test -e native`. Mine count, safe first cell, neighbor counts, flood fill, win check, flags, chord, move-time formula. |
| **1. Display** | `display.cpp` + `test_display` | Every cell type, numbers, flag, mine, cursor, status bar, explosion. Check colors (set `TFT_INVERT 1` if inverted), alignment, and that the picture is stable at `TFT_SPI_HZ` (drop to 27 MHz if not). |
| **2. Input** | `uno_controller` on the Uno + `input.cpp` + `test_input` | Serial prints LINK UP, the joystick center, directions and button events; cursor moves on screen. Unplug the link wire and confirm LINK LOST and that the cursor stops. |
| **3. Audio** | `audio.cpp` + `test_audio` | Serial shows `AUDIO OK`; all five sounds play from the DFPlayer's speaker. Pick a volume and set `AUDIO_VOLUME`. |
| **4. Heart** | `heart.cpp` + `test_heart` | Watch connects within ~10 s; calibration succeeds; jumping jacks lower `T_ms`; stop broadcasting and the fallback starts within 3 s; start again and it reconnects. |
| **5. Full game** | `game.cpp` + `main.cpp` | Win, mine loss, timeout loss, fixed-timer mode, recalibration, restart. No full redraws mid-game. Game keeps running with the watch off (fixed timer) and survives an Uno reset. |
| **6. Balance** | Config only | Adjust `MINE_COUNT`, `FIXED_MOVE_MS`, slope, and floor from playtests. |

Debug output: `#define DEBUG_SERIAL 1` enables `Serial` (CYD USB, 115200) logging through a `DBG(x)` macro.

---

## 12. `config.h`

`include/config.h` is the source of truth. Key values:

```cpp
// CYD (fixed by the board)
#define PIN_TFT_SCK 14
#define PIN_TFT_MOSI 13
#define PIN_TFT_MISO 12
#define PIN_TFT_CS 15
#define PIN_TFT_DC 2
#define PIN_TFT_RST -1
#define PIN_TFT_BL 21
#define TFT_SPI_HZ 40000000UL
#define TFT_INVERT 0
#define PIN_LINK_RX 27
#define PIN_LINK_TX 22

// Uno controller
#define PIN_JOY_X A0
#define PIN_JOY_Y A1
#define PIN_JOY_SW 5
#define PIN_FLAG 4
#define PIN_DF_RX 2
#define PIN_DF_TX 3

// Link
#define LINK_BAUD 115200
#define LINK_PERIOD_MS 20
#define LINK_LOST_MS 250UL

// Watch
#define WATCH_NAME ""
#define BLE_CAL_MIN_READINGS 10
#define BLE_BPM_MIN 40
#define BLE_BPM_MAX 200

// Audio
#define AUDIO_VOLUME 17
#define AUDIO_MIN_GAP_MS 60UL
```

Board, heart-timer, input, and explosion constants are unchanged from the Uno version (`COLS 16`, `ROWS 11`, `MINE_COUNT 28`, `CAL_MS 15000`, `T_MAX_MS 10000`, `T_MIN_MS 3000`, `T_SLOPE_MS_PER_BPM 200`, `FIXED_MOVE_MS 8000`, `JOY_DEADZONE 200`, …).

---

## 13. Definition of done

- `cyd`, every `test_*` env, and `uno_controller` compile with no warnings at the default level.
- `pio test -e native` passes.
- A full game plays from power-on with no `delay()` in the game loop, no full-screen redraws mid-game, and correct sounds.
- The game works with the watch off (fixed timer) and recovers when the Uno link drops and returns.
- `README.md` covers wiring, the watch setup, build commands, and the tunables.
