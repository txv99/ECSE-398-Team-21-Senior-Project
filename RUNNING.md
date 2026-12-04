# Running the touchscreen controller (E32R35T, `src/`)

Step-by-step instructions for building and flashing this firmware on the 3.5" ESP32-32E
touch display board (E32R35T) using VS Code + the PlatformIO extension. For architecture/
behavior details, see [TOUCHSCREEN-FIRMWARE.md](TOUCHSCREEN-FIRMWARE.md); this file is just "how do I get it running."

To control the FuncGenPCB, wire three jumpers to its ESP32: GPIO23 (P3 pin 1) to its GPIO16, GPIO32
(P4 pin 2) to its GPIO17, and GND (P4 pin 4) to its GND. See [FUNCGEN-LINK.md](FUNCGEN-LINK.md).
Otherwise only USB power is needed. Everything is set on the touchscreen or the Wi-Fi page.

## 1. Prerequisites

- **VS Code** with the **PlatformIO IDE** extension installed (Extensions panel → search
  "PlatformIO IDE" → Install). PlatformIO will download the ESP32 toolchain itself the
  first time you build — no separate Arduino IDE or ESP-IDF install needed.
- A USB cable that can carry data (not charge-only) connecting the board to your
  computer.
- The CP2102/CH340 USB-serial driver for your OS if your board isn't already recognized
  (check Device Manager on Windows, or `ls /dev/tty.*` / `ls /dev/cu.*` on macOS).

## 2. Set the power-on defaults (optional)

Open [src/main.cpp](src/main.cpp) and edit the constants near the top before building:

```cpp
static const float    FREQUENCY_HZ = 1000.0f;      // 1.0 .. 20000.0 Hz
static const Waveform WAVEFORM     = Waveform::SINE; // SINE, TRIANGLE, or SQUARE
static const uint8_t  GAIN         = 255;           // 0 (flat) .. 255 (full-scale)
static const uint8_t  OFFSET       = 128;           // 0 .. 255; 128 = centered
static const bool     ENABLED      = true;
```

These apply at every boot; change them live on the touchscreen.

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
   ESP32 boards need this to enter the bootloader), or explicitly set the port in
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

On the first boot the screen asks you to press the four corner arrows (touch calibration)
before `Ready.` appears. Hold BOOT for 2 s while running to redo it.

## 6. Control it from a laptop or phone

The firmware starts its own Wi-Fi access point:

- **SSID:** `FuncGen`
- **Password:** `12345678`

Connect a phone/laptop to it and browse to `192.168.4.1` (also printed to serial at boot)
to view and change the settings. The page and the touchscreen stay in sync. It isn't a scope
trace of the analog signal. Finish touch calibration first; the page doesn't respond until then.

## 7. Seeing the actual analog output

To see the real signal (not just the on-screen preview), probe **GPIO25** (IIC_SCL on the
4-pin I2C header) with a scope or multimeter relative to GND. No external wiring is otherwise needed; the signal comes straight off the ESP32's
internal DAC.

## 8. Using the Arduino IDE instead of PlatformIO

1. **Boards Manager** → "esp32 by Espressif Systems" → install version **2.0.17** (not 3.x).
2. **Library Manager** → install **TFT_eSPI 2.5.43**. Don't edit its `User_Setup.h`; the
   display pins come from `src/build_opt.h`.
3. Open `src/src.ino`, select board **ESP32 Dev Module** and your serial port, and upload.

If you change display settings, update both `src/build_opt.h` (Arduino IDE) and
`platformio.ini` (PlatformIO). If a change to `build_opt.h` seems ignored, restart the IDE to
force a full rebuild.
