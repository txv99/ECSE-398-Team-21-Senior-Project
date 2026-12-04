# Touchscreen controller firmware (`src/`)

Firmware for a bench function generator built on a 3.5" 480x320 ESP32-32E resistive-touch
display board (LCDWIKI E32R35T: ST7796 + XPT2046). The ESP32's built-in DAC is a software-DDS
waveform source, and the waveform is shown and configured on the touchscreen or a Wi-Fi page.

**FuncGenPCB control:** this board also drives the FuncGenPCB (AD9833 DDS board) over a UART
link. In FuncGenPCB mode the touchscreen and web page set the PCB's frequency, shape, amplitude,
offset, relay and output, and this board's own DAC is off. Switch between FuncGenPCB mode and
local + mirror mode, and between light and dark themes, under **Settings** on the touchscreen.
The web page has its own light/dark button. See [FUNCGEN-LINK.md](FUNCGEN-LINK.md) for wiring and modes.

**Status: firmware-first bring-up.** The code below reflects what is implemented and
compiles today. It has *not* yet been validated against real analog output circuitry — see
[Known Limitations](#known-limitations--unverified-assumptions).

## Table of Contents

- [Hardware Overview](#hardware-overview)
- [Pinout](#pinout)
- [Firmware Architecture](#firmware-architecture)
- [Current Behavior](#current-behavior)
- [Web Dashboard](#web-dashboard)
- [Build & Flash](#build--flash)
- [Known Limitations / Unverified Assumptions](#known-limitations--unverified-assumptions)

## Hardware Overview

| Component            | Part       | Role                                            |
|-----------------------|------------|--------------------------------------------------|
| Display / touch       | ST7796 + XPT2046, 480x320 | Waveform view and all controls |
| MCU                   | ESP32-32E (WROOM-32E) | Runs firmware, hosts the internal DAC + Wi-Fi AP |
| Waveform generator    | ESP32 built-in DAC (GPIO25/26) | Software DDS (phase accumulator + lookup table) streamed via I2S, generates sine / triangle / square at 1 Hz–20 kHz, gain/offset applied digitally |
| Connectivity           | ESP32 Wi-Fi (SoftAP)      | Serves a read-only status web page |

The only wiring is USB and a probe on **GPIO25**, the IIC_SCL pin of the board's 4-pin I2C
header (don't connect an I2C device there). GPIO26 goes to the on-board speaker amp, which the
firmware holds in shutdown, and is not on a header.

## Pinout

Defined centrally in `src/config.h`:

| Signal            | GPIO | Notes                                    |
|--------------------|------|-------------------------------------------|
| DAC output (1)     | 25   | Fixed by silicon — ESP32 DAC_CHANNEL_1; always mirrors DAC output (2) |
| DAC output (2)     | 26   | Fixed by silicon — ESP32 DAC_CHANNEL_2; always mirrors DAC output (1) |
| LCD + touch SPI     | 14 SCK, 13 MOSI, 12 MISO | Shared bus; set in `platformio.ini` |
| LCD CS / DC / backlight | 15 / 2 / 27 | Reset is tied to EN |
| Touch CS           | 33   | XPT2046 |
| Audio amp enable   | 4    | Held HIGH = amp off |
| BOOT button        | 0    | Hold 2 s while running to recalibrate touch |
| FuncGenPCB link TX | 23   | SPI header P3 pin 1 → FuncGenPCB GPIO16 (see FUNCGEN-LINK.md) |
| FuncGenPCB link RX | 32   | I2C header P4 pin 2 ← FuncGenPCB GPIO17; GND on P4 pin 4 |

## Firmware Architecture

```
src/
  config.h            DAC/Wi-Fi constants — single source of truth for hardware config
  main.cpp             Power-on settings; starts DacWave + WebUI + TouchUI
  touchui.{h,cpp}      Touchscreen waveform view and controls (TFT_eSPI)
  waveform.{h,cpp}     The Waveform enum + waveformName(), shared by DacWave and WebUI
  dacwave.{h,cpp}      Software-DDS driver: phase accumulator + lookup tables, streamed to
                       the ESP32's built-in DAC (GPIO25/26) via I2S/DMA; gain/offset applied
                       digitally per sample
  webui.{h,cpp}        SoftAP + HTTP server serving the control/waveform-preview page
  funcgenlink.{h,cpp}  UART link that makes the FuncGenPCB follow these settings
  appmode.{h,cpp}      Control mode + touchscreen theme, saved in NVS
```

`TouchUI` and `WebUI` both drive `DacWave` directly; `main.cpp` redraws the screen after a web change. The
on-screen trace is computed from `DacWave::sampleAt()`, the same math the DAC task uses, so it
includes clipping and sample steps. It is not a measurement of the pin.

## Current Behavior

### Boot sequence (`setup()`)

1. Serial console starts at 115200 baud.
2. `DacWave::begin()` builds the sine/triangle/square and 8 arbitrary demo lookup tables
   (see [FUNCGEN-LINK.md](FUNCGEN-LINK.md#arbitrary-demo-waveforms)), brings up the I2S
   peripheral in built-in-DAC mode, and starts a background FreeRTOS task that streams
   samples to GPIO25/26 continuously from then on.
3. `main.cpp`'s hardcoded `FREQUENCY_HZ`/`WAVEFORM`/`GAIN`/`OFFSET`/`ENABLED` variables are
   pushed to the `DacWave` instance.
4. `WebUI::begin()` starts a Wi-Fi SoftAP (SSID `FuncGen`) and an HTTP server on port 80,
   reporting that same state.
5. `TouchUI::begin()` starts the display; the first boot runs a four-corner touch
   calibration, which is saved to NVS.

### Main loop

`loop()` polls the touchscreen and services HTTP requests; the DAC output runs from its own
background task. On screen: pick the shape (or an arbitrary demo shape under **Arb**), toggle
output, drag a slider, tap or hold `-`/`+` for fine steps, or tap a value to type it. Amplitude and DC level are nominal (3.3 V scale).

## Web Dashboard

On boot the ESP32 creates its own Wi-Fi access point:

- **SSID:** `FuncGen`
- **Password:** `12345678` (hardcoded in `config.h` — see limitations below)

Connecting a phone/laptop to that AP and browsing to the device's SoftAP IP
(printed to serial at boot, typically `192.168.4.1`) loads a single-page dashboard that:

- Controls shape, output on/off, frequency, amplitude and DC level. Changes are sent with
  `POST /set` and appear on the touchscreen too; touchscreen changes appear on the page.
- Polls `GET /state` every 300 ms.
- Draws the waveform with the same math the DAC uses (not a measurement of the pin).

Anyone connected to the AP can change the output, so change the default password if that
matters.

## Build & Flash

This is a [PlatformIO](https://platformio.org/) project (`platformio.ini`):

```ini
platform  = espressif32@6.4.0
board     = esp32dev
framework = arduino
```

```bash
# Build
pio run

# Flash (adjust port as needed)
pio run -t upload

# Serial monitor (115200 baud)
pio device monitor
```

`CORE_DEBUG_LEVEL=0` keeps the ESP-IDF core logging quiet; all application-level logging
goes through `Serial.printf` calls in `dacwave.cpp`/`main.cpp`.

See [RUNNING.md](RUNNING.md) for full step-by-step build/flash instructions.

## Known Limitations / Unverified Assumptions

- **DAC output loading/filtering is unmodeled.** The ESP32's internal DAC is an unbuffered
  8-bit, 0–3.3 V output straight off the chip — no assumptions are made in firmware about
  a downstream analog stage (reconstruction filter, buffer amp, load impedance); if one is
  needed, it lives entirely in hardware not present in this repo.
- **Gain/offset are digital only.** `DacWave::setGain/setOffset` scale/shift the sample
  values before they hit the DAC; there is no analog gain/offset circuitry, so the actual
  output voltage swing is whatever the DAC's raw 0–3.3 V range times gain/255 works out to.
- **Fixed sample-rate DDS trades fidelity for frequency at the top of the range.**
  `DAC_SAMPLE_RATE_HZ` (256 kHz) is fixed, so worst-case samples-per-cycle drops to
  ~12.8 at `GEN_FREQ_MAX` (20 kHz) — expect more visible harmonic content near the top of
  the range than lower down. Not yet scope-verified.
- **Wi-Fi AP password (`12345678`) is hardcoded and trivially weak** — fine for a bench
  instrument on an isolated network, not fine if this ever needs to be trusted.
- **Settings are not saved across power cycles** — the unit boots with the values at the top
  of `main.cpp`. Only touch calibration is saved.
- **No unit/HIL tests** — correctness has only been checked by reading the math, not by
  scope/multimeter measurement.
