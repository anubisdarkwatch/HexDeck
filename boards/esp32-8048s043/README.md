# HEXDECK 1.3.0 · ESP32-8048S043 (4.3″ ESP32-S3)

Experimental port to the low-cost Sunton **ESP32-8048S043C**: an ESP32-S3 with 16 MB flash and 8 MB octal PSRAM, a 4.3-inch 800 × 480 RGB LCD, GT911 capacitive touch and a microSD slot. The S3 has its own Wi-Fi and Bluetooth LE radio, so unlike the P4 boards there is no co-processor firmware to match.

![Home screen on the 800 × 480 panel, rendered from the firmware](../../docs/assets/s3-menu.png)

All six tools behave as on the LILYGO 1.3.0 build. The interface is drawn on the shared 1280 × 720 canvas and area-averaged onto the 800 × 480 panel, so artwork, fonts and touch targets match the other boards.

## Status

The firmware compiles, the packaged image passes the same checks as the other boards, and host tests cover the scaler, touch mapping, BLE field decoding, watch history and SD profile handling. **Physical display, touch, radio and SD testing is pending.** Report the board revision and serial log at 115200 if something misbehaves.

## Which board

- Use the **C** (capacitive, GT911) version with 16 MB flash and 8 MB PSRAM (module ESP32-S3-WROOM-1 N16R8).
- The R (resistive) version uses an XPT2046 and is not supported. The 5″ and 7″ Sunton boards use different panel timings and are not yet supported.

## Install

1. In desktop Chrome or Edge, [open the flasher](https://anubisdarkwatch.github.io/HexDeck/) and select **ESP32-8048S043**.
2. Connect the board's USB port (CH340 serial). Choose **Connect device**, pick the port and confirm. The installer checks for an ESP32-S3 and 16 MB of flash.
3. If it cannot connect, hold BOOT, tap RST, release BOOT and retry. Press RST after verification.

Manual install with esptool:

~~~sh
esptool --chip esp32s3 --port /dev/ttyUSB0 --baud 460800 write-flash 0x0 ../../docs/firmware/HexDeck-ESP32-8048S043-v1.3.0.bin
~~~

This image includes the bootloader at 0x0 (not 0x2000 as on the P4). A full install replaces the firmware and resets internal settings. The microSD card is not touched.

## Board notes

- RGB panel: DE 40, VSYNC 41, HSYNC 39, PCLK 42 at 12.5 MHz; data B 8/3/46/9/1, G 5/6/7/15/16/4, R 45/48/47/21/14. Backlight on GPIO 2.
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
bash build.sh
sha256sum -c SHA256SUMS.txt
~~~

In the Arduino IDE choose **ESP32S3 Dev Module**, PSRAM **OPI PSRAM**, Flash Size **16MB**, Flash Mode **QIO 80MHz**. The sketch's `partitions.csv` places app0 at 0x10000. Run `python3 web/manifest.py` from the repository root after rebuilding. `bash tests/run.sh OUTDIR/` also writes PPM previews of the splash and home screens.

Most sources are shared with the other boards; `python3 tools/check_shared.py` confirms the copies have not drifted. Board-specific code is in `S3Board.h` (hardware) and `S3Geometry.h` (scaler and touch, host-tested).
