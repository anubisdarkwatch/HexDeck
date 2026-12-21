# HEXDECK

**COMMAND THE SPECTRUM.** · Anubis Darkwatch

HEXDECK is a touchscreen Wi-Fi and Bluetooth LE field toolkit for the LILYGO T-Display-P4 AMOLED, M5Stack Tab5 and the Sunton ESP32-S3 4.3″, 5″ and 7″ boards. **HEXDECK Lite** brings the same tools to 320 × 240 screens: the 2.8″ and 3.2″ “Cheap Yellow Display” boards, M5Stack Core2 and CoreS3. Survey channels, inspect BLE advertisements, monitor devices, and log results to microSD. Install over USB from your browser.

[Open the USB firmware installer](https://anubisdarkwatch.github.io/HexDeck/) · [LILYGO guide](boards/lilygo-p4/) · [Tab5 guide](boards/tab5/) · [Sunton ESP32-S3 guide](boards/esp32-8048s043/) · [HEXDECK Lite guide](boards/lite/) · [C5 scanner guide](boards/c5-scanner/)

![HEXDECK on the LILYGO T-Display-P4 AMOLED, rendered from the firmware](docs/assets/lily-menu.png)

## Choose your board

| Board | Version | Chip | Download |
| --- | --- | --- | --- |
| LILYGO T-Display-P4 V1 · 4.1″ AMOLED | 1.3.2 · first hardware test (1.3.1) | P4 rev 0.01–1.99 | [Merged BIN](https://anubisdarkwatch.github.io/HexDeck/firmware/HexDeck-T-Display-P4-AMOLED-preV3-v1.3.2.bin) |
| LILYGO T-Display-P4 V1 · 4.1″ AMOLED | 1.3.2 · first hardware test (1.3.1) | P4 rev 3.01–3.99 | [Merged BIN](https://anubisdarkwatch.github.io/HexDeck/firmware/HexDeck-T-Display-P4-AMOLED-v3.01-plus-v1.3.2.bin) |
| M5Stack Tab5 · pre-V3 | 1.3.1 · dual-band link untested on hardware | P4 rev 0.01–1.99 | [Merged BIN](https://anubisdarkwatch.github.io/HexDeck/firmware/HexDeck-Tab5-preV3-Darkwatch-v1.3.1.bin) |
| ESP32-8048S043C · 4.3″ | 1.4.1 · experimental, untested on hardware | ESP32-S3 | [Merged BIN](https://anubisdarkwatch.github.io/HexDeck/firmware/HexDeck-ESP32-8048S043-v1.4.1.bin) |
| ESP32-8048S050C · 5″ | 1.4.1 · experimental, untested on hardware | ESP32-S3 | [Merged BIN](https://anubisdarkwatch.github.io/HexDeck/firmware/HexDeck-ESP32-8048S050-v1.4.1.bin) |
| ESP32-8048S070C · 7″ | 1.4.1 · experimental, untested on hardware | ESP32-S3 | [Merged BIN](https://anubisdarkwatch.github.io/HexDeck/firmware/HexDeck-ESP32-8048S070-v1.4.1.bin) |
| ESP32-2432S028R · 2.8″ CYD | Lite 1.1.1 · experimental, touch confirmed on hardware | ESP32 | [Merged BIN](https://anubisdarkwatch.github.io/HexDeck/firmware/HexDeck-Lite-CYD-ESP32-2432S028R-v1.1.1.bin) |
| ESP32-2432S032 · 3.2″ CYD | Lite 1.1.1 · experimental, display and touch confirmed on hardware | ESP32 | [Merged BIN](https://anubisdarkwatch.github.io/HexDeck/firmware/HexDeck-Lite-CYD-ESP32-2432S032C-v1.1.1.bin) |
| M5Stack Core2 | Lite 1.1.1 · experimental, untested on hardware | ESP32 | [Merged BIN](https://anubisdarkwatch.github.io/HexDeck/firmware/HexDeck-Lite-M5Stack-Core2-v1.1.1.bin) |
| M5Stack CoreS3 | Lite 1.1.1 · hardware tested (1.0.0) | ESP32-S3 | [Merged BIN](https://anubisdarkwatch.github.io/HexDeck/firmware/HexDeck-Lite-M5Stack-CoreS3-v1.1.1.bin) |

Use **desktop Chrome or Edge** with a USB data cable. Choose the exact board, select **Connect device**, pick its serial port and review the confirmation. The installer checks the chip and silicon revision. The LILYGO and Tab5 both report an ESP32-P4, so you must choose the physical model. The 4.05″ LILYGO TFT and Tab5 V3 are unsupported.

**A full install replaces your firmware and resets internal settings.** Back up first. The installer writes one merged image at `0x0`, leaves microSD and any C6 firmware alone, and verifies the write. For compatible Tab5 upgrades, [an app-only option](boards/tab5/#optional-update-with-settings-retained) is available separately.

## Dual-band Wi-Fi: the C5 scanner add-on

HEXDECK's own radios hear 2.4 GHz only. Add an ESP32-C5 board running the **HEXDECK C5 scanner** firmware and Wi-Fi Survey, the channel map, Watch Mode and Field Logger cover **2.4 and 5 GHz**. The scanner sweeps both bands without pause; HEXDECK asks it for each scan and shows “2.4 + 5 GHz” on the survey screen when it is connected. Unplug it and HEXDECK goes back to its own radio. 6 GHz (Wi-Fi 6E/7) is not possible: no ESP32 radio receives it.

| Scanner board | Connects by | Download |
| --- | --- | --- |
| LilyGO T-Dongle-C5 | Plugs into the Tab5's USB-A port, or 3 wires to its TX/RX pads. Its screen shows a live 2.4/5 GHz channel display | [Merged BIN](https://anubisdarkwatch.github.io/HexDeck/firmware/HexDeck-C5-Scanner-LilyGO-T-Dongle-C5-v1.0.1.bin) |
| Seeed XIAO ESP32C5 | 3 wires: D6 (TX), D7 (RX), GND | [Merged BIN](https://anubisdarkwatch.github.io/HexDeck/firmware/HexDeck-C5-Scanner-XIAO-ESP32C5-v1.0.1.bin) |
| Espressif ESP32-C5-DevKitC-1 | 3 wires: GPIO4 (TX), GPIO5 (RX), GND | [Merged BIN](https://anubisdarkwatch.github.io/HexDeck/firmware/HexDeck-C5-Scanner-ESP32-C5-DevKitC-1-v1.0.1.bin) |

Flash the scanner with the same [installer](https://anubisdarkwatch.github.io/HexDeck/) (it is listed under *C5 dual-band scanner*). Then wire it to the HEXDECK's link pins. TX and RX can go either way round: HEXDECK tries both until it hears the scanner, except on the 3.2″ CYD, where GPIO35 can only receive.

| HEXDECK | Link pins | Scanner power |
| --- | --- | --- |
| M5Stack Tab5 | USB-A port (T-Dongle-C5 plugs straight in), or Port A: G53 / G54 | 5 V on both, switched on by HEXDECK |
| ESP32-8048S043C / S050C / S070C | P3 header: GPIO17 / GPIO18 | the board's 3.3 V or 5 V pin, or the scanner's own USB |
| ESP32-2432S028R · 2.8″ CYD | CN1 header: GPIO22 / GPIO27 | 3.3 V on CN1, or the scanner's own USB |
| ESP32-2432S032 · 3.2″ CYD | P3 header: GPIO22 = HEXDECK TX → scanner RX, GPIO35 = HEXDECK RX ← scanner TX | the scanner's own USB |
| M5Stack Core2 | Port A: G32 / G33 | 5 V on Port A when the Core2 runs on USB, else the scanner's own USB |
| M5Stack CoreS3 | Port A: G1 / G2 | 5 V on Port A, switched on by HEXDECK |
| LILYGO T-Display-P4 | not wired yet | — |

Always connect GND. The scanner also prints its scans on its own USB serial port at 115200 baud, so it doubles as a dual-band sniffer for a laptop. Protocol, LEDs and the T-Dongle's screen are described in the [scanner guide](boards/c5-scanner/).

## What each tool does

Every board runs the same six tools from the home screen. HEXDECK Lite draws them for 320 × 240 screens. All scanning is passive. On its own radio HEXDECK hears 2.4 GHz; with a [C5 scanner](#dual-band-wi-fi-the-c5-scanner-add-on) it covers 2.4 and 5 GHz. The [installer page](https://anubisdarkwatch.github.io/HexDeck/#tools) has the same descriptions.

### Wi-Fi Survey
See every access point in range: 2.4 GHz, plus 5 GHz with a C5 scanner attached.
- Listens passively on each channel for 300 ms, without sending probe requests. Hidden networks are included.
- Lists access points strongest first, each with a signal meter, channel and signal in dBm. Page through long lists.
- Tap a network to see its name (SSID), BSSID (MAC address), channel, signal and security type, such as WPA2 or open.
- Tap **WATCH** on that screen to track the network in Watch Mode.

### BLE Explorer
See nearby Bluetooth Low Energy devices and what they broadcast.
- Runs a 6-second passive scan and lists advertisers strongest first: up to 96 on full-size boards, 64 on HEXDECK Lite.
- Each row shows the device name, whether its address is public or random, and signal strength.
- Tap a device to decode its advertisement: flags, service UUIDs and service data, manufacturer ID and data, TX power and appearance. The raw payload follows in hex.
- Tap **WATCH** to track the device in Watch Mode. Random addresses can rotate, so phones may drop out.

### Network Tools
Check the airwaves and a Wi-Fi network you have access to.
- **Channel map** charts how many access points use each 2.4 GHz channel (1–14), to help pick a quiet one. With a C5 scanner a second row charts 5 GHz, channels 36–165.
- **Join a network** by typing the SSID and password on the on-screen keyboard, or load them from `/HEXDECK/WIFI.TXT` on microSD (line 1 SSID, line 2 password).
- Once joined, **Local network** shows your IP address, subnet mask, gateway, DNS server, channel and signal.
- **Gateway ping** times a ping to your router. **mDNS services** lists web servers, printers (IPP) and AirPlay devices on the network, with their addresses and ports.

### Watch Mode
Keep an eye on one access point or Bluetooth device.
- Pick a target from Wi-Fi Survey or BLE Explorer with **WATCH**. HEXDECK then rescans on its own every 30 seconds by default (adjustable in Settings).
- Shows the last signal strength, seconds since last seen, total checks and consecutive misses.
- For Wi-Fi it also counts channel changes and shows the previous channel.
- Raises an **ALERT** after the target is missed in 3 checks in a row. Pause and resume at any time.

### Field Logger
Record survey rounds to microSD and see what changed.
- **Scan + save** runs a Wi-Fi survey and a BLE scan, then writes one CSV file per round to a new session folder, `/HEXDECK/<session>/R000001.CSV`.
- The first round is the baseline. Each later round marks every device `new` or `seen_again`, adds a `not_seen` row for each that disappeared, and shows the counts on screen.
- Each file is read back and checked before the round counts as saved, so a bad card is caught straight away.
- **Auto** repeats a round every 60 seconds by default (adjustable). Columns: round, clock time on boards with a real-time clock, elapsed time, radio, status, address and type, name, signal, channel, security and raw BLE advertisement.

### Settings
Tune HEXDECK. Choices are kept after a restart.
- **Logger time**: wait between automatic logger rounds, 30 s, 1, 2 or 5 minutes.
- **Watch time**: wait between Watch Mode checks, 10 s, 30 s, 1 or 2 minutes.
- **Rain**: turns the hieroglyph rain on the splash and home screens on or off.
- **Touch test**: tap anywhere to see where the screen registers it and check alignment.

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

The tool screens' list rows, signal meters, inspector panel, channel charts and WATCH action now use the same bevelled gold-and-ruby styling as the home menu. HEXDECK 1.4.0 (Sunton S3), Tab5 1.3.0 and Lite 1.1.0 added the C5 dual-band link (`DualBand.h`, shared by every board) and the 5 GHz channel map. The C5 scanner (`boards/c5-scanner`) is one sketch with three board builds. These compile and pass host tests, including a protocol parser test, but the link has not yet been run on hardware. 1.4.1, Tab5 1.3.1, Lite 1.1.1, LILYGO 1.3.2 and C5 scanner 1.0.1 retone the interface gold from bright yellow to the darker metallic gold of the menu icons; nothing else changes. The [web installer](web/) runs entirely in the browser. The [published site files](docs/) include local fonts, previews, the Espressif loader and SHA-256 firmware manifest. The separate `gh-pages` branch serves these files at the root.

![Tab5 startup and menu](docs/preview.gif)
