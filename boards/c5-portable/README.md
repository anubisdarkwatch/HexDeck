# HEXDECK 2.11.0 · portable C5

An ESP32-C5 board on a power bank becomes a pocket HEXDECK that needs no big screen. It opens a Wi-Fi network, and the phone, tablet or laptop that joins it shows the full HEXDECK in the browser. Nothing is installed on the phone and no internet is needed.

It works on a Waveshare ESP32-C5-Zero and a LilyGO T-Dongle-C5; the XIAO build has not run on hardware. Flash it with the [installer](https://anubisdarkwatch.github.io/HexDeck/), under *Portable C5*. It updates over USB.

The browser runs the same `main.cpp` as the other boards, compiled to WebAssembly. The C5 only does the radio work and passes on what it hears.

## Boards

| Board | Build | Flash |
|---|---|---|
| Waveshare ESP32-C5-Zero, Espressif ESP32-C5-DevKitC-1, similar 4 MB boards | `./build.sh devkit` | 4 MB |
| Seeed Studio XIAO ESP32C5 | `./build.sh xiao` | 8 MB |
| LilyGO T-Dongle-C5, uses its screen | `./build.sh tdongle` | 16 MB |

## First start

1. Power the board. Its light blinks red. (The T-Dongle does not use its light, its screen shows the state. The light may flash in random colours, which means nothing.)
2. Join the Wi-Fi network `HEXDECK-xxxx` (`HEXDONGLE-xxxx` on a T-Dongle). The first password is `hexdeck-setup`. If the phone says that there is no internet, stay connected.
3. Open `http://192.168.4.1` in the browser. Type the `http://`, or some browsers look for a secure page that is not there.
4. Choose your own password. The board restarts with it. Join again and reload the page. The light is gold while a browser is connected.
5. Let the screen of the phone stay on for a while (display settings). A phone that sleeps stops the page, and some phones then leave a network that has no internet. The page connects again by itself once the phone is awake and on the network.

The first password is the same on every board, so do this at home, not in a crowd. HEXDECK does not open until you have your own.

Hold **BOOT** for 5 seconds to go back to the first password. That also forgets paired scanners.

## The T-Dongle's screen

Any USB-A power bank or charger powers the dongle. Its screen first shows a code that joins the phone to the Wi-Fi network, then one that opens the page. After that it follows the phone: channel bars and the strongest networks for a survey, a radar for the alarms, the strength of the followed signal, the spectrum, video and Zigbee. The red squares are linked scanners.

**BOOT**, pressed briefly:

- on a code: another brightness, if the camera cannot read it.
- while it waits for a phone: shows the login code with your own password for 20 seconds. Whoever sees it can join.
- on a finished survey: bars or the list of the strongest.

A T-Dongle has room for this firmware and the scanner's, and the installer's image holds both (`dongle_both.py`). The portable starts first. Press BOOT during the start animation, while the screen says so, to change to the other one; it stays that way until you change back. The password and the links are kept, also when a new image of this kind is flashed. Flashing the scanner-only image, or the image of another board, clears them.

The bottom line of the codes also tells how joining goes: `P` phones that looked around, `J` joined, `X` failed the password check (`C`, times a page connected, once one has), then `R` how the chip started, `W` why the last phone left, and the least free memory. After a dropped connection it also shows below PHONE CONNECTED.

Holding it shows how long until everything is forgotten.

## One C5 or several

One C5 has one radio, which carries the page and does the listening in turns.

| | One C5 | With paired C5 scanners |
|---|---|---|
| Wi-Fi Survey, Channel Map, Home Guard, 2.4 + 5 GHz | Yes, with short stalls | Yes |
| BLE Explorer, Tracker Finder, Bluetooth drones, Crowd Alarm | Yes, listens a third of the time | Yes |
| Signal Finder | Yes, slower | Yes, with a map from three scanners |
| Deauth Alarm, Fake AP, Zigbee, Spectrum, FPV Video, Wi-Fi drones and cameras, GPS | No | Yes |

Scanners are ordinary boards with the [HEXDECK C5 scanner](../c5-scanner/) firmware 2.7 or later, up to three. Power them nearby and pair them in **Settings, C5 Link**, as on a CrowPanel or Tab5.

Network Tools and LAN Scan stay off, because the C5 runs its own network and joins no other. Field Logger saves each round as a file from the browser. Settings are kept in the browser, the password and the pairing in the C5.

## Who can get in

- The network uses WPA2 with your password. The page itself is plain HTTP, so whoever knows the password could also listen in.
- One browser is in charge at a time. A new one takes over, and the old one says so.
- Requests from other websites that are open on the phone are refused. The page first asks for a one-time ticket, and the C5 answers no connection without it.

## How it is built

| Path | What it is |
|---|---|
| `app/` | The browser app: stand-ins for the hardware around the Sunton S3 `main.cpp`. `app/build.sh` needs [Emscripten](https://emscripten.org/) and writes `firmware/HexPortable/App.h`, which is kept in Git. |
| `firmware/HexPortable/` | The C5's side: the network, the web server, surveys, Bluetooth, and the links to scanners. |
| `tests/` | `run.sh` checks the frames between both sides and runs the app in Chromium against `fake.js`. It also draws the T-Dongle's screen. |

After a change to the shared sources, run `app/build.sh`, or the browser keeps the older app. To look at the app without a C5: `app/build.sh /tmp/app && node tests/fake.js /tmp/app`, then open `http://localhost:8130/`.

`App.h` contains runtime code from Emscripten (MIT licence).
