# HEXDECK 2.10.0 · Seeed Studio reTerminal Sticky (e-paper)

HEXDECK for the **reTerminal Sticky**: ESP32-S3 with 32 MB flash and 8 MB PSRAM, 3.97″ 800 × 480 e-paper, touch, three buttons, battery, clock and microSD. It replaces HexInk 1.0 and brings the board up to the tools of the other HEXDECK boards. **Experimental:** the display and touch navigation work on a real board. The tools, sound, card, sleep and updates over Wi-Fi have not been confirmed on hardware yet.

![Home screen on the e-paper panel, rendered from the firmware](../../docs/assets/sticky-menu.png)

The panel packs 235 pixels into an inch, so this board has its own larger and heavier type and shows fewer things per page. Lists have a **Page** or **Next page** button.

![Wi-Fi Survey on the e-paper panel, rendered from the firmware](../../docs/assets/sticky-survey.png)

## What it can do

| Tool | On the Sticky |
| --- | --- |
| Wi-Fi Survey, Channel Map, Security Check, Home Guard, Watch Mode | yes, 2.4 GHz |
| BLE Explorer, Tracker Finder, Signal Finder | yes |
| Drone ID | yes: Wi-Fi, Bluetooth 4 and Bluetooth 5 long range |
| Deauth Alarm, Fake AP, Camera Finder | yes, 2.4 GHz |
| Network Tools, LAN Scan, updates over Wi-Fi | yes |
| Field Logger | yes, with date and time from the board's clock if it is set |
| Zigbee Scan, GPS, 5 GHz | no |

The ESP32-S3 has no Zigbee or 5 GHz radio, and every pin is in use, so a [C5 scanner](../c5-scanner/), [H2 module](../h2-module/) or GPS cannot be connected. Those two tools say so when you open them. **Settings → Demo** still shows every screen with made-up data.

## Install

1. In desktop Chrome or Edge, [open the flasher](https://anubisdarkwatch.github.io/HexDeck/) and select **reTerminal Sticky**.
2. Connect the USB-C port (CH343 serial), choose **Connect device** and confirm.
3. If it cannot connect, make sure the board is awake: press OK, then retry.

Manual install:

~~~sh
esptool --chip esp32s3 --port /dev/ttyACM0 --baud 460800 write-flash 0x0 ../../docs/firmware/HexDeck-reTerminal-Sticky-v2.10.0.bin
~~~

A full install replaces the firmware and resets internal settings, HexInk's included. The microSD card is not touched. Later versions install [over Wi-Fi](../../README.md#updates-over-wi-fi).

## Using e-paper

- **Touch** works as on the other boards.
- **Buttons:** press UP or DOWN to show a frame, move it with the same buttons, press OK to choose. Touching the screen hides it.
- **Sleep:** hold OK for two seconds. The opening picture stays on the paper. Press OK to wake; HEXDECK starts afresh. On battery it also goes to sleep after ten minutes in the menu or Settings without input.
- **Settings** is a page of large boxes. **White paper** switches to black paper and back. **Sound** turns the beeps off.
- **Beeps** sound for a likely deauth attack, a fake AP, a warning about your home network, a tracker that stayed near you, a drone emergency, a likely camera, a device on your network that was not there before, or a watched device missed three times.
- Nothing is animated. A touch shows at once, Signal Finder follows the signal about once a second, and the other live tools update every three seconds, slower when nobody has touched the board for two minutes.
- A new page appears quickly but a little grey. Leave it alone for a second and a half and the panel flashes once to print it in full black. It also flashes after about twenty quick updates. Both are normal for e-paper.
- The line at the top of the menu shows battery or USB with the charge, temperature and time.

## First boot checklist

- The opening picture appears, the panel flashes once and the menu follows.
- **Settings → Touch** checks the corners and the middle.
- Run Wi-Fi Survey and BLE Explorer. Then try UP, DOWN and OK.
- Insert a FAT32 card and use **Field Logger → Scan + save**. The card and the panel share a bus, so watch that the screen still updates afterwards.
- Hold OK to sleep, then press OK to wake.

If something misbehaves, note the serial log at 115200 baud. It names the panel's controller (SSD1677 or SSD2677) and any e-paper, touch or card error.

## Board notes

Pins, power rules and the panel driver come from Seeed's MIT-licensed [OSHW-reTerminal-Sticky](https://github.com/Seeed-Projects/OSHW-reTerminal-Sticky); the driver is in `firmware/HexDeck/src/seeed_epaper`, unchanged.

- Power latch GPIO45 and GPIO46, driven high first thing. OK 4, UP 5, DOWN 6.
- E-paper on SPI2: MOSI 14, CLK 13, MISO 12, CS 15, DC 16, RST 17, BUSY 18, power 47. The panel is mounted upside down. microSD shares the bus: CS 8, card detect 11, power 10.
- GT911 on SDA 3 / SCL 2, power 42, INT 21, RST 41. Clock, battery gauge and temperature sensor on SDA 1 / SCL 0. Buzzer 48.
- The flash holds 32 MB. The firmware uses the first 16 MB, laid out as on the other boards.
- Microphone and motion sensor are not used.

## Rebuild

Arduino CLI with Arduino-ESP32 **3.3.13**. No extra libraries are required.

~~~sh
bash tests/run.sh
./build.sh
sha256sum -c SHA256SUMS.txt
~~~

Run `python3 web/manifest.py` from the repository root afterwards. Most sources are shared with the other boards; `python3 tools/check_shared.py` confirms the copies match. Board-specific code is in `StickyBoard.h`, `Ink.h` (colour artwork to ink) and `KeyPad.h` (buttons).
