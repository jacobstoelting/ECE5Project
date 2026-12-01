# ECE5 Project: Heart-Rate Minesweeper

Minesweeper where every move has a countdown, and the time allowed shrinks as
your heart rate rises. Managed with [PlatformIO](https://platformio.org/).
Full design: [`minesweeper-build-spec.md`](minesweeper-build-spec.md).

## Hardware

| Board | Job |
|---|---|
| **ESP32-2432S028R** ("CYD", single micro-USB version) | Runs the game: built-in 2.8" screen, sound through its SPEAK connector, Garmin watch over Bluetooth |
| **Arduino Uno** | Joystick + flag button controller; streams their state to the CYD |

### Wiring

| From | To | Notes |
|---|---|---|
| Joystick VRx / VRy / SW | Uno **A0** / **A1** / **D4** | Joystick +5V → Uno 5V, GND → Uno GND |
| Flag button | Uno **D5** ↔ GND | No resistor (internal pull-up) |
| Uno **D1 (TX)** | 1 kΩ → CYD **GPIO27** (CN1) | 2 kΩ from GPIO27 to GND, so the 5 V signal arrives as 3.3 V |
| Uno **GND** | CYD **GND** (CN1) | Required |
| 8 Ω speaker | CYD **SPEAK** connector | |
| Power bank | Both boards' USB ports | Two-port bank or a USB splitter |

The CYD's screen is built in, so the old 74VHC86 / resistor-divider screen
wiring, the DFPlayer, the pulse sensor, and the ESP32 DevKit bridge are gone.

## Build and upload

```sh
pio run -e uno_controller -t upload --upload-port <Uno port>   # once
pio run -e cyd -t upload --upload-port <CYD port>              # the game
pio test -e native                                             # PC unit tests
pio device monitor -b 115200 -p <CYD port>                     # CYD debug output
```

Stage tests for the CYD (spec section 11): `test_display`, `test_input`,
`test_audio`, `test_heart`, e.g. `pio run -e test_input -t upload`.
The Uno link wire can stay connected while uploading to either board.

If the CYD shows inverted colors, set `TFT_INVERT 1` in `include/config.h`.
If the picture glitches, lower `TFT_SPI_HZ` to `27000000`.

## Garmin watch

1. **On the watch:** Settings > Sensors & Accessories > Wrist Heart Rate > Broadcast Heart Rate.
2. Power on the CYD. The serial monitor shows `[heart]` lines as it finds and connects to the watch.
3. If several watches nearby are broadcasting, set `WATCH_NAME` in `include/config.h` to part of your watch's name.

Without the watch the game uses the fixed move timer (`FIXED_MOVE_MS`).
