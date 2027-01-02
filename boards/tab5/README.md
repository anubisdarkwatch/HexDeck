# HEXDECK 2.12.0 · Darkwatch Edition

Anubis Darkwatch • M5Stack Tab5 • ESP32-P4 before revision 3.00

**COMMAND THE SPECTRUM.**

**2.12.0** adds [Room Check](../../README.md#room-check), [Gadget Finder](../../README.md#gadget-finder), body cameras in [Camera Finder](../../README.md#camera-finder), a [WiGLE](../../README.md#field-logger) file and two more warnings in [Deauth Alarm](../../README.md#deauth-alarm). Long lists now have a **Page** control. Room Check has listed real cameras on a 5-inch board with a C5 scanner. The Wi-Fi parts need a C5 scanner with 2.12 too.

**2.10.0** adds a [Web UI](../../README.md#hexdeck-in-a-browser) that shows the screen in a browser, which works on a real Tab5. It also adds more camera names in [Camera Finder](../../README.md#camera-finder), shown as *Maybe a camera*, and a clearer [Drone ID](../../README.md#drone-id) when an emergency looks spoofed.

**2.9.0** adds up to [three C5 scanners over Bluetooth](../c5-scanner/) with a map in Signal Finder, which works on a real Tab5. It also adds [Crowd Alarm and possible-spoof marks in Drone ID](../../README.md#crowd-alarm), a fourth home page and [Auto-check](../../README.md#updates-over-wi-fi) for updates.

**2.8.0** adds [FPV Video](../../README.md#fpv-video), which finds analog 5.8 GHz video with a [C5 scanner](../c5-scanner/). Experimental: it has not met a real transmitter yet.

**2.7.0** explains a failed Wi-Fi join: name not found, 5 GHz only, password not accepted, security type or no address. A network in Wi-Fi Survey has a **Join** button, and the typed password can be shown. With a [C5 scanner](../c5-scanner/) 2.7 connected, Channel Map has a **Spectrum** button. The spectrum has not run on this board yet.

2.4.0 let an [ESP32-H2 module](../h2-module/) on the link pins supply Zigbee Scan and long-range Bluetooth. Nothing else changed, and it has not run on hardware yet.

2.3.0 added [Camera Finder](../../README.md#camera-finder) and improved [Drone ID](../../README.md#drone-id): emergencies show in red, the pilot's message can be read, and Bluetooth 5 long range is heard with a C5 scanner. None of this has run on hardware yet.

2.2.0 added [Home Guard](../../README.md#home-guard) and [Fake AP](../../README.md#fake-ap), showed who made each access point and network device, and brought a Demo mode (**Settings → Demo**) that fills the screens with made-up data for filming. On the Tab5, Fake AP needs a C5 scanner with firmware 2.2. None of this has run on hardware yet.

**2.1.1** makes the opening much smoother. The artwork is prepared once in the panel's own pixels, and each frame draws only the parts that light up. The glyph rain now starts with the home screen. On the serial port the board reports how many frames it managed.

**2.1.0** animates the opening: the mast is drawn, the dish sends its signal and the logo lights up as it passes. Tap to skip it, or turn it off with **Settings → Motion**. **Settings → Update** installs later versions [over Wi-Fi](../../README.md#updates-over-wi-fi). Updates have not run on hardware yet.

**2.0.0** adds eight tools (Signal Finder, Drone ID, Zigbee Scan, Security Check, Tracker Finder, Deauth Alarm, LAN Scan and GPS), groups everything on three home pages with new artwork, and gives every screen a moving instrument or ambient effect (**Settings → Motion** turns it off). Logger files gain four GPS columns. The [main README](../../README.md#what-each-tool-does) describes each tool. The new tools have only been tested on a computer with made-up data, not on hardware. Deauth Alarm and Zigbee Scan need a C5 scanner here; Drone ID uses Bluetooth, plus Wi-Fi with a scanner. A serial GPS can go on Port A.

1.3.1 retones the interface gold to the metallic gold of the menu icons.

1.3.0 adds dual-band Wi-Fi: plug a [HEXDECK C5 scanner](../c5-scanner/) such as the LilyGO T-Dongle-C5 into the USB-A port (or wire one to Port A, G53 / G54, either way round) and Wi-Fi Survey, the channel map, Watch Mode and Field Logger cover 2.4 and 5 GHz. HEXDECK powers both ports. Untested on hardware so far.

1.2.2 restyled the tool screens to match the launcher: bevelled list rows, red-to-gold signal meters, a gilded inspector panel, gradient channel bars and a bevelled WATCH action.

On the splash and launcher, HEX and ANUBIS appear in red, with DECK and DARKWATCH in gold. The launcher jackal is now red. The splash jackal and H badges retain their gold finish. The launcher features animated Egyptian hieroglyphs in deep red. The leading glyphs fade directly into the trails. Tap the splash to skip it. The tools use gold and black icons with ruby accents, Orbitron headings and controls, and DM Mono readings.

**Settings → Motion** turns animation on or off everywhere. The choice is stored on the Tab5 and loaded at startup. A fresh installation defaults to on. If saving fails, the current session still uses the new choice.

[Preview](../../docs/preview.gif) is a loop rendered from the firmware drawing code. Tool-Previews.png shows sample data. On the device the launcher stays open until you tap a tile.

## Upgrade from HEXDECK 1.2.1, 1.2.0 or HexInk 1.1.1

Keep your existing microSD card. HEXDECK checks `/HEXDECK/WIFI.TXT` first. If it is missing, HEXDECK reads `/HEXINK/WIFI.TXT`. A malformed new profile must be fixed or removed before the old one can load. New sessions go into `/HEXDECK`. The previous CSV folders under `/HEXINK` stay untouched. The mDNS hostname is now `hexdeck`.

**Choose one installation method.** For a standard installation use the merged file below. To keep internal settings on a Tab5 previously flashed with the merged pre-V3 HEXDECK 1.2.1, 1.2.0 or HexInk 1.1.1 release, see the optional app-only method.

## Standard installation

[Download the merged Tab5 v2.12.0 firmware](../../docs/firmware/HexDeck-Tab5-preV3-Darkwatch-v2.12.0.bin)

Use the pre-V3 Tab5 you used for the previous build. Check the P4 silicon revision if you have several Tab5s. This image targets revisions below 3.00. Back up any internal settings you want to keep. Writing a merged image replaces the previous app and the settings area.

Connect with a USB data cable. In ESP Tool, select the Tab5 port, add the single BIN at **0x0** and leave full-chip erase disabled. Start the write and reset the Tab5 after verification. The microSD is optional.

With esptool 5 on Windows, substitute the correct COM port.

~~~powershell
py -m esptool --chip esp32p4 --port COM7 --baud 460800 write-flash 0x0 ../../docs/firmware/HexDeck-Tab5-preV3-Darkwatch-v2.12.0.bin
~~~

## Optional update with settings retained

Only use this method on a pre-V3 Tab5 still booting the original app0 slot from the merged HEXDECK 2.2.0, 2.1.1, 2.1.0, 2.0.0, 1.3.1, 1.3.0, 1.2.2, 1.2.1, 1.2.0 or HexInk 1.1.1 release. Its partition table and bootloader match this release. After an update over Wi-Fi the Tab5 may be running from app1, where this method has no effect: use **Settings → Update** or the merged file instead. Leave full-chip erase disabled. Write only `upgrade/HexDeck-Tab5-preV3-v2.1.1-app-only.bin` at **0x10000**. Never flash that file at 0x0. This keeps the existing settings area and its internal preference keys. Reset after verification and check Settings for HEXDECK 2.1.1.

## Controls

- **Wi-Fi Survey** lists nearby 2.4 GHz APs by signal and shows signal bars and channel counts on the right. Tap an entry to view its BSSID, channel, RSSI and authentication.
- **BLE Explorer** runs a six-second passive scan. Open an entry to inspect the advertised fields and raw payload.
- **Network Tools** provides the touch keyboard and optional SD profile. On your own LAN, check DHCP details, ping the gateway and view advertised mDNS services. The optional plaintext file /HEXDECK/WIFI.TXT has the SSID on line one and password on line two.
- **Watch Mode** starts with Watch in the upper right of a Wi-Fi or BLE detail screen. Three missed checks trigger an alert. A new sighting clears it. BLE address rotation can affect matching.
- **Field Logger** saves and verifies combined Wi-Fi and BLE rounds on a FAT32 microSD. Each session uses a new folder under /HEXDECK. Wait for the saved and verified message before removing the card.
- **Settings** adjusts both intervals, switches motion and Demo mode, and opens the touch test.

## Build and verification

Open firmware/HexDeck/HexDeck.ino with Arduino-ESP32 3.3.7. Install [M5Unified](https://github.com/m5stack/M5Unified/tree/96576a14247ddc935149145aa6b51943464120f1) and [M5GFX](https://github.com/m5stack/M5GFX/tree/28d47949bdc84f30881623476f555398e2194313) at the linked revisions. The P4 uses the onboard C6 for Wi-Fi and BLE via ESP-Hosted. The C6 needs hosted BLE HCI support. The merged image programs the P4 only.

~~~sh
arduino-cli compile -b esp32:esp32:m5stack_tab5:ChipVariant=prev3,PSRAM=enabled --build-path build-tab firmware/HexDeck
~~~

The source includes the nineteen icons in ToolIcons.h (drawn by `tools/art/icons.py`, packed by `tools/art/pack.py`) and packed artwork and font masks in DarkwatchAssets.h. Darkwatch.h draws the screens. GlyphRain.h animates 48 signs from Noto Sans Egyptian Hieroglyphs. The software targets an 80 ms frame interval and updates only changed cells. Each column has its own timing. Actual frame rate depends on hardware.

`bash build.sh` compiles the sketch and runs `package.py`, which checks the bootloader, partition table and app against the merged image and writes both release files and SHA256SUMS.txt. `bash tests/run.sh` runs the host tests.

The firmware passed compilation, image integrity checks, host tests for BLE field decoding and watch history, mock card tests for profile selection and log paths, and a desktop rendering check with animation enabled and disabled. Physical display, touch, radio and SD testing is pending.

The merged BIN includes the bootloader at 0x2000, partition table at 0x8000, OTA selector at 0xe000 and application at 0x10000. Only trailing padding after the app was removed. SHA256SUMS.txt contains both file digests.
