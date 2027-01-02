# HEXDECK

**COMMAND THE SPECTRUM.** · Anubis Darkwatch

HEXDECK is a touchscreen Wi-Fi and Bluetooth LE field toolkit for the LILYGO T-Display-P4 AMOLED, M5Stack Tab5, Elecrow CrowPanel Advanced 5″, Seeed reTerminal Sticky (e-paper), the pocket-size Seeed 1.47″ Touch Display with XIAO ESP32-S3 Plus, and the Sunton ESP32-S3 4.3″, 5″ and 7″ boards. **HEXDECK Lite** brings the same tools to 320 × 240 screens: the 2.8″ and 3.2″ “Cheap Yellow Display” boards, M5Stack Core2 and CoreS3. Survey channels, find trackers, drones and plate cameras, grade Wi-Fi security, watch for deauth attacks and Bluetooth popup spam, scan Zigbee and log everything with GPS to microSD. Install over USB from your browser.

**New in 2.12:** [Room Check](#room-check) lists cameras, recorders, speakers and trackers after a two-minute walk through a room. It has found real cameras of four makers. [Gadget Finder](#gadget-finder) looks for smart glasses, Flipper Zeros and Pwnagotchis, and [Camera Finder](#camera-finder) also for police body cameras; these two have not met the real thing yet. [Field Logger](#field-logger) writes a file for WiGLE when it has a GPS, and [Deauth Alarm](#deauth-alarm) also warns of login floods and forged orders.

Update your C5 scanners too: on a CrowPanel, Tab5 or portable C5 they do the Wi-Fi part.

**New in 2.11:** the pocket-size [Seeed 1.47″ board](boards/pocket/) links to a C5 scanner over Bluetooth, so it gets 5 GHz with no wires. This works on a real board.

**New in 2.10:** HEXDECK in a [browser](#hexdeck-in-a-browser). The [portable C5](boards/c5-portable/) is a thumb-size board on a power bank, and your phone is its screen. It works on a real LilyGO T-Dongle-C5 and Waveshare ESP32-C5-Zero. On a CrowPanel or Tab5, **Web UI** shows the board's own screen on a phone or computer; it works on both.

Camera Finder knows more names, not yet tried on a real camera. Drone ID says so when every emergency it hears looks spoofed, which works with real spoofers.

**New in 2.9:** a CrowPanel or Tab5 links up to [three C5 scanners](boards/c5-scanner/#several-scanners) over Bluetooth. They share the scanning, and Signal Finder draws a rough map of where a Wi-Fi network is between them. This works on real hardware on both boards. [Auto-check](#updates-over-wi-fi) can look for a new version once a day; it is off by default and has not run on hardware yet.

There are also two warnings about gadgets that pretend to be many. [Crowd Alarm](#crowd-alarm) spots Bluetooth popup spam, and [Drone ID](#drone-id) marks possible spoofed drones. The tools now sit on four home pages, with the new **Detect** page for drones, video, trackers and cameras.

**New in 2.8:** [FPV Video](#fpv-video) finds analog 5.8 GHz video from drones and wireless cameras with a C5 scanner. It is **experimental**: it runs on hardware and passes tests with made-up signals, but has not met a real transmitter yet.

**New in 2.7:** the CrowPanel uses a C5 scanner over Bluetooth, so a T-Dongle-C5 on any USB charger adds 5 GHz with no wires. Channel Map gains a live [spectrum waterfall](#channel-map) for 2.4 and 5 GHz. Both work on real hardware with that pair. Every board now says why joining Wi-Fi failed, and the CrowPanel can update its Wi-Fi chip.

**New in 2.6:** a pocket HEXDECK for the Seeed Studio 1.47″ Touch Display powered by XIAO ESP32-S3 Plus. Its screen is only 33 × 18 mm, so it shows one thing at a time in large type: swipe or press a button for the next tool or page. It works on a real board; not every tool and add-on has been confirmed one by one. Nothing visible changes on the other boards.

**New in 2.5:** HEXDECK runs on the Seeed Studio reTerminal Sticky, a battery-powered e-paper board. It replaces HexInk, the firmware HEXDECK grew out of. Its screens use larger type made for the paper. The display and touch navigation work on a real board; the tools have not been confirmed on it yet. Nothing visible changes on the other boards.

**New in 2.4:** HEXDECK runs on the Elecrow CrowPanel Advanced 5″ (ESP32-P4), and Elecrow's plug-in ESP32-H2 module gives it Zigbee Scan and long-range drone listening. Both work on real hardware; long-range drone listening has not been confirmed on its own. The other boards gain support for the same module on their link pins; nothing else changes for them.

**New in 2.3:** Camera Finder looks for Flock-style licence plate cameras by their Wi-Fi and Bluetooth. Drone ID shows emergencies in red, reads the pilot's own message and hears Bluetooth 5 long range. Both pass host tests but have not run on hardware yet.

**New in 2.2:** Home Guard watches your own network for impostors and weaker security, Fake AP spots a radio posing as many networks, addresses show who made the device, and Demo mode fills the screens with made-up data for filming. These pass host tests but have not run on hardware yet.

**New in 2.1:** an animated opening, and updates over Wi-Fi on every board except the two CYDs. 2.1.1 makes the opening much smoother. Updates over Wi-Fi have not run on hardware yet.

**New in 2.0:** eight more tools, three home pages with new artwork, and a moving display on every screen. The new tools pass host tests with made-up data but have not run on hardware yet.

[Open the USB firmware installer](https://anubisdarkwatch.github.io/HexDeck/) · [LILYGO guide](boards/lilygo-p4/) · [Tab5 guide](boards/tab5/) · [CrowPanel guide](boards/crowpanel-p4/) · [reTerminal Sticky guide](boards/sticky/) · [Pocket guide](boards/pocket/) · [Sunton ESP32-S3 guide](boards/esp32-8048s043/) · [HEXDECK Lite guide](boards/lite/) · [C5 scanner guide](boards/c5-scanner/) · [Portable C5 guide](boards/c5-portable/) · [H2 module guide](boards/h2-module/)

[![HEXDECK 2.1: the Survey home page with Tracker Finder, Deauth Alarm, Drone ID and Zigbee Scan, drawn by the firmware with sample data](docs/assets/hero.jpg)](https://anubisdarkwatch.github.io/HexDeck/)

## Choose your board

| Board | Version | Chip | Download |
| --- | --- | --- | --- |
| LILYGO T-Display-P4 V1 · 4.1″ AMOLED | 2.12.0 · 1.3.1 ran on hardware | P4 rev 0.01–1.99 | [Merged BIN](https://anubisdarkwatch.github.io/HexDeck/firmware/HexDeck-T-Display-P4-AMOLED-preV3-v2.12.0.bin) |
| LILYGO T-Display-P4 V1 · 4.1″ AMOLED | 2.12.0 · 1.3.1 ran on hardware | P4 rev 3.01–3.99 | [Merged BIN](https://anubisdarkwatch.github.io/HexDeck/firmware/HexDeck-T-Display-P4-AMOLED-v3.01-plus-v2.12.0.bin) |
| M5Stack Tab5 · pre-V3 | 2.12.0 · works on hardware, with C5 scanners over Bluetooth | P4 rev 0.01–1.99 | [Merged BIN](https://anubisdarkwatch.github.io/HexDeck/firmware/HexDeck-Tab5-preV3-Darkwatch-v2.12.0.bin) |
| Elecrow CrowPanel Advanced 5″ · V1.0, V1.2 | 2.12.0 · works on hardware (V1.2) | P4 rev 0.01–1.99 | [Merged BIN](https://anubisdarkwatch.github.io/HexDeck/firmware/HexDeck-CrowPanel-5-P4-V1.x-v2.12.0.bin) |
| Elecrow CrowPanel Advanced 5″ · V2.0 | 2.12.0 · untested on hardware | P4 rev 3.01–3.99 | [Merged BIN](https://anubisdarkwatch.github.io/HexDeck/firmware/HexDeck-CrowPanel-5-P4-V2.0-v2.12.0.bin) |
| Seeed reTerminal Sticky · 3.97″ e-paper | 2.12.0 · experimental, screen and touch work on hardware | ESP32-S3 | [Merged BIN](https://anubisdarkwatch.github.io/HexDeck/firmware/HexDeck-reTerminal-Sticky-v2.12.0.bin) |
| Seeed 1.47″ Touch Display · XIAO ESP32-S3 Plus | Pocket 2.12.0 · works on hardware | ESP32-S3 | [Merged BIN](https://anubisdarkwatch.github.io/HexDeck/firmware/HexDeck-Pocket-XIAO-1.47-v2.12.0.bin) |
| ESP32-8048S043C · 4.3″ | 2.12.0 · experimental, untested on hardware | ESP32-S3 | [Merged BIN](https://anubisdarkwatch.github.io/HexDeck/firmware/HexDeck-ESP32-8048S043-v2.12.0.bin) |
| ESP32-8048S050C · 5″ | 2.12.0 · experimental, untested on hardware | ESP32-S3 | [Merged BIN](https://anubisdarkwatch.github.io/HexDeck/firmware/HexDeck-ESP32-8048S050-v2.12.0.bin) |
| ESP32-8048S070C · 7″ | 2.12.0 · experimental, untested on hardware | ESP32-S3 | [Merged BIN](https://anubisdarkwatch.github.io/HexDeck/firmware/HexDeck-ESP32-8048S070-v2.12.0.bin) |
| ESP32-2432S028R · 2.8″ CYD | Lite 2.12.0 · experimental, touch confirmed on hardware (1.0.1) | ESP32 | [Merged BIN](https://anubisdarkwatch.github.io/HexDeck/firmware/HexDeck-Lite-CYD-ESP32-2432S028R-v2.12.0.bin) |
| ESP32-2432S032 · 3.2″ CYD | Lite 2.12.0 · experimental, display and touch confirmed on hardware (1.0.2) | ESP32 | [Merged BIN](https://anubisdarkwatch.github.io/HexDeck/firmware/HexDeck-Lite-CYD-ESP32-2432S032C-v2.12.0.bin) |
| M5Stack Core2 | Lite 2.12.0 · experimental, untested on hardware | ESP32 | [Merged BIN](https://anubisdarkwatch.github.io/HexDeck/firmware/HexDeck-Lite-M5Stack-Core2-v2.12.0.bin) |
| M5Stack CoreS3 | Lite 2.12.0 · 1.0.0 tested on hardware | ESP32-S3 | [Merged BIN](https://anubisdarkwatch.github.io/HexDeck/firmware/HexDeck-Lite-M5Stack-CoreS3-v2.12.0.bin) |

Use **desktop Chrome or Edge** with a USB data cable. Choose the exact board, select **Connect device**, pick its serial port and review the confirmation. The installer checks the chip and silicon revision. The LILYGO, Tab5 and CrowPanel all report an ESP32-P4, so you must choose the physical model. The 4.05″ LILYGO TFT and Tab5 V3 are unsupported.

**A full install replaces your firmware and resets internal settings.** Back up first. The installer writes one merged image at `0x0`, leaves microSD and any C6 firmware alone, and verifies the write. For compatible Tab5 upgrades, [an app-only option](boards/tab5/#optional-update-with-settings-retained) is available separately.

## Dual-band Wi-Fi: the C5 scanner add-on

HEXDECK's own radios hear 2.4 GHz only. Add an ESP32-C5 board running the **HEXDECK C5 scanner** firmware and Wi-Fi Survey, the channel map, Watch Mode and Field Logger cover **2.4 and 5 GHz**. The scanner sweeps both bands without pause; HEXDECK asks it for each scan and shows “2.4 + 5 GHz” on the survey screen when it is connected. Unplug it and HEXDECK goes back to its own radio. Scanner firmware 2.0 also listens for deauths on both bands, drone Remote ID, Zigbee and Thread networks, and single 5 GHz access points for Signal Finder. Fake AP needs scanner firmware 2.2. Version 2.3 adds Camera Finder and long-range Bluetooth drones. Version 2.7 adds the Bluetooth link and Spectrum, and 2.8 FPV Video. 6 GHz (Wi-Fi 6E/7) is not possible: no ESP32 radio receives it.

| Scanner board | Connects by | Download |
| --- | --- | --- |
| LilyGO T-Dongle-C5 | Bluetooth to a CrowPanel, Tab5 or Seeed 1.47″, the Tab5's USB-A port, or 3 wires to its TX/RX pads. Its screen shows a live 2.4/5 GHz channel display | [Merged BIN](https://anubisdarkwatch.github.io/HexDeck/firmware/HexDeck-C5-Scanner-LilyGO-T-Dongle-C5-v2.12.0.bin) |
| Seeed XIAO ESP32C5 | Bluetooth to a CrowPanel, Tab5 or Seeed 1.47″, or 3 wires: D6 (TX), D7 (RX), GND | [Merged BIN](https://anubisdarkwatch.github.io/HexDeck/firmware/HexDeck-C5-Scanner-XIAO-ESP32C5-v2.12.0.bin) |
| Espressif ESP32-C5-DevKitC-1, Waveshare ESP32-C5-Zero | Bluetooth to a CrowPanel, Tab5 or Seeed 1.47″, or 3 wires: GPIO4 (TX), GPIO5 (RX), GND | [Merged BIN](https://anubisdarkwatch.github.io/HexDeck/firmware/HexDeck-C5-Scanner-ESP32-C5-DevKitC-1-v2.12.0.bin) |

Flash the scanner with the same [installer](https://anubisdarkwatch.github.io/HexDeck/) (it is listed under *Radio add-ons*). Then wire it to the HEXDECK's link pins. TX and RX can go either way round: HEXDECK tries both until it hears the scanner, except on the 3.2″ CYD, where GPIO35 can only receive.

| HEXDECK | Link pins | Scanner power |
| --- | --- | --- |
| M5Stack Tab5 | None needed over Bluetooth: **Settings → C5 Link**. Or the USB-A port (T-Dongle-C5 plugs straight in), or Port A: G53 / G54 | 5 V on both, switched on by HEXDECK |
| CrowPanel Advanced 5″ | None needed over Bluetooth: **Settings → C5 Link**. Or the UART1-OUT connector: GPIO47 / GPIO48, with the UART / SPI switch on UART | 3.3 V on the connector, or the scanner's own USB |
| ESP32-8048S043C / S050C / S070C | P3 header: GPIO17 / GPIO18 | the board's 3.3 V or 5 V pin, or the scanner's own USB |
| ESP32-2432S028R · 2.8″ CYD | CN1 header: GPIO22 / GPIO27 | 3.3 V on CN1, or the scanner's own USB |
| ESP32-2432S032 · 3.2″ CYD | P3 header: GPIO22 = HEXDECK TX → scanner RX, GPIO35 = HEXDECK RX ← scanner TX | the scanner's own USB |
| M5Stack Core2 | Port A: G32 / G33 | 5 V on Port A when the Core2 runs on USB, else the scanner's own USB |
| M5Stack CoreS3 | Port A: G1 / G2 | 5 V on Port A, switched on by HEXDECK |
| Seeed 1.47″ Touch Display | None needed over Bluetooth: **Settings → C5 link**. Or header pins D11 / D12: GPIO38 / GPIO39 | 3.3 V on the header, or the scanner's own USB |
| LILYGO T-Display-P4 | no free port, so no Zigbee Scan, Deauth Alarm or 5 GHz | — |
| reTerminal Sticky | no free port, so no Zigbee Scan, GPS or 5 GHz | — |

Always connect GND. The scanner also prints its scans on its own USB serial port at 115200 baud, so it doubles as a dual-band sniffer for a laptop. Protocol, LEDs and the T-Dongle's screen are described in the [scanner guide](boards/c5-scanner/).

### ESP32-H2 radio module

The [H2 module firmware](boards/h2-module/) turns Elecrow's ESP32-H2 wireless module into a second radio for a HEXDECK. It adds **Zigbee Scan** and **Bluetooth 5 long range** for Drone ID. The H2 has no Wi-Fi, so Deauth Alarm, Fake AP and 5 GHz still need a C5 scanner. The CrowPanel takes both at once: the module in its slot, the scanner on UART1-OUT. On other boards the module can use the link pins in place of a scanner.

[Merged BIN](https://anubisdarkwatch.github.io/HexDeck/firmware/HexDeck-H2-Module-ESP32-H2-v2.12.0.bin), or pick **ESP32-H2 module** in the installer and connect the module's own USB-C port.

### HEXDECK in a browser

Two ways to use HEXDECK from a phone or computer.

- **Web UI on a CrowPanel or Tab5.** Settings, **Web UI**, **Turn on**. The browser shows the board's own screen and taps control it. If the board has joined a Wi-Fi network, the page is there; otherwise the board opens its own, and two QR codes on the screen join it and open the page. It is off until you turn it on, and off again after a restart. Each time it gets a new key that is part of the link. The page is plain HTTP, so anyone who knows the Wi-Fi password could listen in. It works on a real Tab5 and CrowPanel, smoother on the CrowPanel. The picture pauses while the board's own radio scans.
- **[Portable C5](boards/c5-portable/).** An ESP32-C5 on a power bank opens a Wi-Fi network, and the browser runs the whole HEXDECK. One C5 covers surveys and Bluetooth; paired C5 scanners add the rest.

| Portable board | Tried on hardware | Download |
| --- | --- | --- |
| LilyGO T-Dongle-C5, portable and scanner in one: **BOOT** during the start animation changes between them | Yes | [Merged BIN](https://anubisdarkwatch.github.io/HexDeck/firmware/HexDeck-Portable-T-Dongle-C5-v2.12.0.bin) |
| Waveshare ESP32-C5-Zero, Espressif ESP32-C5-DevKitC-1, similar 4 MB boards | On a C5-Zero | [Merged BIN](https://anubisdarkwatch.github.io/HexDeck/firmware/HexDeck-Portable-ESP32-C5-4MB-v2.12.0.bin) |
| Seeed XIAO ESP32C5 | No | [Merged BIN](https://anubisdarkwatch.github.io/HexDeck/firmware/HexDeck-Portable-XIAO-ESP32C5-v2.12.0.bin) |

They are in the installer under *Portable C5*.

### Updates over Wi-Fi

From 2.1, join Wi-Fi in **Network Tools**, then tap **Settings → Update → Check**. Nothing is contacted before that tap, unless you turn on **Auto-check**.

**Auto-check** (from 2.9, not on the CYDs) is off by default. Turn it on from the same screen while you are on a network:

- It looks for a new version about 20 seconds after the start and then once a day, only while a home page is open. It joins the network, reads `ota.txt` and leaves again. Opening a tool stops it at once.
- When there is a new version, the **Settings** tab turns into **Update**. Nothing is installed until you tap **Install**.
- It stores the name and password of that one network in the board's flash, unencrypted. Someone who has the board can read them over USB, so a guest network is the better choice. Turning it off removes the login, but traces can stay in the flash until it is erased.
- C5 scanners linked over Bluetooth drop out for the length of the check and link again after it.

How an update works:

- HEXDECK reads `ota.txt` from the installer site over HTTPS with the certificate checked, and offers a version only if it is newer.
- The new app goes to the spare app slot. HEXDECK switches to it after the size and SHA-256 match, so a broken download changes nothing.
- A new version is kept once it has run for 12 seconds. If it fails before that, a restart returns to the old one.
- Settings and microSD stay as they are.

| Board | Over Wi-Fi |
| --- | --- |
| Sunton S3 4.3″ / 5″ / 7″, Tab5, T-Display-P4 | Yes, after one USB install of 2.1 |
| CrowPanel Advanced 5″, reTerminal Sticky, Seeed 1.47″ | Yes, after the first USB install |
| M5Stack Core2, CoreS3 | Yes, after one USB install of 2.1, which also changes the flash layout |
| CYD 2.8″ / 3.2″ | No. 4 MB of flash has no room for a second copy of the app |
| C5 scanners | No, they join no network |

### GPS

The LILYGO T-Display-P4 uses its built-in GPS. The reTerminal Sticky has no port for one. Any other HEXDECK takes a 3.3 V serial GPS module (NMEA at 9600 or 115200 baud, such as a NEO-6M or L76K) on the link pins in the table above. To use a scanner and a GPS together, wire a 9600 baud GPS to the scanner: XIAO D4 / D5, or GPIO23 / GPIO24 on a v1.2 DevKitC-1. TX and RX can go either way round, except on the 3.2″ CYD, where the GPS's TX goes to GPIO35.

## What each tool does

Every board runs the same tools, grouped on four home pages with a settings tab. HEXDECK Lite draws them for 320 × 240 screens, and the pocket board shows them one at a time. HEXDECK only listens, apart from the network tools you use on a Wi-Fi network you joined. On its own radio it hears 2.4 GHz; a [C5 scanner](#dual-band-wi-fi-the-c5-scanner-add-on) adds 5 GHz and Zigbee. The [installer page](https://anubisdarkwatch.github.io/HexDeck/#tools) has the same descriptions with screenshots.

### Survey

#### Wi-Fi Survey
See every access point in range: 2.4 GHz, plus 5 GHz with a C5 scanner attached.
- Listens passively on each channel for 300 ms, without sending probe requests. Hidden networks are included.
- Lists access points strongest first, each with a signal meter, channel and signal in dBm. Page through long lists.
- Tap a network to see its name (SSID), BSSID (MAC address), maker, channel, signal and security type, such as WPA2 or open.
- From there, **WATCH** tracks it in Watch Mode and **Find signal** opens it in Signal Finder.
- **Join** takes the network's name to the password screen.
- The maker comes from the public IEEE address list built into the firmware. Private, randomised addresses have none.

#### BLE Explorer
See nearby Bluetooth Low Energy devices and what they broadcast.
- Runs a 6-second passive scan and lists advertisers strongest first: up to 96 on full-size boards, 64 on HEXDECK Lite.
- Each row shows the device name, whether its address is public or random, and signal strength.
- Tap a device to decode its advertisement: flags, service UUIDs and service data, manufacturer ID and data, TX power and appearance. The raw payload follows in hex.
- **WATCH** and **Find signal** work here too. Random addresses can rotate, so phones may drop out.

#### Channel Map
Find a quiet Wi-Fi channel.
- Charts how many access points use each 2.4 GHz channel (1–14).
- With a C5 scanner a second row charts 5 GHz, channels 36–165.
- With C5 scanner 2.7 the CrowPanel, Tab5 and Sunton boards also get **Spectrum**: a live curve and waterfall of how strong the air is at each frequency, whatever is transmitting. Switch between 2.4 and 5 GHz, or hold the picture. The first seconds teach it the noise level. Levels are in dB above the noise, not calibrated. It works on a CrowPanel with a T-Dongle-C5; the other combinations have not run on hardware.

#### Signal Finder
Walk toward one Wi-Fi access point or Bluetooth device.
- Pick a target in Wi-Fi Survey, BLE Explorer or Tracker Finder, then tap **Find signal**.
- A large gauge shows the signal as it changes, with a hint such as *Getting warmer* or *Right here*, a trace of the last readings and the best one so far.
- On the Tab5 and CoreS3 a **Sound** button turns on beeps that come faster and higher as you get closer, so you can walk without watching the screen. It is off at first and keeps your choice. New since 2.12 and not yet heard on a real board.
- Finding a 5 GHz network needs the C5 scanner.
- With three C5 scanners linked to a CrowPanel or Tab5, a map shows roughly where a Wi-Fi network is between them. [How to place them](boards/c5-scanner/#several-scanners).

![Signal Finder with three scanners in a triangle and a dot near the first, rendered from the firmware with sample data](docs/assets/tools/map.webp)

#### Zigbee Scan
Look at the smart-home radio band. Needs the C5 scanner or an ESP32-H2 module.
- Shows the energy on 802.15.4 channels 11–26, so you can spot a clear one for a Zigbee or Thread hub.
- Lists the Zigbee and Thread (Matter) networks it hears, with their channel, signal and how many devices spoke. It never joins or decrypts them.

### Detect

#### Drone ID
Show drones that broadcast Remote ID, the licence plate many countries now require.
- Listens for the open standard (ASTM F3411) over Bluetooth and Wi-Fi, and shows the serial number, height, speed and whether it is flying.
- A drone that reports an emergency turns red and moves to the top of the list.
- Warns about made-up drones, as **possible spoof** and in red: four or more equally strong ones, which looks like one transmitter, or one that arrives too strong for where it says it is. Real drones that take off together can look alike too.
- Tap the button to switch to the drone's position, the pilot's position, then the message the pilot set for the flight.
- With a GPS, the radar turns into a map: north up, each drone at its real direction and distance.
- Bluetooth 5 long range works on the Sunton S3 boards and CoreS3 by themselves. The CYDs, Core2 and Tab5 need a C5 scanner with version 2.3 or an ESP32-H2 module for it, the CrowPanel too, and the T-Display-P4 cannot hear it.
- Drones that do not broadcast Remote ID are not heard.

#### FPV Video
**Experimental:** not yet tested with a real transmitter.

Find analog 5.8 GHz video, as many FPV drones and wireless cameras send it. Needs a C5 scanner with version 2.8.
- Sweeps 5490 to 5895 MHz. An obelisk stands for each 20 MHz, as tall as the signal there, in dB above the quiet.
- A steady signal that moves over several MHz is listed as possible once it has stayed for three sweeps. Once its picture lines are found it turns red as analog video, NTSC or PAL, and boards with a speaker sound their alarm.
- Each entry shows the frequency, within a few MHz, and the FPV channels near it, such as R5, A4 and B5.
- It finds the transmitter, and does not show its picture.
- Digital video (DJI, Walksnail, HDZero) looks like Wi-Fi to it and is not found; [Drone ID](#drone-id) covers drones that broadcast their identity. Channels outside the range, such as R8, E6 to E8 and L1 to L3, are out of the C5's reach.

#### Tracker Finder
Find item trackers near you: AirTags and other Find My items, Tile, Galaxy SmartTag, Google Find Hub tags and Chipolo.
- The closer a tag sits to the middle of the radar, the stronger its signal.
- Marks a tag red when it has stayed near for 10 minutes. With a GPS, it also marks tags that moved more than 300 m with you.
- Tap a tag to walk toward it with Signal Finder.
- Tags change their address from time to time, so a missing alert is no proof that nothing is following you.

#### Camera Finder
Look for Flock-style licence plate cameras near the road, and for police body cameras.
- Listens for the maker's own address, the camera's network name, the way it searches for Wi-Fi, and the Bluetooth of its battery and of Raven sound sensors.
- Red entries read *Flock camera*, *Camera battery* or *Raven sensor*: the sign is specific to the maker, so it is likely one. *Maybe a camera* means a radio with the same parts, which many other devices also use, or a name that fits: `FlockCam`, `PigVision`, `FS-` and a number, `RWLS-`, or the brands Axon, WatchGuard and Genetec. Other things can have such names too. The looser names are new since 2.9.0, on the HEXDECK and on the C5 scanner.
- *Axon police gear* is likely something by Axon, formerly Taser: a body camera, but also a holster sensor, a Taser or a car system. *Maybe body camera* is a network named like an Axon body camera, or a radio of another police video maker (Utility, WatchGuard Video, Digital Ally, Digital Barriers, Zepcam, PRO-VISION or VIEVU). Axon's Bluetooth needs no add-on; the rest is on Wi-Fi and needs a C5 scanner with version 2.12 where a scanner does the listening. Not yet tried on real gear.
- Tap an entry to walk toward it with Signal Finder.
- The board's own radio covers 2.4 GHz Wi-Fi and Bluetooth, and a C5 scanner with version 2.3 adds 5 GHz. The Tab5 needs the scanner for the Wi-Fi part. The T-Display-P4 hears only the Bluetooth part.
- It only listens, and never connects to a camera. These cameras are mostly found in the US, sleep a lot and change over time, so an empty list does not mean there are none.
- The signs come from the open-source [flock-you](https://github.com/colonelpanichacks/flock-you) project and the researchers it credits, and the looser names from [Scout](https://github.com/kernelpanic0x11/scout); see [credits](docs/credits.txt).

#### Gadget Finder
Find smart glasses with a camera, Flipper Zeros and Pwnagotchis near you. Glasses and Flippers are heard over the board's own Bluetooth, with no add-on.
- Red entries are likely: *Flipper Zero* by its own ID, and *Smart glasses* by the number of Luxottica, who make Ray-Ban and Oakley Meta glasses.
- *Pwnagotchi*, also red, is a small gadget that collects Wi-Fi logins. It announces itself to others of its kind over Wi-Fi, from one address they all share, so several show up as one. The Tab5, CrowPanel and portable C5 need a C5 scanner with version 2.12 to hear it, and the T-Display-P4 cannot.
- *Maybe glasses* is a device with a number of Meta, Snap or Vuzix. It can just as well be a Quest headset.
- Tap an entry to walk toward it with Signal Finder.
- Glasses mostly advertise when they are switched on, paired or taken from their case, and a Flipper Zero only with its Bluetooth on. So an empty list does not mean there are none. Entries stay listed with the time they were last heard.
- Tested with made-up adverts, not yet with real glasses, a real Flipper Zero or a real Pwnagotchi.

#### Room Check
Walk through a room for two minutes, and get a list of what may watch, listen or follow.
- Lists cameras and voice recorders first, then smart speakers, trackers and smart glasses, then the *maybe* ones, each group with the strongest signal first. The number is the strongest the walk came across. Anything weaker than −85 dBm all the way reads *Weak: maybe next door*, goes to the end and raises no alarm.
- **Page** at the bottom turns to the rest of a longer list, here and in the other tools.
- On a board that leaves Wi-Fi to a C5 scanner, carry the scanner on the walk too, on a power bank: the Wi-Fi signals are measured where it is.
- Cameras are told by the maker of their radio, over Wi-Fi also while they only send to a network they joined. It knows about 30 makers, such as Hikvision, Dahua, EZVIZ, Reolink, Arlo, Ring, Blink, Axis, Verkada and GoPro. Makers who sell much else too, such as Tuya and Wyze, read *Maybe a camera*.
- Tap an entry to walk toward it with Signal Finder. Your list is kept for 15 minutes; **Start over** begins a new walk.
- Most cameras use Wi-Fi. Boards with an ESP32 or ESP32-S3, such as the Suntons, CYDs, CoreS3, Sticky and the pocket board, listen to 2.4 GHz by themselves, and a C5 scanner with version 2.12 adds 5 GHz. The Tab5, CrowPanel and portable C5 need that scanner for the Wi-Fi part. Without it, and always on the T-Display-P4, only Bluetooth is checked and the result says so.
- **An empty list is no proof that a room is clean.** A camera that is off, wired or only records to a card sends nothing, many cheap ones carry a radio of a maker who is not on the list, and signals come through walls from next door.
- A first walk on real hardware listed Blink, Amcrest, Ring and Arlo cameras. How near the numbers lead you is not measured yet.

### Defense

#### Security Check
Grades every network it hears from A to F.
- A is WPA3, B is WPA2, C has WPS or old WPA still switched on, D is WPA only, and F is WEP or open.
- Lists the weakest first, with the reason in a few words. Tap one for its details.
- Warns about a possible fake copy: two networks with the same name where one is open and the other wants a password.

#### Home Guard
Remember your own Wi-Fi and warn when something about it changes.
- Open your network in Wi-Fi Survey and tap **Set home**. HEXDECK saves the router's radios with their security and WPS settings. Radios of the same name with the same kind of protection are added too, so mesh and dual-band routers work.
- Warns when an unknown radio uses your network's name, when security gets weaker, or when WPS is switched on. A change has to show up in two scans in a row before it counts.
- Checks every 15 seconds while the screen is open, and after every Wi-Fi Survey. Tap a warning for its details, then **Trust it** if it was you.
- Points out devices that LAN Scan had not met on your network before.

#### Fake AP
Spot a radio that pretends to be many networks.
- An honest access point uses one address per network name. Attack tools of the “Pineapple” kind answer to every name nearby phones ask for.
- Any radio that uses three or more names within a minute turns red, with the number of names and the first two it used. Tap it to walk toward it with Signal Finder.
- Covers 2.4 GHz on the board's own radio and adds 5 GHz with a C5 scanner. The Tab5 needs the scanner, version 2.2 or later, for both bands. The T-Display-P4 cannot run this tool.
- It only listens, and never sends bait of its own. A fake that copies a single name does not show up here: Home Guard and Security Check look for those.

#### Crowd Alarm
Warns when one gadget pretends to be dozens of Bluetooth devices, as popup spam does.
- Spam tools take a new address for every few adverts, but send them all from one spot, so they arrive equally strong. On the radar they light one ring, while real devices are spread out.
- After 6 seconds of learning who is here it watches for new addresses. Many new ones at one strength within 10 seconds read *Possible popup spam*, then *Likely popup spam*, and boards with a speaker sound their alarm.
- Names what the new ones imitate: Apple popups, Android Fast Pair, Windows Swift Pair, Samsung popups or item trackers.
- Uses the board's own Bluetooth, with no add-on.
- Simulated homes, streets and busy stations do not set it off, but it has not met a real spam gadget yet. Weak signals, below −84 dBm, are not judged. It only listens, and cannot stop the spam.

#### Deauth Alarm
Warns when devices are being kicked off Wi-Fi.
- Listens for deauthentication and disassociation frames and draws them on a live trace.
- Names the network, the device told to leave, the channel, the signal and the reason code. Ten or more in ten seconds reads *Likely attack*.
- Covers 2.4 GHz on the board's own radio and adds 5 GHz with a C5 scanner. The Tab5 needs the scanner for both bands.
- Warns of two more attacks. *Login flood* is a burst of made-up WPA3 logins that keeps an access point busy. *Fake orders* are beacons in a network's name that send its devices to another channel or tell them to be silent.
- An access point that really changes channel, as some do by themselves, is listed without an alarm. An order counts as forged when the real access point carries on as if nothing happened, when it never counts down, or when the silence is longer than any real one.
- These two need a C5 scanner with the same version or newer for 5 GHz, and on the Tab5, CrowPanel and T-Display-P4 for 2.4 GHz too. They are tested with made-up frames, not yet with a real attack.
- It only listens. HEXDECK cannot send any of these frames.

#### Watch Mode
Keep an eye on one access point or Bluetooth device.
- Pick a target from Wi-Fi Survey or BLE Explorer with **WATCH**. HEXDECK then rescans on its own every 30 seconds by default (adjustable in Settings).
- Shows the last signal strength, seconds since last seen, total checks and consecutive misses. For Wi-Fi it also counts channel changes.
- Raises an **ALERT** after the target is missed in 3 checks in a row. Pause and resume at any time.

### Field

#### Network Tools
Join a Wi-Fi network you have access to and check it.
- **Join a network** by typing the SSID and password on the on-screen keyboard, or load them from `/HEXDECK/WIFI.TXT` on microSD (line 1 SSID, line 2 password).
- Once joined, **Local network** shows your IP address, subnet mask, gateway, DNS server, channel and signal.
- **Ping** times a ping to your router. **Services** lists web servers, printers (IPP) and AirPlay devices on the network, with their addresses and ports.

#### LAN Scan
List the devices on a network you joined.
- Asks each of the 254 addresses in your part of the network who is there (ARP), in about 8 seconds, then shows IP and MAC addresses.
- Marks the router, HEXDECK itself and devices using a private, randomised MAC.
- Shows who made each device. On the network you set as home in Home Guard, the first scan becomes the list of known devices and later ones mark newcomers **NEW**. Tap one to trust it.
- Opens no ports and sends nothing beyond those ARP questions.

#### Field Logger
Record survey rounds to microSD and see what changed.
- **Scan + save** runs a Wi-Fi survey and a BLE scan, then writes one CSV file per round to a new session folder, `/HEXDECK/<session>/R000001.CSV`.
- The first round is the baseline. Each later round marks every device *new* or *seen_again*, adds a *not_seen* row for each that disappeared, and shows the counts on screen.
- With a GPS fix, every row also carries latitude, longitude, altitude and satellite count.
- With a GPS fix, the session also gets `WIGLE.CSV`, one file that grows each round and can be uploaded to [wigle.net](https://wigle.net). HEXDECK never uploads it. Networks whose name ends in `_nomap` and Bluetooth addresses that keep changing are left out. The layout is tested, an upload is not yet.
- Each file is read back and checked before the round counts as saved. **Auto** repeats a round every 60 seconds by default (adjustable).

#### GPS
See your position and the satellites overhead.
- A sky map places each satellite where it is, brighter with a stronger signal. Beside it: position, altitude, speed, direction and UTC time.
- The LILYGO uses its built-in GPS. Other boards take a 3.3 V serial GPS on the link pins, or on a XIAO or DevKit C5 scanner.
- The position feeds Field Logger, Drone ID and Tracker Finder.

### Settings

#### Settings
Tune HEXDECK.
- **Logger**: wait between automatic logger rounds, 30 s, 1, 2 or 5 minutes.
- **Watch**: wait between Watch Mode checks, 10 s, 30 s, 1 or 2 minutes.
- **Motion**: turns the glyph rain and the moving screen effects on or off.
- **Demo**: fills every screen with made-up networks, devices and alerts, for filming or showing HEXDECK without giving away real names, addresses or places. Radios are ignored and nothing is saved. The home pages say so in red, and a restart ends it.
- **Web UI** (CrowPanel and Tab5): shows the screen in a [browser](#hexdeck-in-a-browser) and takes taps from it.
- **Update**: installs new versions over [Wi-Fi](#updates-over-wi-fi) and keeps your settings (not on the CYDs).
- **Touch**: tap anywhere to see where the screen registers it and check alignment.

Use only where you have permission. Log files can contain device identifiers. Keep them and any plaintext Wi-Fi profiles private.

## Other boards considered

- **Seeed SenseCAP Indicator D1** (ESP32-S3, 4″ 480 × 480): possible, but not ported yet. The ST7701S panel is set up over SPI through a PCA9535 I/O expander, and the microSD slot belongs to the RP2040 co-processor, so the Field Logger would need a bridge to it.
- **Seeed XIAO ESP32S3 + Round Display** (240 × 240 round): the radio works, but the tools need a rectangular layout. A round watch-style UI would be a separate design.
- **Seeed Wio Terminal**: Realtek RTL8720 radio with an ATSAMD51 host, not an ESP32, so none of the radio code carries over.
- **Seeed reTerminal E-series and SenseCAP Watcher**: e-paper or round screens with no touch list UI. Not a good fit.
- **M5Stack Core Basic/Gray/Fire** (ESP32, 320 × 240, buttons only): HEXDECK Lite would need button navigation instead of touch.
- **M5Stack Tough** (ESP32, 320 × 240, touch): close to the Core2, and a likely next Lite target.
- **Sunton ESP32-3248S035C** (3.5″ 480 × 320, GT911): a Lite candidate that needs its own board file.

## Development

Each board has its own build instructions, tests and checksum file. HEXDECK Lite (`boards/lite`) shares the scan, watch and logging code and redraws the interface for 320 × 240. Board folders stay self-contained for the Arduino IDE, so shared sources are copied; `python3 tools/check_shared.py` fails if the copies drift. [CI](.github/workflows/ci.yml) runs the host tests, checksum and installer checks, and compiles every firmware target.

The tool screens' list rows, signal meters, inspector panel, channel charts and WATCH action now use the same bevelled gold-and-ruby styling as the home menu. HEXDECK 1.4.0 (Sunton S3), Tab5 1.3.0 and Lite 1.1.0 added the C5 dual-band link (`DualBand.h`, shared by every board) and the 5 GHz channel map. The C5 scanner (`boards/c5-scanner`) is one sketch with three board builds. These compile and pass host tests, including a protocol parser test, but the link has not yet been run on hardware. 1.4.1, Tab5 1.3.1, Lite 1.1.1, LILYGO 1.3.2 and C5 scanner 1.0.1 retone the interface gold from bright yellow to the darker metallic gold of the menu icons; nothing else changes. 2.0.0 adds the eight new tools, the paged home screens and the animated instruments on every board, and the scanner's listening modes. 2.1.0 adds the animated opening (`Boot.h`) and Wi-Fi updates (`Ota.h`, `Updater.h`); `Version.h` holds the version, and `web/manifest.py` writes the list the boards read. 2.3.0 adds Home Guard, Fake AP, maker names and Demo mode: `Ward.h` holds the rules, `Demo.h` the made-up data, and `tools/makers.py` packs the IEEE list into `Makers.h`. The [web installer](web/) runs entirely in the browser. The [published site files](docs/) include local fonts, previews, the Espressif loader and SHA-256 firmware manifest. The separate `gh-pages` branch serves these files at the root.

![Tab5 startup and menu](docs/preview.gif)
