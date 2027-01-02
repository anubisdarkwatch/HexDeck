# HEXDECK 2.12.0 · Sunton ESP32-8048S043 / S050 / S070 (ESP32-S3)

Experimental port to the low-cost Sunton **ESP32-8048S043C**, **ESP32-8048S050C** and **ESP32-8048S070C**: an ESP32-S3 with 16 MB flash and 8 MB octal PSRAM, a 4.3, 5 or 7-inch 800 × 480 RGB LCD, GT911 capacitive touch and a microSD slot. The S3 has its own Wi-Fi and Bluetooth LE radio, so unlike the P4 boards there is no co-processor firmware to match.

![Home screen on the 800 × 480 panel, rendered from the firmware](../../docs/assets/s3-menu.png)

**2.12.0** adds [Room Check](../../README.md#room-check), [Gadget Finder](../../README.md#gadget-finder), body cameras in [Camera Finder](../../README.md#camera-finder), a [WiGLE](../../README.md#field-logger) file and two more warnings in [Deauth Alarm](../../README.md#deauth-alarm). Long lists now have a **Page** control. None of it has run on this board yet.

**2.10.0** adds more camera names in [Camera Finder](../../README.md#camera-finder), shown as *Maybe a camera*, and a clearer [Drone ID](../../README.md#drone-id) when an emergency looks spoofed.

**2.9.0** adds [Crowd Alarm and possible-spoof marks in Drone ID](../../README.md#crowd-alarm), a fourth home page and [Auto-check](../../README.md#updates-over-wi-fi) for updates.

**2.8.0** adds [FPV Video](../../README.md#fpv-video), which finds analog 5.8 GHz video with a [C5 scanner](../c5-scanner/). Experimental: it has not met a real transmitter yet.

**2.7.0** explains a failed Wi-Fi join: name not found, 5 GHz only, password not accepted, security type or no address. A network in Wi-Fi Survey has a **Join** button, and the typed password can be shown. With a [C5 scanner](../c5-scanner/) 2.7 connected, Channel Map has a **Spectrum** button. The spectrum has not run on this board yet.

2.4.0 let an [ESP32-H2 module](../h2-module/) on the link pins supply Zigbee Scan. Nothing else changed, and it has not run on hardware yet.

2.3.0 added [Camera Finder](../../README.md#camera-finder) and improved [Drone ID](../../README.md#drone-id): emergencies show in red, the pilot's message can be read, and Bluetooth 5 long range is heard on the board's own radio. None of this has run on hardware yet.

2.2.0 added [Home Guard](../../README.md#home-guard) and [Fake AP](../../README.md#fake-ap), showed who made each access point and network device, and brought a Demo mode (**Settings → Demo**) that fills the screens with made-up data for filming. None of this has run on hardware yet.

**2.1.1** makes the opening much smoother. The artwork is prepared once in the panel's own pixels, and each frame draws only the parts that light up. The glyph rain now starts with the home screen. On the serial port the board reports how many frames it managed.

**2.1.0** animates the opening: the mast is drawn, the dish sends its signal and the logo lights up as it passes. Tap to skip it, or turn it off with **Settings → Motion**. **Settings → Update** installs later versions [over Wi-Fi](../../README.md#updates-over-wi-fi). Updates have not run on hardware yet.

**2.0.0** adds eight tools (Signal Finder, Drone ID, Zigbee Scan, Security Check, Tracker Finder, Deauth Alarm, LAN Scan and GPS), groups everything on three home pages with new artwork, and gives every screen a moving instrument or ambient effect (**Settings → Motion** turns it off). Logger files gain four GPS columns. The [main README](../../README.md#what-each-tool-does) describes each tool. The new tools have only been tested on a computer with made-up data, not on hardware.

One firmware source builds all three sizes; `HEXDECK_PANEL` (43, 50 or 70) selects the panel timing and pins. The interface is drawn on the shared 1280 × 720 canvas and area-averaged onto the 800 × 480 panel, so artwork, fonts and touch targets match the other boards.

## Status

The firmware compiles, the packaged image passes the same checks as the other boards, and host tests cover the scaler, touch mapping, BLE field decoding, watch history and SD profile handling. **Physical display, touch, radio and SD testing is pending.** Report the board revision and serial log at 115200 if something misbehaves.

## Which board

- Use the **C** (capacitive, GT911) version with 16 MB flash and 8 MB PSRAM (module ESP32-S3-WROOM-1 N16R8).
- Pick the image for your screen size: the 5″ panel runs a faster pixel clock and the 7″ panel uses different sync timing and data pins.
- The R (resistive) versions use an XPT2046 and are not supported.

## Install

1. In desktop Chrome or Edge, [open the flasher](https://anubisdarkwatch.github.io/HexDeck/) and select **ESP32-8048S043**, **S050** or **S070**.
2. Connect the board's USB port (CH340 serial). Choose **Connect device**, pick the port and confirm. The installer checks for an ESP32-S3 and 16 MB of flash.
3. If it cannot connect, hold BOOT, tap RST, release BOOT and retry. Press RST after verification.

Manual install with esptool:

~~~sh
esptool --chip esp32s3 --port /dev/ttyUSB0 --baud 460800 write-flash 0x0 ../../docs/firmware/HexDeck-ESP32-8048S043-v2.12.0.bin   # or -8048S050- / -8048S070-
~~~

This image includes the bootloader at 0x0 (not 0x2000 as on the P4). A full install replaces the firmware and resets internal settings. The microSD card is not touched.

## Board notes

- 4.3″ and 5″ RGB panel: DE 40, VSYNC 41, HSYNC 39, PCLK 42 (12.5 MHz on the 4.3″, 16 MHz on the 5″), porches 8/4/8; data B 8/3/46/9/1, G 5/6/7/15/16/4, R 45/48/47/21/14. Backlight on GPIO 2.
- 7″ RGB panel: DE 41, VSYNC 40, HSYNC 39, PCLK 42 at 12.5 MHz, HSYNC 30/16/210 and VSYNC 13/10/22 (pulse/back/front), syncs idle low; data B 15/7/6/5/4, G 9/46/3/8/16/1, R 14/21/47/48/45.
- 2.0.0: a serial GPS can use the P3 link pins in place of a C5 scanner; the board tries 115200 and 9600 baud, each way round.
- 1.4.1 retones the interface gold to the metallic gold of the menu icons.
- 1.4.0 adds the [C5 dual-band scanner](../c5-scanner/) link on the P3 header (GPIO17 / GPIO18, either way round, plus GND) and a 5 GHz row on the channel map.
- 1.3.1 drops the old ESP-Hosted wording from the radio error message.
- GT911 on I2C SDA 19 / SCL 20, INT 18, RST 38. The firmware reads the touch controller's configured resolution, so panels shipped with a 480 × 272 touch configuration still map correctly.
- microSD on SPI: SCK 12, MISO 13, MOSI 11, CS 10.
- There is no RTC. The CSV `rtc_local` column stays blank; `elapsed_s` is always filled.
- The frame buffer lives in PSRAM behind two internal bounce buffers so redraws do not starve the panel.

## Rebuild

Use Arduino CLI with Arduino-ESP32 **3.3.13** (the same core as the LILYGO build). No extra libraries are required.

~~~sh
url=https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli core update-index --additional-urls "$url"
arduino-cli core install esp32:esp32@3.3.13 --additional-urls "$url"
bash tests/run.sh
bash build.sh 43   # 50 or 70 for the other sizes
sha256sum -c SHA256SUMS.txt
~~~

In the Arduino IDE choose **ESP32S3 Dev Module**, PSRAM **OPI PSRAM**, Flash Size **16MB**, Flash Mode **QIO 80MHz**. The sketch's `partitions.csv` places app0 at 0x10000. Run `python3 web/manifest.py` from the repository root after rebuilding. `bash tests/run.sh OUTDIR/` also writes PPM previews of the splash and home screens.

Most sources are shared with the other boards; `python3 tools/check_shared.py` confirms the copies have not drifted. Board-specific code is in `S3Board.h` (hardware) and `S3Geometry.h` (scaler and touch, host-tested).
