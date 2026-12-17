# HEXDECK

**COMMAND THE SPECTRUM.** · Anubis Darkwatch

HEXDECK is a touchscreen Wi-Fi and Bluetooth LE field toolkit for the LILYGO T-Display-P4 AMOLED and M5Stack Tab5. Survey channels, inspect BLE advertisements, monitor devices, and log results to microSD. Install over USB from your browser.

[Open the USB firmware installer](https://anubisdarkwatch.github.io/HexDeck/) · [LILYGO guide](boards/lilygo-p4/) · [Tab5 guide](boards/tab5/)

![HEXDECK on the LILYGO T-Display-P4 AMOLED, rendered from the firmware](docs/assets/lily-menu.png)

## Choose your board

| Board | Version | Supported P4 silicon | Download |
| --- | --- | --- | --- |
| LILYGO T-Display-P4 V1 · 4.1″ AMOLED | 1.3.0 · first hardware test | 0.01–1.99 | [Merged BIN](https://anubisdarkwatch.github.io/HexDeck/firmware/HexDeck-T-Display-P4-AMOLED-preV3-v1.3.0.bin) |
| LILYGO T-Display-P4 V1 · 4.1″ AMOLED | 1.3.0 · first hardware test | 3.01–3.99 | [Merged BIN](https://anubisdarkwatch.github.io/HexDeck/firmware/HexDeck-T-Display-P4-AMOLED-v3.01-plus-v1.3.0.bin) |
| M5Stack Tab5 · pre-V3 | 1.2.1 | 0.01–1.99 | [Merged BIN](https://anubisdarkwatch.github.io/HexDeck/firmware/HexDeck-Tab5-preV3-Darkwatch-v1.2.1.bin) |

Use **desktop Chrome or Edge** with a USB data cable. Choose the exact board, select **Connect device**, pick its P4 port and review the confirmation. The installer checks the silicon revision. Both boards report an ESP32-P4, so you must choose the physical model. The 4.05″ LILYGO TFT and Tab5 V3 are unsupported.

**A full install replaces your firmware and resets internal settings.** Back up first. The installer writes one merged image at `0x0`, leaves microSD and C6 firmware alone, and verifies the write. For compatible Tab5 upgrades, [an app-only option](boards/tab5/#optional-update-with-settings-retained) is available separately.

## What you can do

- **Wi-Fi Survey** shows signal strength, channel occupancy and network details for 2.4 GHz access points.
- **BLE Explorer** displays nearby advertisements, decoded fields and raw payloads.
- **Network Tools** provides a channel chart and local connectivity checks.
- **Watch Mode** checks for an expected device and alerts after three missed rounds.
- **Field Logger** compares observation rounds and verifies CSV writes on microSD.
- **Settings** controls scan intervals, the touch test and deep-red hieroglyph rain.

Use only where you have permission. Log files can contain device identifiers. Keep them and any plaintext Wi-Fi profiles private.

## Development

Each board has its own build instructions, tests and checksum file. The [web installer](web/) runs entirely in the browser. The [published site files](docs/) include local fonts, previews, the Espressif loader and SHA-256 firmware manifest. The separate `gh-pages` branch serves these files at the root.

![Tab5 startup and menu](docs/preview.gif)
