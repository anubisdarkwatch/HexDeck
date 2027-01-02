# HEXDECK Lite · 320 × 240 boards

HEXDECK Lite runs the same tools as the full-size boards on small 320 × 240 touchscreens. It uses the same scan, watch and logging code as the full firmware. The interface is a version of the Darkwatch artwork redrawn at panel resolution: tiles, bevels, signal meters, inspector panel, channel map and hieroglyph rain.

![Lite home screen, rendered from the firmware](../../docs/assets/lite-menu.png)

| Board | Chip | Image |
| --- | --- | --- |
| ESP32-2432S028R 2.8″ “Cheap Yellow Display” (CYD) | ESP32, 4 MB flash | `HexDeck-Lite-CYD-ESP32-2432S028R-v2.12.0.bin` |
| ESP32-2432S032 3.2″ CYD (any touch variant) | ESP32, 4 MB flash | `HexDeck-Lite-CYD-ESP32-2432S032C-v2.12.0.bin` |
| M5Stack Core2 (and Core2 v1.1) | ESP32, 16 MB flash | `HexDeck-Lite-M5Stack-Core2-v2.12.0.bin` |
| M5Stack CoreS3 / CoreS3-SE | ESP32-S3, 16 MB flash | `HexDeck-Lite-M5Stack-CoreS3-v2.12.0.bin` |

## Status

**The CoreS3 is hardware tested** and reported working well on 1.0.0. The other Lite boards are **experimental**. The 2.8″ CYD installs from the web installer and boots on hardware. 1.0.1 fixes its touch mapping, which read both axes reversed in 1.0.0. On the 3.2″ ESP32-2432S032C, 1.0.1 got no touch response. 1.0.2 detects the touch controller at boot instead of relying on LovyanGFX's GT911 driver, and touch now works on hardware. Touch is confirmed on hardware on both CYDs (2.8″ with 1.0.1, 3.2″ with 1.0.2). The Core2 has not been run on hardware yet. Every image passes the same packaging checks as the other boards. `tests/run.sh` draws every main screen with the real drawing kit and `label()` from `main.cpp`, and fails if anything lands off the panel. Radio and SD testing on real boards is still pending.

**2.12.0** adds [Room Check](../../README.md#room-check), [Gadget Finder](../../README.md#gadget-finder), body cameras in [Camera Finder](../../README.md#camera-finder), a [WiGLE](../../README.md#field-logger) file and two more warnings in [Deauth Alarm](../../README.md#deauth-alarm). Long lists now have a **Page** control. None of it has run on this board yet.

**2.10.0** adds more camera names in [Camera Finder](../../README.md#camera-finder), shown as *Maybe a camera*, and a clearer [Drone ID](../../README.md#drone-id) when an emergency looks spoofed.

**2.9.0** adds [Crowd Alarm and possible-spoof marks in Drone ID](../../README.md#crowd-alarm), a fourth home page and [Auto-check](../../README.md#updates-over-wi-fi) for updates (not on the CYDs).

**2.8.0** adds [FPV Video](../../README.md#fpv-video), which finds analog 5.8 GHz video with a [C5 scanner](../c5-scanner/). Experimental: it has not met a real transmitter yet.

**2.7.0** explains a failed Wi-Fi join: name not found, 5 GHz only, password not accepted, security type or no address. A network in Wi-Fi Survey has a **Join** button, and the typed password can be shown.

2.4.0 let an [ESP32-H2 module](../h2-module/) on the link pins supply Zigbee Scan and long-range Bluetooth. Nothing else changed, and it has not run on hardware yet.

2.3.0 added [Camera Finder](../../README.md#camera-finder) and improved [Drone ID](../../README.md#drone-id): emergencies show in red, the pilot's message can be read, and Bluetooth 5 long range is heard on the CoreS3's own radio, or with a C5 scanner on the CYDs and Core2. None of this has run on hardware yet.

2.2.0 added [Home Guard](../../README.md#home-guard) and [Fake AP](../../README.md#fake-ap), showed who made each access point and network device, and brought a Demo mode (**Settings → Demo**) that fills the screens with made-up data for filming. None of this has run on hardware yet.

**2.1.1** makes the opening much smoother. The artwork is prepared once in the panel's own pixels, and each frame draws only the parts that light up. The glyph rain now starts with the home screen. On the serial port the board reports how many frames it managed.

**2.1.0** animates the opening: the mast is drawn, the dish sends its signal and the logo lights up as it passes. Tap to skip it, or turn it off with **Settings → Motion**. **Settings → Update** installs later versions [over Wi-Fi](../../README.md#updates-over-wi-fi) on the Core2 and CoreS3, which now use a flash layout with two app slots. The CYDs have no room for one and update over USB. Updates have not run on hardware yet.

**2.0.0** adds eight tools (Signal Finder, Drone ID, Zigbee Scan, Security Check, Tracker Finder, Deauth Alarm, LAN Scan and GPS), groups everything on three home pages with new artwork, and gives every screen a moving instrument or ambient effect (**Settings → Motion** turns it off). Logger files gain four GPS columns. The [main README](../../README.md#what-each-tool-does) describes each tool. The new tools have only been tested on a computer with made-up data, not on hardware. A serial GPS can use the C5 link pins; on the 3.2″ CYD its TX goes to GPIO35.

**1.1.1** retones the interface gold to the metallic gold of the menu icons. **1.1.0** adds the [C5 dual-band scanner](../c5-scanner/) link and a 5 GHz row on the channel map. Link pins: 2.8″ CYD CN1 GPIO22 / GPIO27; 3.2″ CYD P3 GPIO22 (TX) / GPIO35 (RX, input only); Core2 Port A G32 / G33; CoreS3 Port A G1 / G2 (HEXDECK turns on its 5 V). Except on the 3.2″, TX and RX can be wired either way round. The link has not yet been run on hardware.

## Install

Use the [USB installer](https://anubisdarkwatch.github.io/HexDeck/) in desktop Chrome or Edge and pick the board under **HEXDECK Lite**. Or flash the merged image at 0x0 with esptool:

~~~sh
esptool --port /dev/ttyUSB0 --baud 460800 write-flash 0x0 ../../docs/firmware/HexDeck-Lite-CYD-ESP32-2432S028R-v2.12.0.bin
~~~

The ESP32 images start with the bootloader at 0x1000 and the CoreS3 image at 0x0. The merged file already places each piece, so it always goes at 0x0.

## Board notes

**CYD (ESP32-2432S028R).** ILI9341 on HSPI (SCK 14, MOSI 13, MISO 12, CS 15, DC 2, backlight 21). The XPT2046 touch controller has its own pins (CLK 25, MOSI 32, MISO 39, CS 33, IRQ 36) and is read with bit-banged SPI, so it never competes with microSD on VSPI (SCK 18, MISO 19, MOSI 23, CS 5). Touch uses the usual CYD calibration (raw X 200–3700, Y 240–3800) with both axes reversed, because LovyanGFX's landscape rotation is turned 180° from TFT_eSPI's, which those values were measured with. Open **Settings → Touch test** to check it. There is no RTC, so the CSV `rtc_local` column stays blank.

The released image is for the common single-USB ILI9341 board. Rebuild with one of these flags for other variants:

- `-DHEXDECK_CYD_ST7789`: two-USB boards with an ST7789 panel.
- `-DHEXDECK_CYD_INVERT`: panels with inverted colours.
- `-DHEXDECK_CYD_FLIP`: touch that reads mirrored.

**CYD 3.2″ (ESP32-2432S032).** Built from the same source with `-DHEXDECK_CYD_32`. ST7789 IPS panel on HSPI (SCK 14, MOSI 13, MISO 12, CS 15, DC 2, SPI mode 3, colour inversion on), backlight on GPIO 27. Batches of this board ship with different touch controllers, so 1.0.2 finds it at boot. It resets the controller (RST 25, with INT 21 held low), waits 80 ms and looks on I2C (SDA 33, SCL 32) for a GT911 (0x5D or 0x14), CST816/CST820 (0x15) or FT6x36 (0x38). It polls whichever answers every 10 ms. If none answers, it assumes the resistive S032R and reads an XPT2046 that shares the panel's SPI bus (CS 33, IRQ 36). The boot screen prints the controller it found in its bottom-left corner, and the board writes it to the serial port at 115200 baud. 1.0.1 used LovyanGFX's GT911 driver, which allows only a few milliseconds after reset and reads only while INT is low; it got no touch response on hardware. microSD uses the same pins as the 2.8″ board.

**M5Stack Core2.** Uses M5GFX directly, which detects the board, powers the LCD through the AXP192 and reads the FT6336 touch panel. M5Unified would not fit: with Wi-Fi and Bluedroid it overflows the original ESP32's IRAM by about 100 bytes, because of its LED and audio drivers. Build with PSRAM disabled (Lite does not use it). The BM8563 RTC timestamps logger rounds. microSD shares the LCD's SPI bus (SCK 18, MISO 38, MOSI 23, CS 4). Taps on the three soft-button marks below the screen are ignored.

**M5Stack CoreS3.** Uses M5Unified, like the Tab5 build. The RTC timestamps logger rounds. microSD shares the LCD bus (SCK 36, MISO 35, MOSI 37, CS 4).

BLE scanning goes through the Arduino BLE library. That library runs on Bluedroid on the ESP32 and on NimBLE on the ESP32-S3, so one scanner serves all three boards. Up to 64 advertisers are kept per scan.

## Rebuild

Use Arduino-ESP32 **3.3.13**. The CYD needs LovyanGFX 1.3.1 (`6b09d5c3`). The M5 boards need the same pinned M5GFX and M5Unified as the Tab5 build (see the [CI workflow](../../.github/workflows/ci.yml)).

~~~sh
bash tests/run.sh OUTDIR/       # writes PPM previews of every screen
bash build.sh cyd               # or cyd32, core2, cores3
sha256sum -c SHA256SUMS.txt
python3 ../../web/manifest.py
~~~

In the Arduino IDE use **ESP32 Dev Module** with Partition Scheme **Huge APP** for the CYD (add `#define HEXDECK_CYD_32` at the top of `CydBoard.h` for the 3.2″), **M5Core2** with PSRAM **Disabled** and Huge APP, or **M5CoreS3** with Huge APP.

`LiteAssets.h` is generated from the full-size artwork and the Inter and JetBrains Mono fonts. `tools/render_art.cpp` draws the original art, and `tools/make_assets.py` scales it down and renders the fonts (see the comments in each file). `Advertisement.h`, `FieldCard.h`, `FieldFormat.h` and `Monitor.h` are shared copies. `main.cpp` matches the ESP32-S3 port except for `label()` and the clock call. `python3 tools/check_shared.py` enforces both rules.
