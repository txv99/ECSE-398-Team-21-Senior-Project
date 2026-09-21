# Running the Function Generator on the ESP32 (WROOM-32)

Step-by-step instructions for building and flashing this firmware on a real ESP32
DevKitC (WROOM-32) board using VS Code + the PlatformIO extension. For architecture/
behavior details, see [readme.md](readme.md); this file is just "how do I get it running."

No wiring is required beyond USB power — the generator has no physical controls. Frequency,
waveform, gain, and offset are variables set directly in [src/main.cpp](src/main.cpp).

## 1. Prerequisites

- **VS Code** with the **PlatformIO IDE** extension installed (Extensions panel → search
  "PlatformIO IDE" → Install). PlatformIO will download the ESP32 toolchain itself the
  first time you build — no separate Arduino IDE or ESP-IDF install needed.
- A USB cable that can carry data (not charge-only) connecting the ESP32 DevKitC to your
  computer.
- The CP2102/CH340 USB-serial driver for your OS if your board isn't already recognized
  (check Device Manager on Windows, or `ls /dev/tty.*` / `ls /dev/cu.*` on macOS).

## 2. Set the generator's parameters

Open [src/main.cpp](src/main.cpp) and edit the constants near the top before building:

```cpp
static const float    FREQUENCY_HZ = 1000.0f;      // 1.0 .. 20000.0 Hz
static const Waveform WAVEFORM     = Waveform::SINE; // SINE, TRIANGLE, or SQUARE
static const uint8_t  GAIN         = 255;           // 0 (flat) .. 255 (full-scale)
static const uint8_t  OFFSET       = 128;           // 0 .. 255; 128 = centered
static const bool     ENABLED      = true;
```

There's no runtime control surface (no pots, buttons, or web-based control) — changing
these requires editing this file and reflashing.

## 3. Open and build the project

1. `File → Open Folder...` and select this repository's root (the folder containing
   `platformio.ini`). PlatformIO auto-detects the project from that file.
2. Wait for the PlatformIO sidebar (alien-head icon) to finish indexing — first open can
   take a minute or two while it fetches the pinned `espressif32@6.4.0` toolchain.
3. Build: PlatformIO sidebar → **esp32dev → General → Build**, or the checkmark icon in
   the bottom status bar, or from a terminal:
   ```bash
   pio run
   ```

## 4. Flash it

1. Plug in the board and let it enumerate.
2. PlatformIO sidebar → **esp32dev → General → Upload**, or the right-arrow icon in the
   status bar, or:
   ```bash
   pio run -t upload
   ```
3. If upload fails to connect: hold the board's **BOOT** button while upload starts (most
   DevKitC clones need this to enter the bootloader), or explicitly set the port in
   `platformio.ini` (`upload_port = /dev/cu.usbserial-XXXX` or `COM5`, etc.) if
   auto-detection picks the wrong device.

## 5. Watch it run

Open the serial monitor (115200 baud, matching `monitor_speed` in `platformio.ini`):

```bash
pio device monitor
```

or the plug icon in the PlatformIO status bar. On boot you should see:

```
[MAIN] Function Generator booting...
[DAC] I2S built-in DAC live on GPIO25/GPIO26 @ 256000 Hz sample rate
[DAC] freq=1000.00 Hz  phaseInc=...
[DAC] waveform=SINE
[DAC] gain=255
[DAC] offset=128
[WIFI] AP up  SSID=FuncGen  IP=192.168.4.1
[MAIN] Ready.
```

## 6. View it on the internet

The firmware starts its own Wi-Fi access point:

- **SSID:** `FuncGen`
- **Password:** `12345678`

Connect a phone/laptop to it and browse to `192.168.4.1` (also printed to serial at boot)
for a live status page showing the current frequency/waveform/gain/offset and a schematic
preview of the waveform shape. This page mirrors whatever was set in `main.cpp` — it's not
a real-time scope trace of the analog signal.

## 7. Seeing the actual analog output

To see the real signal (not just the web page's schematic preview), probe **GPIO25** or
**GPIO26** with a scope or multimeter (relative to GND) — both pins always carry the same
signal. No external wiring is otherwise needed; the signal comes straight off the ESP32's
internal DAC.
