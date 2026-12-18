# HEXDECK

**COMMAND THE SPECTRUM.** · Anubis Darkwatch

HEXDECK is a touchscreen Wi-Fi and Bluetooth LE field toolkit for the LILYGO T-Display-P4 AMOLED, M5Stack Tab5 and the Sunton ESP32-S3 4.3″, 5″ and 7″ boards. **HEXDECK Lite** brings the same tools to 320 × 240 screens: the 2.8″ and 3.2″ “Cheap Yellow Display” boards, M5Stack Core2 and CoreS3. Survey channels, inspect BLE advertisements, monitor devices, and log results to microSD. Install over USB from your browser.

[Open the USB firmware installer](https://anubisdarkwatch.github.io/HexDeck/) · [LILYGO guide](boards/lilygo-p4/) · [Tab5 guide](boards/tab5/) · [Sunton ESP32-S3 guide](boards/esp32-8048s043/) · [HEXDECK Lite guide](boards/lite/)

![HEXDECK on the LILYGO T-Display-P4 AMOLED, rendered from the firmware](docs/assets/lily-menu.png)

## Choose your board

| Board | Version | Chip | Download |
| --- | --- | --- | --- |
| LILYGO T-Display-P4 V1 · 4.1″ AMOLED | 1.3.1 · first hardware test | P4 rev 0.01–1.99 | [Merged BIN](https://anubisdarkwatch.github.io/HexDeck/firmware/HexDeck-T-Display-P4-AMOLED-preV3-v1.3.1.bin) |
| LILYGO T-Display-P4 V1 · 4.1″ AMOLED | 1.3.1 · first hardware test | P4 rev 3.01–3.99 | [Merged BIN](https://anubisdarkwatch.github.io/HexDeck/firmware/HexDeck-T-Display-P4-AMOLED-v3.01-plus-v1.3.1.bin) |
| M5Stack Tab5 · pre-V3 | 1.2.2 | P4 rev 0.01–1.99 | [Merged BIN](https://anubisdarkwatch.github.io/HexDeck/firmware/HexDeck-Tab5-preV3-Darkwatch-v1.2.2.bin) |
| ESP32-8048S043C · 4.3″ | 1.3.1 · experimental, untested on hardware | ESP32-S3 | [Merged BIN](https://anubisdarkwatch.github.io/HexDeck/firmware/HexDeck-ESP32-8048S043-v1.3.1.bin) |
| ESP32-8048S050C · 5″ | 1.3.1 · experimental, untested on hardware | ESP32-S3 | [Merged BIN](https://anubisdarkwatch.github.io/HexDeck/firmware/HexDeck-ESP32-8048S050-v1.3.1.bin) |
| ESP32-8048S070C · 7″ | 1.3.1 · experimental, untested on hardware | ESP32-S3 | [Merged BIN](https://anubisdarkwatch.github.io/HexDeck/firmware/HexDeck-ESP32-8048S070-v1.3.1.bin) |
| ESP32-2432S028R · 2.8″ CYD | Lite 1.0.1 · experimental, boots on hardware | ESP32 | [Merged BIN](https://anubisdarkwatch.github.io/HexDeck/firmware/HexDeck-Lite-CYD-ESP32-2432S028R-v1.0.1.bin) |
| ESP32-2432S032 · 3.2″ CYD | Lite 1.0.2 · experimental, boots on hardware, touch detection untested | ESP32 | [Merged BIN](https://anubisdarkwatch.github.io/HexDeck/firmware/HexDeck-Lite-CYD-ESP32-2432S032C-v1.0.2.bin) |
| M5Stack Core2 | Lite 1.0.0 · experimental, untested on hardware | ESP32 | [Merged BIN](https://anubisdarkwatch.github.io/HexDeck/firmware/HexDeck-Lite-M5Stack-Core2-v1.0.0.bin) |
| M5Stack CoreS3 | Lite 1.0.0 · experimental, untested on hardware | ESP32-S3 | [Merged BIN](https://anubisdarkwatch.github.io/HexDeck/firmware/HexDeck-Lite-M5Stack-CoreS3-v1.0.0.bin) |

Use **desktop Chrome or Edge** with a USB data cable. Choose the exact board, select **Connect device**, pick its serial port and review the confirmation. The installer checks the chip and silicon revision. The LILYGO and Tab5 both report an ESP32-P4, so you must choose the physical model. The 4.05″ LILYGO TFT and Tab5 V3 are unsupported.

**A full install replaces your firmware and resets internal settings.** Back up first. The installer writes one merged image at `0x0`, leaves microSD and any C6 firmware alone, and verifies the write. For compatible Tab5 upgrades, [an app-only option](boards/tab5/#optional-update-with-settings-retained) is available separately.

## What you can do

- **Wi-Fi Survey** shows signal strength, channel occupancy and network details for 2.4 GHz access points.
- **BLE Explorer** displays nearby advertisements, decoded fields and raw payloads.
- **Network Tools** provides a channel chart and local connectivity checks.
- **Watch Mode** checks for an expected device and alerts after three missed rounds.
- **Field Logger** compares observation rounds and verifies CSV writes on microSD.
- **Settings** controls scan intervals, the touch test and deep-red hieroglyph rain.

Use only where you have permission. Log files can contain device identifiers. Keep them and any plaintext Wi-Fi profiles private.

## Other boards considered

- **Seeed SenseCAP Indicator D1** (ESP32-S3, 4″ 480 × 480): possible, but not ported yet. The ST7701S panel is set up over SPI through a PCA9535 I/O expander, and the microSD slot belongs to the RP2040 co-processor, so the Field Logger would need a bridge to it.
- **Seeed XIAO ESP32S3 + Round Display** (240 × 240 round): the radio works, but the six tools need a rectangular layout. A round watch-style UI would be a separate design.
- **Seeed Wio Terminal**: Realtek RTL8720 radio with an ATSAMD51 host, not an ESP32, so none of the radio code carries over.
- **Seeed reTerminal E-series and SenseCAP Watcher**: e-paper or round screens with no touch list UI. Not a good fit.
- **M5Stack Core Basic/Gray/Fire** (ESP32, 320 × 240, buttons only): HEXDECK Lite would need button navigation instead of touch.
- **M5Stack Tough** (ESP32, 320 × 240, touch): close to the Core2, and a likely next Lite target.
- **Sunton ESP32-3248S035C** (3.5″ 480 × 320, GT911): a Lite candidate that needs its own board file.

## Development

Each board has its own build instructions, tests and checksum file. HEXDECK Lite (`boards/lite`) shares the scan, watch and logging code and redraws the interface for 320 × 240. Board folders stay self-contained for the Arduino IDE, so shared sources are copied; `python3 tools/check_shared.py` fails if the copies drift. [CI](.github/workflows/ci.yml) runs the host tests, checksum and installer checks, and compiles every firmware target.

The tool screens' list rows, signal meters, inspector panel, channel charts and WATCH action now use the same bevelled gold-and-ruby styling as the home menu. LILYGO 1.3.1 and Tab5 1.2.2 are rebuilds with this styling and no other functional change. They compile and pass host tests but have not yet been run on hardware. The [web installer](web/) runs entirely in the browser. The [published site files](docs/) include local fonts, previews, the Espressif loader and SHA-256 firmware manifest. The separate `gh-pages` branch serves these files at the root.

![Tab5 startup and menu](docs/preview.gif)
