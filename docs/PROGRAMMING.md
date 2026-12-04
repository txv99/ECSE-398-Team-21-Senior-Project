# Programming the two ESP32s

The device has two ESP32s, each with its own firmware:

| Board | Firmware | Folder | Tool |
| --- | --- | --- | --- |
| ESP32 DevKit on the FuncGenPCB | `FuncGenControl`: drives the DDS, pot, offset DAC and relay | `funcgen-pcb-firmware/FuncGenControl/` | Arduino IDE 2 (ESP32 core 4.0.0) |
| E32R35T 3.5" touchscreen | Touchscreen and Wi-Fi control panel | `src/` (with `platformio.ini` in the repo root) | VS Code + PlatformIO |

They use different tools because the touchscreen's display library (TFT_eSPI 2.5.43) only builds on the older ESP32 core 2.0.17, which PlatformIO pins ([F2](OPEN-ITEMS.md#firmware)).

> **Don't mix them up.** Flashing a FuncGenPCB sketch onto the touchscreen leaves its screen blank. `funcgen-pcb-firmware/FuncGenRemote` is only a test sketch for a spare, plain ESP32. Never flash it onto either board in the finished device. If a screen goes blank after a flash, re-flash `src/` with PlatformIO (section 2).

## Before you start

- **USB cable:** it must carry data. Many cables are power only.
- **Driver:** if no serial port appears, install the driver for the USB chip next to the board's USB connector: **CP2102** (Silicon Labs CP210x driver) or **CH340** (WCH CH34x driver).
- **Which port is which:** plug in one board at a time. On macOS the port looks like `/dev/cu.usbserial-XXXX`, and on Windows `COMn`. List them with `pio device list` or `arduino-cli board list`. The number changes if you use a different USB socket.

## 1. The FuncGenPCB ESP32

Detailed steps and troubleshooting are in [NEXT-STEPS.md](../funcgen-pcb-firmware/NEXT-STEPS.md) (steps 0 and 2).

1. Install **Arduino IDE 2**.
2. **Arduino IDE → Settings → Additional boards manager URLs**: add
   `https://espressif.github.io/arduino-esp32/package_esp32_index.json`
3. **Boards Manager**: install **esp32 by Espressif Systems**. Version **4.0.0** is the one tested.
4. **Power:** with the DevKit in J4/J5, power the FuncGenPCB first (bench 12 V on J3 pin 2, J3 open), then plug in the DevKit's USB. **J17 must be open** while the DevKit's USB is connected ([H8](OPEN-ITEMS.md#hardware-circuit-and-bring-up)).
5. Open `funcgen-pcb-firmware/FuncGenControl/FuncGenControl.ino`.
6. **Tools → Board → esp32 → ESP32 Dev Module**. Not ESP32-S3: that board setting gives "This chip is ESP32, not ESP32-S3".
7. **Tools → Port**: the DevKit's port.
8. **Upload.** If it hangs at `Connecting....`, hold the DevKit's **BOOT** button until the upload starts.
9. **Serial Monitor** at **115200 baud**, line ending **Newline**. Press **EN/RST**: a menu and status block print. Type `s` for status.

From a terminal instead (the Arduino IDE includes `arduino-cli`. On macOS it's at `/Applications/Arduino IDE.app/Contents/Resources/app/lib/backend/resources/arduino-cli`):

```sh
arduino-cli compile --upload --fqbn esp32:esp32:esp32 -p /dev/cu.usbserial-XXXX funcgen-pcb-firmware/FuncGenControl
```

**What it does at boot:** 1 kHz sine, pot at code 128, offset DAC at 0 V, relay off. It accepts commands from its USB serial port and from the touchscreen over UART2 (GPIO16 RX, GPIO17 TX). The commands are in [LINK-PROTOCOL.md](../funcgen-pcb-firmware/LINK-PROTOCOL.md). The pins are in [PCB-DESIGN.md](PCB-DESIGN.md#esp32-pin-map).

## 2. The touchscreen (E32R35T)

Detailed steps are in [RUNNING.md](../RUNNING.md). The firmware's design is in [TOUCHSCREEN-FIRMWARE.md](../TOUCHSCREEN-FIRMWARE.md).

1. Install **VS Code** and the **PlatformIO IDE** extension.
2. **File → Open Folder** and choose the repo root (the folder with `platformio.ini`). PlatformIO downloads the pinned toolchain (`espressif32@6.4.0`) the first time.
3. Plug in the touchscreen's USB-C.
4. Upload: PlatformIO sidebar → **esp32dev → Upload**, or from a terminal in the repo root:

   ```sh
   pio run -t upload
   ```

   If more than one ESP32 is plugged in, add `--upload-port /dev/cu.usbserial-XXXX`. If the upload can't connect, hold the board's **BOOT** button as it starts.
5. **First boot:** the screen asks you to tap four corner arrows (touch calibration). The result is saved, along with the mode and theme, so later flashes keep it.
6. Check the serial log (`pio device monitor`, 115200 baud). It should end with `[LINK] UART2 to FuncGenPCB: TX=GPIO23 RX=GPIO32` and `[MAIN] Ready.`

**After flashing:**

- **Recalibrate touch:** hold **BOOT** for 2 seconds while the firmware is running.
- **Mode:** **Settings → Controls**. Choose **FuncGenPCB** to control the board, or **Local + mirror** to use the touchscreen's own DAC on GPIO25 as well ([FUNCGEN-LINK.md](../FUNCGEN-LINK.md#the-two-control-modes)).
- **Web page:** join Wi-Fi **`FuncGen`** (password `12345678`) and open **http://192.168.4.1**. It works only after touch calibration is done.

## 3. Check the two boards talk

With the UART link wired ([ASSEMBLY.md §7](ASSEMBLY.md#7-final-assembly)) and both boards running:

1. Put the touchscreen in **FuncGenPCB** mode.
2. Change the frequency on the touchscreen. The FuncGenPCB's serial monitor shows `RX: f ...` and `TX: ST,...`.
3. On a scope at TP13, the frequency follows the screen.

If nothing arrives: check TX→RX crossing (touchscreen GPIO23 → DevKit GPIO16, DevKit GPIO17 → touchscreen GPIO32), the shared GND, and that both use 115200 baud. The touchscreen's serial log prints every `[LINK] ->` command it sends.
