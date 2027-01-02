# HEXDECK H2 radio module

Firmware for Elecrow's plug-in **ESP32-H2 wireless module**, a second radio for a HEXDECK. It adds what the main board cannot hear:

- **Zigbee Scan**: energy on 802.15.4 channels 11–26, and the Zigbee and Thread networks that talk there.
- **Drone ID, long range**: Remote ID sent over Bluetooth 5 coded PHY.

It only listens. The H2 has no Wi-Fi, so Deauth Alarm, Fake AP and 5 GHz still need a [C5 scanner](../c5-scanner/). It works on a real module in a CrowPanel; long-range drones have not been confirmed on their own.

## Install

1. In desktop Chrome or Edge, [open the flasher](https://anubisdarkwatch.github.io/HexDeck/) and select **ESP32-H2 module**.
2. Connect the module's **own USB-C port**, choose **Connect device** and confirm. If it cannot connect, hold BOOT, tap RST and release BOOT. Press RST after verification.
3. Turn the CrowPanel off, plug the module into the wireless slot, and turn it on.
4. Open **Zigbee Scan**. HEXDECK finds the module within a few seconds.

This replaces the module's Zigbee demo firmware. Manual install: `esptool --chip esp32h2 write-flash 0x0 HexDeck-H2-Module-ESP32-H2-v2.12.0.bin`.

## Light

| Blue LED | Meaning |
| --- | --- |
| Two short blinks a second | Ready |
| Even blink | Listening for a tool |
| Fast flicker | Heard a network or a drone |

## Other boards

Any ESP32-H2 board with 4 MB of flash works. Besides the CrowPanel slot, it can use the [link pins](../../README.md#dual-band-wi-fi-the-c5-scanner-add-on) of the other HEXDECK boards in place of a C5 scanner: GPIO24 (TX), GPIO23 (RX) and GND, either way round.

## Line protocol v1

115200 baud, 8N1, on USB and on UART0, one message per line.

~~~
module -> host   HXS1 RADIO <board> <version> [zigbee] [far]        every second
host -> module   HXS1 ASSIST OFF|ZIGBEE|RIDL
module -> host   HXS1 ZB <channel> <frames> <energy dBm>
                 HXS1 ZN <pan> <channel> <source> <rssi> <T|Z>
                 HXS1 RID <mac> <rssi> <25-byte message as hex> L
~~~

A job ends 10 seconds after its last `ASSIST` line; HEXDECK repeats it every 3. The module says `RADIO` where a C5 scanner says `HELLO`, so a HEXDECK never asks it for Wi-Fi scans.

To try it without a HEXDECK, open its USB port at 115200 baud and send `HXS1 ASSIST ZIGBEE`.

## Build

Arduino-ESP32 3.3.13 with the ESP32-H2 libraries: `./build.sh`. It checks the images and writes the merged installer image and `SHA256SUMS.txt`. `Arsenal.h`, `Live.h`, `LongRange.h` and `Version.h` are copies from the host firmware, and `Mesh154.h` from the C5 scanner; `python3 tools/check_shared.py` keeps them equal.
