# ECE5 Project: Heart-Rate Minesweeper

Minesweeper where every move has a countdown, and the time allowed shrinks as
your heart rate rises. Managed with [PlatformIO](https://platformio.org/).
Full design: [`minesweeper-build-spec.md`](minesweeper-build-spec.md).

## Hardware

| Board | Job |
|---|---|
| **ESP32-2432S028R** ("CYD", single micro-USB version) | Runs the game: built-in 2.8" screen, Garmin watch over Bluetooth |
| **Arduino Uno** | Joystick + flag button controller; streams their state to the CYD and plays sounds on a DFPlayer Mini when the CYD asks |

### Wiring

| From | To | Notes |
|---|---|---|
| Joystick VRx / VRy / SW | Uno **A0** / **A1** / **D5** | Joystick +5V → Uno 5V, GND → Uno GND |
| Flag button | Uno **D4** ↔ GND | No resistor (internal pull-up) |
| Uno **D1 (TX)** | 1 kΩ → CYD **GPIO27** (CN1) | 2 kΩ from GPIO27 to GND, so the 5 V signal arrives as 3.3 V |
| CYD **GPIO22** (CN1) | Uno **D0 (RX)** | Direct. Sound commands. **Pull it out before uploading to the Uno** |
| Uno **GND** | CYD **GND** (CN1) | Required |
| DFPlayer VCC / GND | Uno 5V / GND | 470 µF across them at the module |
| DFPlayer TX / RX | Uno **D2** / 1 kΩ → Uno **D3** | |
| 8 Ω speaker | DFPlayer **SPK_1** / **SPK_2** | Never to GND |
| Power bank | Both boards' USB ports | Two-port bank or a USB splitter |

Full chart: [`Minesweeper wiring map.html`](Minesweeper%20wiring%20map.html) (PDF alongside).
The CYD's screen is built in, so the old 74VHC86 / resistor-divider screen
wiring, the pulse sensor, and the ESP32 DevKit bridge are gone. The CYD's own
SPEAK connector and microSD slot are not used.

### Sound files

On the DFPlayer's microSD (FAT32, 32 GB or less), in a folder named `mp3`:
`0001.mp3` reveal, `0002.mp3` flag, `0003.mp3` explosion, `0004.mp3` lose,
`0005.mp3` win.

## Build and upload

```sh
pio run -e uno_controller -t upload --upload-port <Uno port>   # once
pio run -e cyd -t upload --upload-port <CYD port>              # the game
pio test -e native                                             # PC unit tests
pio device monitor -b 115200 -p <CYD port>                     # CYD debug output
```

Stage tests for the CYD (spec section 11): `test_display`, `test_input`,
`test_audio`, `test_heart`, e.g. `pio run -e test_input -t upload`.
Pull the CYD IO22 → Uno D0 jumper before uploading to the Uno (D0 is also
the Uno's USB receive line), and put it back after. CYD uploads need nothing
unplugged.

If the CYD shows inverted colors, set `TFT_INVERT 1` in `include/config.h`.
If the picture glitches, lower `TFT_SPI_HZ` to `27000000`.

## Garmin watch

1. **On the watch:** Settings > Sensors & Accessories > Wrist Heart Rate > Broadcast Heart Rate.
2. Power on the CYD. The serial monitor shows `[heart]` lines as it finds and connects to the watch.
3. If several watches nearby are broadcasting, set `WATCH_NAME` in `include/config.h` to part of your watch's name.

Without the watch the game uses the fixed move timer (`FIXED_MOVE_MS`).

POSTER:
https://canva.link/fm8oy3uwu0kmlhi 
