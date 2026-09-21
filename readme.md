# ESP32 Function Generator — Team 21 Senior Project

Minimal firmware for a bench function generator built around an ESP32 DevKitC (WROOM-32),
using the ESP32's own built-in DAC pins (GPIO25/26) as a software-DDS waveform source, and
a Wi-Fi status page to check settings remotely. There are no physical controls — frequency,
waveform, gain, and offset are plain variables set once in `src/main.cpp` and pushed to the
DAC at boot.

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
| MCU                   | ESP32 DevKitC (WROOM-32) | Runs firmware, hosts the internal DAC + Wi-Fi AP |
| Waveform generator    | ESP32 built-in DAC (GPIO25/26) | Software DDS (phase accumulator + lookup table) streamed via I2S, generates sine / triangle / square at 1 Hz–20 kHz, gain/offset applied digitally |
| Connectivity           | ESP32 Wi-Fi (SoftAP)      | Serves a read-only status web page |

No SPI/I2C peripherals, potentiometers, buttons, or display are used in this build — the
only wiring involved is power/USB and (optionally) a probe/scope lead on GPIO25 or GPIO26.

## Pinout

Defined centrally in `src/config.h`:

| Signal            | GPIO | Notes                                    |
|--------------------|------|-------------------------------------------|
| DAC output (1)     | 25   | Fixed by silicon — ESP32 DAC_CHANNEL_1; always mirrors DAC output (2) |
| DAC output (2)     | 26   | Fixed by silicon — ESP32 DAC_CHANNEL_2; always mirrors DAC output (1) |

## Firmware Architecture

```
src/
  config.h            DAC/Wi-Fi constants — single source of truth for hardware config
  main.cpp             Sets frequency/waveform/gain/offset variables and starts DacWave + WebUI
  waveform.{h,cpp}     The Waveform enum + waveformName(), shared by DacWave and WebUI
  dacwave.{h,cpp}      Software-DDS driver: phase accumulator + lookup tables, streamed to
                       the ESP32's built-in DAC (GPIO25/26) via I2S/DMA; gain/offset applied
                       digitally per sample
  webui.{h,cpp}        SoftAP + HTTP server serving a live status/waveform-preview page
```

`main.cpp` is the only file that knows about both `DacWave` and `WebUI`; it sets the
generator's parameters once at boot and mirrors that state to the web dashboard.

## Current Behavior

### Boot sequence (`setup()`)

1. Serial console starts at 115200 baud.
2. `DacWave::begin()` builds the sine/triangle/square lookup tables, brings up the I2S
   peripheral in built-in-DAC mode, and starts a background FreeRTOS task that streams
   samples to GPIO25/26 continuously from then on.
3. `main.cpp`'s hardcoded `FREQUENCY_HZ`/`WAVEFORM`/`GAIN`/`OFFSET`/`ENABLED` variables are
   pushed to the `DacWave` instance.
4. `WebUI::begin()` starts a Wi-Fi SoftAP (SSID `FuncGen`) and an HTTP server on port 80,
   reporting that same state.

### Main loop

The only thing `loop()` does is call `webui.handle()` to service pending HTTP requests —
the DAC output runs entirely from its own background task and needs no attention from the
main loop. To change frequency/waveform/gain/offset, edit the variables at the top of
`main.cpp` and reflash.

## Web Dashboard

On boot the ESP32 creates its own Wi-Fi access point:

- **SSID:** `FuncGen`
- **Password:** `12345678` (hardcoded in `config.h` — see limitations below)

Connecting a phone/laptop to that AP and browsing to the device's SoftAP IP
(printed to serial at boot, typically `192.168.4.1`) loads a single-page dashboard that:

- Polls `GET /state` every 200 ms for `{freq, wave, gain, offset, enabled}` as JSON.
- Renders the live numeric status.
- Draws a schematic (not oscilloscope-accurate) preview of the current waveform shape
  on an HTML canvas, purely client-side from the reported waveform type.

This page mirrors whatever was hardcoded in `main.cpp` at boot — it does not read the
actual analog signal off GPIO25/26, and there are no endpoints to change settings from
the browser.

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
- **No settings persistence beyond reflash** — changing frequency/waveform/gain/offset
  requires editing `main.cpp` and re-uploading; there's no runtime control surface.
- **No unit/HIL tests** — correctness has only been checked by reading the math, not by
  scope/multimeter measurement.
