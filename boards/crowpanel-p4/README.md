# HEXDECK 2.12.0 · Elecrow CrowPanel Advanced 5″ (ESP32-P4)

Port to the **CrowPanel Advanced 5″ ESP32-P4**: 800 × 480 RGB LCD, GT911 touch, 16 MB flash, 32 MB PSRAM, microSD, and an ESP32-C6 for Wi-Fi and Bluetooth. Written from Elecrow's schematics and examples. It works on a real CrowPanel with the H2 module. Which board revision that was is not recorded, and not every tool has been confirmed one by one.

![Home screen on the 800 × 480 panel, rendered from the firmware](../../docs/assets/crow-menu.png)

**2.12.0** adds [Room Check](../../README.md#room-check), [Gadget Finder](../../README.md#gadget-finder), body cameras in [Camera Finder](../../README.md#camera-finder), a [WiGLE](../../README.md#field-logger) file and two more warnings in [Deauth Alarm](../../README.md#deauth-alarm). Long lists now have a **Page** control. Room Check has listed real cameras on a 5-inch board with a C5 scanner. The Wi-Fi parts need a C5 scanner with 2.12 too.

**2.10.0** adds a [Web UI](../../README.md#hexdeck-in-a-browser) that shows the screen in a browser, which works on a real CrowPanel. It also adds more camera names in [Camera Finder](../../README.md#camera-finder), shown as *Maybe a camera*, and a clearer [Drone ID](../../README.md#drone-id) when an emergency looks spoofed.

**2.9.0** adds up to [three C5 scanners over Bluetooth](../c5-scanner/) with a map in Signal Finder, which works on a real CrowPanel. It also adds [Crowd Alarm and possible-spoof marks in Drone ID](../../README.md#crowd-alarm), a fourth home page and [Auto-check](../../README.md#updates-over-wi-fi) for updates.

**2.8.0** adds [FPV Video](../../README.md#fpv-video), which finds analog 5.8 GHz video with a [C5 scanner](../c5-scanner/). Experimental: it has not met a real transmitter yet.

**2.7.0** adds a wireless [C5 scanner](../c5-scanner/) and the [spectrum waterfall](../../README.md#channel-map), says why joining Wi-Fi failed, and can update the board's Wi-Fi chip.

## Which file

| Board version (printed on the back) | Chip | Image |
| --- | --- | --- |
| V1.0, V1.2 | ESP32-P4 rev 0.01–1.99 | `HexDeck-CrowPanel-5-P4-V1.x-v2.12.0.bin` |
| V2.0 | ESP32-P4 rev 3.01–3.99 | `HexDeck-CrowPanel-5-P4-V2.0-v2.12.0.bin` |

The web installer reads the chip revision and picks the file by itself. With a manual install, the file for the other version leaves the screen blank; flash the right one to recover. The 7″, 9″ and 10.1″ CrowPanels have other screens and are not supported.

## Install

1. In desktop Chrome or Edge, [open the flasher](https://anubisdarkwatch.github.io/HexDeck/) and select **CrowPanel Advanced 5″ P4**.
2. Connect the **USB1** port (CH340 serial), choose **Connect device** and confirm.
3. If it cannot connect, hold BOOT, tap RESET, release BOOT and retry. Press RESET after verification.

Manual install:

~~~sh
esptool --chip esp32p4 --port /dev/ttyUSB0 --baud 460800 write-flash 0x0 ../../docs/firmware/HexDeck-CrowPanel-5-P4-V1.x-v2.12.0.bin
~~~

A full install replaces the firmware and resets internal settings. Later versions install [over Wi-Fi](../../README.md#updates-over-wi-fi). Back up first if you want to return to Elecrow's demo.

## What works with what

The C6 passes Wi-Fi scans, networking and Bluetooth, but no raw Wi-Fi frames. Two add-ons fill the gap, and both can be connected at once.

| Tool | Board alone | + ESP32-H2 module | + C5 scanner |
| --- | --- | --- | --- |
| Survey, Security Check, Home Guard, BLE and Tracker Finder, network tools, logger | yes | yes | yes, plus 5 GHz |
| Zigbee Scan | no | yes | yes |
| Drone ID | Bluetooth 4 | plus Bluetooth 5 long range | plus Wi-Fi and long range |
| Camera Finder | Bluetooth | Bluetooth | plus Wi-Fi |
| Deauth Alarm, Fake AP, Spectrum | no | no | yes |

- **ESP32-H2 module**: flash it with [its own firmware](../h2-module/), then plug it into the wireless slot with the power off.
- **C5 scanner over Bluetooth**: flash an ESP32-C5 board with the scanner firmware 2.7, power it from any USB charger and pick it in **Settings → C5 Link**. It reconnects by itself. Confirmed with a T-Dongle-C5. Drones come by Wi-Fi only on this link, and Deauth Alarm and Fake AP may miss frames.
- **C5 scanner by wire, or a 3.3 V serial GPS**: UART1-OUT connector (GND, 3V3, TX GPIO47, RX GPIO48, either way round). The small **UART / SPI switch must be on UART**, or the connector is dead. The GPS screen says so if it is not. The H2 module does not depend on the switch.

## First boot checklist

- The opening plays, then the home page appears. **Settings → Touch test** checks the corners and the middle.
- Run Wi-Fi Survey and BLE Explorer.
- **Settings → Update → Wi-Fi chip** shows which firmware the board's ESP32-C6 runs. If it is older than this HEXDECK expects, joining a network may fail while surveys still work. **Install** there updates the C6 from a copy inside HEXDECK, without a network. Installing has not been confirmed on hardware; joining already works on a board whose C6 runs 2.3.0, so an update is optional. Keep the power on meanwhile. If that does not work, Elecrow publishes an [upgrade guide](https://github.com/Elecrow-RD/-crowpanel-advanced-5inch-esp32-p4-hmi-ai-display-800x480-ips-touch-screen/tree/HEAD/example).
- Insert a FAT32 card and use **Field Logger → Scan + save**.
- With the H2 module in its slot, open **Zigbee Scan**. The bars should start to move within a few seconds.

If something misbehaves, note the board version and the serial log from USB1 at 115200 baud.

## Board notes

- RGB panel: DE 2, PCLK 3 at 18 MHz, HSYNC 40 (4/8/8), VSYNC 41 (4/16/16); data B 8/7/6/5/4, G 14/13/12/11/10/9, R 19/18/17/16/15. The P4 feeds it from PSRAM without bounce buffers.
- I2C SDA 45, SCL 46: GT911 (INT 42, RST 36) and an STC8 helper chip at 0x2F for the backlight, the amplifier and the UART / SPI switch.
- microSD on SDMMC slot 0 with one data line: CLK 43, CMD 44, D0 39, 10 MHz. The Arduino core's `SD_MMC` is not used, because its P4 defaults pulse GPIO45 as a card power switch, and that is the I2C line here.
- C6 on SDIO: CLK 53, CMD 54, D0–D3 52/51/50/49, reset 20.
- Wireless slot: serial on GPIO31 and GPIO32. HEXDECK only listens there until it hears its own module, so other modules are left alone.
- There is no RTC. The CSV `rtc_local` column stays blank; `elapsed_s` is always filled.
- Audio, microphone, camera and USB2 are not used.

## Rebuild

Arduino CLI with Arduino-ESP32 **3.3.13**. No extra libraries are required.

~~~sh
bash tests/run.sh
./build.sh          # both versions, or: ./build.sh prev3 | postv3
sha256sum -c SHA256SUMS.txt
~~~

Run `python3 web/manifest.py` from the repository root afterwards. Most sources are shared with the other boards; `python3 tools/check_shared.py` confirms the copies match. Board-specific code is in `CrowBoard.h`.
