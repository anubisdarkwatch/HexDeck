# HEXDECK

**COMMAND THE SPECTRUM.** · Anubis Darkwatch

HEXDECK is a touchscreen Wi-Fi and Bluetooth LE field toolkit for the LILYGO T-Display-P4 AMOLED, M5Stack Tab5 and the 4.3″ ESP32-S3 ESP32-8048S043. Survey channels, inspect BLE advertisements, monitor devices, and log results to microSD. Install over USB from your browser.

[Open the USB firmware installer](https://anubisdarkwatch.github.io/HexDeck/) · [LILYGO guide](boards/lilygo-p4/) · [Tab5 guide](boards/tab5/) · [ESP32-8048S043 guide](boards/esp32-8048s043/)

![HEXDECK on the LILYGO T-Display-P4 AMOLED, rendered from the firmware](docs/assets/lily-menu.png)

## Choose your board

| Board | Version | Supported P4 silicon | Download |
| --- | --- | --- | --- |
| LILYGO T-Display-P4 V1 · 4.1″ AMOLED | 1.3.1 · first hardware test | 0.01–1.99 | [Merged BIN](https://anubisdarkwatch.github.io/HexDeck/firmware/HexDeck-T-Display-P4-AMOLED-preV3-v1.3.1.bin) |
| LILYGO T-Display-P4 V1 · 4.1″ AMOLED | 1.3.1 · first hardware test | 3.01–3.99 | [Merged BIN](https://anubisdarkwatch.github.io/HexDeck/firmware/HexDeck-T-Display-P4-AMOLED-v3.01-plus-v1.3.1.bin) |
| M5Stack Tab5 · pre-V3 | 1.2.2 | 0.01–1.99 | [Merged BIN](https://anubisdarkwatch.github.io/HexDeck/firmware/HexDeck-Tab5-preV3-Darkwatch-v1.2.2.bin) |
| ESP32-8048S043C · 4.3″ ESP32-S3 | 1.3.0 · experimental, untested on hardware | ESP32-S3 (any) | [Merged BIN](https://anubisdarkwatch.github.io/HexDeck/firmware/HexDeck-ESP32-8048S043-v1.3.0.bin) |

Use **desktop Chrome or Edge** with a USB data cable. Choose the exact board, select **Connect device**, pick its P4 port and review the confirmation. The installer checks the chip and silicon revision. The LILYGO and Tab5 both report an ESP32-P4, so you must choose the physical model. The 4.05″ LILYGO TFT and Tab5 V3 are unsupported.

**A full install replaces your firmware and resets internal settings.** Back up first. The installer writes one merged image at `0x0`, leaves microSD and any C6 firmware alone, and verifies the write. For compatible Tab5 upgrades, [an app-only option](boards/tab5/#optional-update-with-settings-retained) is available separately.

## What you can do

- **Wi-Fi Survey** shows signal strength, channel occupancy and network details for 2.4 GHz access points.
- **BLE Explorer** displays nearby advertisements, decoded fields and raw payloads.
- **Network Tools** provides a channel chart and local connectivity checks.
- **Watch Mode** checks for an expected device and alerts after three missed rounds.
- **Field Logger** compares observation rounds and verifies CSV writes on microSD.
- **Settings** controls scan intervals, the touch test and deep-red hieroglyph rain.

Use only where you have permission. Log files can contain device identifiers. Keep them and any plaintext Wi-Fi profiles private.

## Development

Each board has its own build instructions, tests and checksum file. Board folders stay self-contained for the Arduino IDE, so shared sources are copied; `python3 tools/check_shared.py` fails if the copies drift. [CI](.github/workflows/ci.yml) runs the host tests, checksum and installer checks, and compiles every firmware target.

The tool screens' list rows, signal meters, inspector panel, channel charts and WATCH action now use the same bevelled gold-and-ruby styling as the home menu. LILYGO 1.3.1 and Tab5 1.2.2 are rebuilds with this styling and no other functional change. They compile and pass host tests but have not yet been run on hardware. The [web installer](web/) runs entirely in the browser. The [published site files](docs/) include local fonts, previews, the Espressif loader and SHA-256 firmware manifest. The separate `gh-pages` branch serves these files at the root.

![Tab5 startup and menu](docs/preview.gif)
