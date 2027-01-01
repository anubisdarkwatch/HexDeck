# HEXDECK 2.10.0 · Seeed Studio 1.47″ Touch Display with XIAO ESP32-S3 Plus

A pocket HEXDECK: ESP32-S3 with 16 MB flash and 8 MB PSRAM, a 1.47″ 320 × 172 colour touchscreen, two buttons, battery, motion sensor and microSD. It works on a real board and passes host tests that run the firmware on a simulated one. Not every tool has been confirmed one by one on hardware, nor have the add-ons and updates over Wi-Fi.

![Six screens: menu, Wi-Fi Survey, Signal Finder, Deauth Alarm, Drone ID and Channel Map, rendered from the firmware with sample data](../../docs/assets/pocket-screens.png)

The screen is 33 mm wide and packs 247 pixels into an inch. So each page shows one thing in large type, and everything else is a swipe away.

## Moving around

| To | Swipe or tap | Buttons |
| --- | --- | --- |
| See the next tool, page or choice | swipe left | NEXT (USR1) |
| Go back one | swipe right | hold NEXT |
| Open or choose | tap | OK (USR2) |
| Leave a page | tap **‹**, or swipe right on its first page | hold OK |
| Jump between Survey, Detect, Defense, Field and Settings | swipe up or down in the menu | hold NEXT in the menu |

- A tool opens on its live picture. Its list or an explanation follows, then its actions as large tiles.
- **Typing:** eight tiles hold five signs each. Tap a tile, then the sign. For a long password, use a microSD card instead: put the network name on line 1 and the password on line 2 of `/HEXDECK/WIFI.TXT`, then choose **Network Tools → SD profile**.
- **Alarms** are visual, as the board has no speaker: the edge of the screen glows red.
- **Rest:** on battery the screen dims after 45 seconds and goes dark after 90. Touch it, press a button or pick it up to wake it. Tools keep running while it is dark. **Settings → Screen rest** turns this off.
- **Turn:** the picture follows which way up you hold the board. **Settings → Turn** locks it.
- **Settings → Light** has four brightness steps.

## What it can do

| Tool | On the pocket board |
| --- | --- |
| Wi-Fi Survey, Channel Map, Security Check, Home Guard, Watch Mode | yes, 2.4 GHz |
| BLE Explorer, Tracker Finder, Signal Finder | yes |
| Drone ID | yes: Wi-Fi, Bluetooth 4 and Bluetooth 5 long range (no long range while a scanner is paired over Bluetooth) |
| Deauth Alarm, Fake AP, Camera Finder | yes, 2.4 GHz |
| Network Tools, LAN Scan, Field Logger, updates over Wi-Fi | yes |
| 5 GHz | with a [C5 scanner](../c5-scanner/), wired or over Bluetooth |
| Zigbee Scan | with a C5 scanner or an [H2 module](../h2-module/) |
| GPS | with a 3.3 V serial GPS |

An add-on connects to header pins **D11 (GPIO38)** and **D12 (GPIO39)** plus GND, one at a time. TX and RX can go either way round.

**Without a wire:** from the next version, a C5 scanner (2.7 or later) on any USB charger or power bank links over Bluetooth. Open **Settings → C5 link** and tap the scanner when it shows up. It links again by itself after a restart. This is new here and has not run on a real board yet.

- A scanner serves one HEXDECK at a time. Turn off the CrowPanel, Tab5 or portable C5 that it is paired with.
- Wi-Fi and Bluetooth share one radio on this board, so the link pauses while it joins a network or updates.
- It can link three, which then [share the work](../c5-scanner/#several-scanners). Signal Finder's map needs a bigger screen.

## Install

1. In desktop Chrome or Edge, [open the flasher](https://anubisdarkwatch.github.io/HexDeck/) and select **XIAO 1.47″ Touch Display**.
2. Connect its USB-C port, choose **Connect device** and confirm.
3. If it does not connect, hold BOOT, press and release RESET, let go of BOOT, and retry. Press RESET once when the install is done.

Manual install:

~~~sh
esptool --chip esp32s3 --port /dev/ttyACM0 --baud 460800 write-flash 0x0 ../../docs/firmware/HexDeck-Pocket-XIAO-1.47-v2.10.0.bin
~~~

A full install replaces the firmware and resets internal settings. The microSD card is not touched. Later versions install [over Wi-Fi](../../README.md#updates-over-wi-fi).

## First boot checklist

- The opening picture is the right way up, gold and red on black. Blue in place of red, or a white background, means the panel needs another colour setting.
- **Settings → Touch test:** the cross lands where you tap.
- NEXT and OK do what the table says.
- Turn the board over: the picture follows. If it turns the wrong way, lock it and report it.
- Run Wi-Fi Survey and BLE Explorer.
- Unplug USB with a battery connected: the percentage looks right, the screen rests, and picking the board up wakes it.
- Insert a FAT32 card and use **Field Logger → Scan + save**. The card and the panel share a bus, so watch that the screen still updates afterwards.

If something misbehaves, note the serial log on the board's USB port at 115200 baud.

## Board notes

- SPI: SCK 7, MISO 8, MOSI 9. Display (JD9853A) CS 3, DC 4, backlight 12. microSD CS 43. Shared reset 13.
- I2C: SDA 5, SCL 6. Touch AXS5106L at 0x63, INT 44. Motion sensor LSM6DS3TR-C, INT 41.
- NEXT 11, OK 42, battery voltage 10. Free on the header: 38, 39, 40.

## Rebuild

Arduino CLI with Arduino-ESP32 **3.3.13**. No extra libraries are required.

~~~sh
bash tests/run.sh
./build.sh
sha256sum -c SHA256SUMS.txt
~~~

Run `python3 web/manifest.py` from the repository root afterwards. `main.cpp` and the tools are shared with the other boards; `python3 tools/check_shared.py` confirms the copies match. Board-specific code is in `PocketBoard.h` (hardware), `PocketCanvas.h` (drawing), `Deck.h` (pages and input), `Carousel.h` (menu) and `PocketCards.h` (lists). `tests/run.sh <folder>` saves every screen as a picture.
