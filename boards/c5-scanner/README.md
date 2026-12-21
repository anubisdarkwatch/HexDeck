# HEXDECK C5 scanner

A dual-band (2.4 + 5 GHz) Wi-Fi survey radio for HEXDECK, built on the ESP32-C5. One sketch, three boards:

| Board | Build | Link to HEXDECK | LED |
| --- | --- | --- | --- |
| LilyGO T-Dongle-C5 | `./build.sh tdongle` | USB-A plug (Tab5 USB host), or UART pads TX GPIO11 / RX GPIO12 | APA102 breathes gold; red flash on a HEXDECK request |
| Seeed XIAO ESP32C5 | `./build.sh xiao` | D6 = GPIO11 (TX), D7 = GPIO12 (RX) | user LED blinks while scanning |
| ESP32-C5-DevKitC-1 | `./build.sh devkit` | J3 GPIO4 (TX), GPIO5 (RX) | RGB LED breathes gold; red flash on a request |

Always connect GND as well. HEXDECK's own wiring and pins for each host board are in the [main README](../../README.md#dual-band-wi-fi-the-c5-scanner-add-on). Flash with the [web installer](https://anubisdarkwatch.github.io/HexDeck/) or the merged images in `docs/firmware` (written at `0x0`; the C5 bootloader sits at `0x2000`).

On the DevKitC-1, GPIO11 and GPIO12 are wired to the on-board USB-UART bridge, which is why its link uses GPIO4 and GPIO5. Either of the DevKit's USB ports works for flashing and for the USB serial output.

## What it does

The C5 scans passively, 150 ms per channel, across 2.4 GHz and every 5 GHz channel its regulatory setting allows (about 6 s per sweep), then starts again straight away. It keeps the 128 strongest networks of each sweep. A HEXDECK request is answered with the next finished sweep, on the port it came in on, so a result is never more than one sweep old.

It talks on two ports at once: the USB serial port (USB-Serial-JTAG, so plugging the T-Dongle into a laptop shows the same lines) and the UART link, both at 115200 baud 8N1.

## T-Dongle-C5 screen

- **Boot:** hieroglyph rain, the HEXDECK wordmark wipes in with a gold shimmer, then *DUAL-BAND SCANNER*.
- **Live view:** per-channel bars for 2.4 GHz (1–13) and 5 GHz (36–165). A gold sweep line follows the radio across the bands while it scans; bars ease to each new result. Below: the AP total, the split by band and a ticker of the strongest networks. A red **LINK** badge names the HEXDECK that last asked for a scan.
- **BOOT button:** tap to switch to the five strongest networks with band tags and signal bars; hold for a second to replay the intro.

`tools/preview/preview.cpp` renders the screen on a PC with made-up scan data, and `tools/make_assets.py` rebuilds `C5Assets.h` from the site's wordmark and glyph art.

## Line protocol v1

One message per line, `\n` terminated:

```
scanner -> host   HXS1 HELLO <board> <version> 2.4+5            every second
                  HXS1 BEGIN <seq>
                  HXS1 AP <bssid> <channel> <rssi> <auth> <ssid>  one per network
                  HXS1 END <seq> <count>     or     HXS1 FAIL <seq>
host -> scanner   HXS1 SCAN <seq> <host name>
```

`<ssid>` is hex-encoded bytes, or `-` for a hidden network. `<auth>` is the ESP-IDF `wifi_auth_mode_t` number. HEXDECK's side is `DualBand.h` in each board folder; `tests/dualband.cpp` checks its parser.

## Build

Arduino-ESP32 3.3.13 (with the ESP32-C5 libraries). `build.sh` compiles and then runs `package.py`, which checks the images and writes the merged installer image and `SHA256SUMS.txt`.
