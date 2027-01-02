# HEXDECK 2.12.0 · LILYGO T-Display-P4 AMOLED

**2.12.0** adds [Room Check](../../README.md#room-check), [Gadget Finder](../../README.md#gadget-finder), body cameras in [Camera Finder](../../README.md#camera-finder), a [WiGLE](../../README.md#field-logger) file and two more warnings in [Deauth Alarm](../../README.md#deauth-alarm). Long lists now have a **Page** control. On this board these hear only Bluetooth. None of it has run on this board yet.

**2.10.0** adds more camera names in [Camera Finder](../../README.md#camera-finder), shown as *Maybe a camera*, and a clearer [Drone ID](../../README.md#drone-id) when an emergency looks spoofed.

**2.9.0** adds [Crowd Alarm and possible-spoof marks in Drone ID](../../README.md#crowd-alarm), a fourth home page and [Auto-check](../../README.md#updates-over-wi-fi) for updates.

**2.8.0** adds [FPV Video](../../README.md#fpv-video), which finds analog 5.8 GHz video with a [C5 scanner](../c5-scanner/). Experimental: it has not met a real transmitter yet.

**2.7.0** explains a failed Wi-Fi join: name not found, 5 GHz only, password not accepted, security type or no address. A network in Wi-Fi Survey has a **Join** button, and the typed password can be shown.

2.4.0 changed nothing on this board. It kept the version in step with the others.

2.3.0 added [Camera Finder](../../README.md#camera-finder) and improved [Drone ID](../../README.md#drone-id): emergencies show in red and the pilot's message can be read. On this board Camera Finder hears only the Bluetooth part of a camera, and long-range drones are not heard. None of this has run on hardware yet.

2.2.0 added [Home Guard](../../README.md#home-guard) and [Fake AP](../../README.md#fake-ap), showed who made each access point and network device, and brought a Demo mode (**Settings → Demo**) that fills the screens with made-up data for filming. Fake AP needs raw Wi-Fi frames, which this board cannot get, so it only explains what is missing. None of this has run on hardware yet.

**2.1.1** makes the opening much smoother. The artwork is prepared once in the panel's own pixels, and each frame draws only the parts that light up. The glyph rain now starts with the home screen. On the serial port the board reports how many frames it managed.

**2.1.0** animates the opening: the mast is drawn, the dish sends its signal and the logo lights up as it passes. Tap to skip it, or turn it off with **Settings → Motion**. **Settings → Update** installs later versions [over Wi-Fi](../../README.md#updates-over-wi-fi). Updates have not run on hardware yet.

**2.0.0** adds eight tools (Signal Finder, Drone ID, Zigbee Scan, Security Check, Tracker Finder, Deauth Alarm, LAN Scan and GPS), groups everything on three home pages with new artwork, and gives every screen a moving instrument or ambient effect (**Settings → Motion** turns it off). Logger files gain four GPS columns. The [main README](../../README.md#what-each-tool-does) describes each tool. The new tools have only been tested on a computer with made-up data, not on hardware.

This board uses its built-in L76K GPS (UART pins 22 and 23, woken through the XL9535). It has no free port for a C5 scanner, and its C6 co-processor cannot pass raw Wi-Fi frames, so Deauth Alarm and Zigbee Scan only explain what they need, and Drone ID listens over Bluetooth.

1.3.2 retones the interface gold from bright yellow to the metallic gold of the menu icons, and adds the shared 5 GHz channel-map code (the T-Display-P4 has no C5 scanner link yet). Nothing else changes.

1.3.1 restyled the tool screens to match the home menu: bevelled list rows, red-to-gold signal meters, a gilded inspector panel, gradient channel bars and a bevelled WATCH action. Behaviour is unchanged from 1.3.0.

First test build for the V1 board with the 4.1-inch RM69A10 AMOLED, GT9895 touch controller and rear camera. The camera and LoRa are outside the scope of this port. The 4.05-inch HI8561 TFT needs a different driver.

![Startup preview](../../docs/assets/lily-splash.png)

## Install

1. Back up any firmware or internal settings you want to keep. Close other serial programs.
2. In desktop Chrome or Edge, [open the flasher](https://anubisdarkwatch.github.io/HexDeck/). Select **LILYGO T-Display-P4**. Plug the P4 USB data port into your computer.
3. Choose **Connect device**, select the port and check the proposed model and revision. Choose **Install firmware**. Leave the cable connected until verification finishes.
4. Press RESET if the screen stays in download mode. If the computer cannot connect, hold BOOT, tap RESET, then release BOOT and retry.

For manual installation, run `py -m esptool --chip esp32p4 --port COM7 chip-id` with your port. Select one [merged image](../../docs/firmware/) using the silicon revision. Use the preV3 build for 0.01–1.99 and the v3.01-plus build for 3.01–3.99. These bounds come from the two compiled SDK configurations. Stop for any other revision. Use address **0x0** with full-chip erase off. This overwrites the settings area even with full-chip erase off.

## First boot checklist

Both targets compiled and passed image validation. The rendered previews and simulated input tests run on a computer. Physical hardware testing is pending.

- Check the splash, then open **Settings → Touch test**. Try each corner and the middle. Touch test coordinates refer to the 1280 × 720 drawing canvas.
- Test Wi-Fi Survey and BLE Explorer separately. The P4 speaks ESP-Hosted over SDIO to the onboard C6. Both Wi-Fi and Bluetooth HCI support must be present in the C6 firmware. If the UI opens but both scans fail, record the serial output at 115200 and check which C6 image is installed. The P4 binary cannot be used on the C6.
- Insert a FAT32 card and use **Field Logger → Scan + save**. Wait for verification before removing it. Sessions start in `/HEXDECK`. An unset or invalid PCF8563 clock leaves the time column blank.
- The optional `/HEXDECK/WIFI.TXT` profile stores the network name and password in plain text on consecutive lines. The older `/HEXINK/WIFI.TXT` path is a fallback.

## Rebuild

Use Arduino CLI on Linux with the Espressif package index and Arduino-ESP32 **3.3.13**. The core version is pinned because its ESP-Hosted GPIO callback interface is used for the expander. No M5Stack libraries are required.

~~~sh
url=https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli core update-index --additional-urls "$url"
arduino-cli core install esp32:esp32@3.3.13 --additional-urls "$url"
bash tests/run.sh
bash build.sh
sha256sum -c SHA256SUMS.txt
~~~

The build script selects 16 MB flash, PSRAM and hardware USB CDC. The sketch's `partitions.csv` sets app0 at 0x10000. Packaging checks the bootloader, partitions, OTA selector, application and checksums, then removes trailing erased padding. Use `ARDUINO_DIRECTORIES_DATA` if your Arduino data directory differs from `~/.arduino15`. Run `python3 web/manifest.py` at the repository root after rebuilding.

## Board notes

- The display buffer rotates the drawing canvas into 568 × 1232 portrait scan order. Touch follows the inverse transform after decoding the GT9895 runtime report descriptor.
- XL9535 at 0x20 controls reset and power. C6 reset is routed to P14 via ESP-Hosted callbacks. The nominal GPIO54 token is reserved by the core. Do not attach an expansion device using it.
- SD uses SPI on pins 43/39/44/42 for clock, MISO, MOSI and CS. C6 uses SDIO clock 18, command 19 and data 14–17.
- The shared artwork and font notices are [here](../tab5/notices/).

Hardware references include [the board guide](https://github.com/Xinyuan-LilyGO/T-Display-P4), [LILYGO pin definitions](https://github.com/Xinyuan-LilyGO/lilygo_device_driver/tree/main/src/device/t_display_p4) and [the controller register references](https://github.com/Llgok/cpp_bus_driver/tree/ff99314e37f125fe9f18b41340639f000c2f1e83/src/chip). 
