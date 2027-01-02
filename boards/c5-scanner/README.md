# HEXDECK C5 scanner

A dual-band (2.4 + 5 GHz) Wi-Fi survey radio for HEXDECK, built on the ESP32-C5. One sketch, three boards:

| Board | Build | Link to HEXDECK | LED |
| --- | --- | --- | --- |
| LilyGO T-Dongle-C5 | `./build.sh tdongle` | USB-A plug (Tab5 USB host), or UART pads TX GPIO11 / RX GPIO12 | not used, the screen shows the state; it may flash in random colours |
| Seeed XIAO ESP32C5 | `./build.sh xiao` | D6 = GPIO11 (TX), D7 = GPIO12 (RX) | user LED blinks while scanning |
| ESP32-C5-DevKitC-1 | `./build.sh devkit` | J3 GPIO4 (TX), GPIO5 (RX) | RGB LED breathes gold; red flash on a request |

Always connect GND as well. HEXDECK's own wiring and pins for each host board are in the [main README](../../README.md#dual-band-wi-fi-the-c5-scanner-add-on). Flash with the [web installer](https://anubisdarkwatch.github.io/HexDeck/) or the merged images in `docs/firmware` (written at `0x0`; the C5 bootloader sits at `0x2000`).

On the DevKitC-1, GPIO11 and GPIO12 are wired to the on-board USB-UART bridge, which is why its link uses GPIO4 and GPIO5. Either of the DevKit's USB ports works for flashing and for the USB serial output.

## What it does

The C5 scans passively, 150 ms per channel, across 2.4 GHz and every 5 GHz channel its regulatory setting allows (about 6 s per sweep), then starts again straight away. While it serves a HEXDECK over Bluetooth, which shares its radio, it listens for 250 ms per channel. Channels that turn up unexpectedly empty get a second turn, and a network missed once stays listed for that one sweep. It keeps the 128 strongest networks of each sweep. A HEXDECK request is answered with the next finished sweep, on the port it came in on, so a result is never more than one sweep old.

It talks on these ports at once, and over Bluetooth (below): the USB serial port (USB-Serial-JTAG, so plugging the T-Dongle into a laptop shows the same lines) and the UART link, both at 115200 baud 8N1.

### Listening modes (2.0)

A HEXDECK 2.0 or later can ask the scanner to stop surveying and listen instead. A mode ends 10 seconds after the last request, or at once when a scan is asked for. All modes only receive.

| Mode | Radio | Used by |
| --- | --- | --- |
| `SNIFF`, `SNIFF5` | Monitor mode, hopping both bands or 5 GHz only, 200 ms per channel | Deauth Alarm |
| `NAMES`, `NAMES5` | As above, reporting which radio uses which network name (2.2) | Fake AP |
| `CAMS` | As above, mostly on 2.4 GHz, reporting signs of licence plate and body cameras (2.3) | Camera Finder |
| `ROOM` | 2.4 and 5 GHz, data frames too, reporting radios of camera, speaker and glasses makers, and Pwnagotchis (after 2.11) | Room Check, Gadget Finder |
| `RIDL` | As `RID`, taking turns with Bluetooth 5 long range (2.3) | Drone ID, on boards that cannot hear it themselves |
| `RID` | Monitor mode, mostly channel 6, also 1, 11, 44 and 149 | Drone ID |
| `TRACK` | Monitor mode on one channel, signal of one BSSID | Signal Finder at 5 GHz |
| `ZIGBEE` | Wi-Fi off, 802.15.4 radio on channels 11–26, 220 ms each | Zigbee Scan |
| `WAVE`, `WAVE5` | Raw samples across 2.4 or 5 GHz (2.7) | Spectrum |
| `FPV` | Raw samples on channels 100–177 (2.8) | FPV Video |

### Bluetooth link (2.7)

The scanner also talks over Bluetooth LE, so it can sit on any USB charger with no wire to the HEXDECK. The CrowPanel, from 2.9 the Tab5 and from 2.11 the [pocket board](../pocket/) use it: **Settings → C5 Link** lists the scanners nearby, and a tap pairs one.

- The lines are the same as on the other ports. They travel as writes to and notifications from one characteristic (service `2ca12ebf-79fb-4129-b7af-2736d84db766`). `HXS1 HI <host name>` every 5 seconds keeps the link open; the scanner hangs up after 20 seconds of silence.
- It serves one HEXDECK at a time and only advertises while no HEXDECK uses it over a wire. The link is not encrypted: it carries what anyone nearby can hear anyway.
- Wi-Fi and Bluetooth share the C5's single radio, so Deauth Alarm and Fake AP may miss some frames.
- `RIDL` works as `RID` over Bluetooth, because long range needs the Bluetooth radio to itself.

A T-Dongle-C5 and a CrowPanel run this link on real hardware, reconnect by themselves and held it for 30 minutes with the spectrum running. Longer runs, and the XIAO and DevKit, are not confirmed.

### Several scanners

From 2.9.

A CrowPanel, Tab5 or pocket board can link up to three scanners over Bluetooth. Pair the first, then tap the others on the same screen. If they know `SHARE` (their HELLO says `share`), they divide the work: the first takes 2.4 GHz and the others 5 GHz, half of it each when there are three.

- Wi-Fi Survey, Security Check, Home Guard and the rest get one merged list once all parts are in. Deauth Alarm, Fake AP, Drone ID and Zigbee Scan split their channels too. Camera Finder overlaps on 2.4 GHz.
- Signal Finder shows how strong each of two scanners hears the network. With three it draws a map (not on the pocket board): put the scanners in a triangle around the area, 1 at the left, 2 at the right and 3 at the far end, in the order the C5 Link screen lists them. A dot shows roughly where the Wi-Fi network is between them.
- The map compares signal strengths, so walls, antennas and different boards bend it. It cannot place anything outside the triangle, and it does not work for Bluetooth targets.
- Spectrum and FPV Video use one scanner only.
- If one drops out, a survey that was running ends with what came in, and the others take over its channels.
- An older scanner can be paired but only stands by.

A CrowPanel has linked a T-Dongle-C5 and a Waveshare ESP32-C5-Zero (DevKit firmware) at once. With a second Zero it held three links and drew the map, which put a router about where it was. A Tab5 has done the same with these three scanners. How long the links hold and the merged survey are not confirmed on hardware.

### GPS relay (2.0)

The XIAO and DevKit pass on a 3.3 V serial GPS (9600 baud), so a HEXDECK with one link port can have both. Connect the GPS module's TX to either pin: XIAO D4 / D5 (GPIO23 / GPIO24), DevKitC-1 v1.2 header J3 GPIO23 / GPIO24. The scanner only listens on them. The T-Dongle has no spare pins.

Of the listening modes, only the spectrum is confirmed on hardware. The relay has not run on hardware yet.

## T-Dongle-C5 screen

- **Boot:** hieroglyph rain, the HEXDECK wordmark wipes in with a gold shimmer, then *DUAL-BAND SCANNER*.
- **Live view:** per-channel bars for 2.4 GHz (1–13) and 5 GHz (36–165). A gold sweep line follows the radio across the bands while it scans; bars ease to each new result. Below: the AP total, the split by band and a ticker of the strongest networks. A red **LINK** badge names the HEXDECK that last asked for a scan.
- **Listening modes:** a radar with a red pulse and a counter for deauths, drones, camera signs or frames read, an energy meter for Zigbee channels, and a large signal reading for Signal Finder.
- **BOOT button:** tap to switch to the five strongest networks with band tags and signal bars; hold for a second to replay the intro.

## Spectrum (2.7)

`MODE WAVE` and `MODE WAVE5` measure how strong the air is at each frequency, whatever is transmitting. The samples come from a test block in the C5 that Espressif does not document. The [ESP-SDR](https://github.com/ESPARGOS/esp-sdr) project found and described it; `Capture.h` is this project's own code, written from those hardware facts. The receiver always sets its own gain, so the scanner learns the noise at each gain and reports dB above it. The first two or three sweeps only teach it. Levels are not calibrated. Neighbouring stops are caught at different moments, so a burst can leave a small step between them. Both bands work on a T-Dongle-C5.

## Analog video (2.8)

`MODE FPV` looks for analog FM video on channels 100 to 177, 5490 to 5895 MHz. It takes four snapshots per channel, and 32 where those show a signal of constant strength, which Wi-Fi and digital video do not have. It is reported as possible if its frequency also stays spread over more than 2 MHz, in three sweeps in a row. A snapshot lasts 26 µs, less than a picture line, so `Video.h` lays all of them on top of each other by the processor's clock: if they fit at 63.56 or 64 µs, they are the lines of an NTSC or PAL picture. That arithmetic passes `crowpanel-p4/tests/video.cpp` with made-up video, Wi-Fi, digital video, plain carriers and noise. The sweep runs on a T-Dongle-C5; it has not met a real transmitter yet.

That a C5 can receive such video at all was shown by [C5VRX](https://github.com/colonelpanichacks/C5VRX); no code of it is used here.

`tools/preview/preview.cpp` renders the screen on a PC with made-up scan data, and `tools/make_assets.py` rebuilds `C5Assets.h` from the site's wordmark and glyph art.

## Line protocol v1

One message per line, `\n` terminated:

```
scanner -> host   HXS1 HELLO <board> <version> 2.4+5 modes names cams wave fpv share room   every second
                  HXS1 STEP <channels done> <of>    (while a request waits)
                  HXS1 BEGIN <seq>
                  HXS1 AP <bssid> <channel> <rssi> <auth> <ssid> [w]   one per network; w: WPS on
                  HXS1 END <seq> <count>     or     HXS1 FAIL <seq>
                  HXS1 GPS <NMEA sentence>
host -> scanner   HXS1 SCAN <seq> <host name>
                  HXS1 HI <host name>                              keeps a Bluetooth link open
                  HXS1 SHARE <0-4>                                 of several scanners: 1 takes 2.4 GHz, 2 5 GHz, 3 and 4 its lower and upper half, 0 all; holds for 15 s
                  HXS1 MODE SCAN|SNIFF|SNIFF5|NAMES|NAMES5|CAMS|ROOM|WAVE|WAVE5|FPV|RID|RIDL|ZIGBEE|TRACK <bssid> <channel>
while listening:
scanner -> host   HXS1 STAT <channel> <frames> <deauths>
                  HXS1 DEAUTH <channel> <rssi> <D|A> <from> <bssid> <to> <reason>
                  HXS1 TRICK <1-4> <channel> <rssi> <bssid> <value>         1 login flood (how many), 2 forged order to move (channel), 3 to be silent (ms), 4 an order that looks real (channel)
                  HXS1 NAME <channel> <rssi> <bssid> <ssid>        each pair once per 4 s
                  HXS1 RID <mac> <rssi> <25-byte message as hex> [L]      L: long-range Bluetooth
                  HXS1 CAM <sign> <channel> <rssi> <mac>           sign: see arsenal::Sign
                  HXS1 THING <kind> <channel> <rssi> <mac>         kind: see arsenal::Thing
                  HXS1 ZB <channel> <frames> <energy dBm>
                  HXS1 ZN <pan> <channel> <source> <rssi> <T|Z>    Thread or Zigbee
                  HXS1 TRK <rssi>
                  HXS1 WV <2|5> <highest gain met> <100 levels as characters from '0', 1 dB apart>
                  HXS1 WV V <gain> <levels>                        the video band: 20 channels of 4 levels, then 20 empty
                  HXS1 FPV <MHz> <dB> <1 possible|2 lines found> <0|525|625>
                  HXS1 WVERR <code>
```

`<ssid>` is hex-encoded bytes, or `-` for a hidden network. `<auth>` is the ESP-IDF `wifi_auth_mode_t` number. HEXDECK's side is `DualBand.h` in each board folder; `tests/dualband.cpp` checks its parser.

## Build

2.4.0 moves the 802.15.4 code to `Mesh154.h`, shared with the [H2 module](../h2-module/). It behaves as before.

Arduino-ESP32 3.3.13 (with the ESP32-C5 libraries). `build.sh` compiles and then runs `package.py`, which checks the images and writes the merged installer image and `SHA256SUMS.txt`.
