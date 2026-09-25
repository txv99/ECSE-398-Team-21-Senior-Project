# ESP32 Function Generator — Team 21 Senior Project

Firmware for a bench function generator built around an ESP32 DevKitC (WROOM-32), an
AD9833 DDS waveform chip, two MCP41010 digital potentiometers for output gain/offset
shaping, an SSD1306 OLED status display, three analog potentiometers, one pushbutton,
and a Wi-Fi web dashboard.

**Status: firmware-first bring-up.** The code below reflects what is implemented and
compiles today. It has *not* yet been validated against the final assembled PCB/breadboard
circuit — several behaviors described here are best-effort assumptions based on datasheet
math and will need to be verified (and likely tuned) once hardware is in hand. See
[Known Limitations](#known-limitations--unverified-assumptions) and
[Planned Work After Hardware Bring-Up](#planned-work-after-hardware-bring-up).

## Table of Contents

- [Hardware Overview](#hardware-overview)
- [Pinout](#pinout)
- [Firmware Architecture](#firmware-architecture)
- [Current Behavior](#current-behavior)
- [Web Dashboard](#web-dashboard)
- [Build & Flash](#build--flash)
- [Known Limitations / Unverified Assumptions](#known-limitations--unverified-assumptions)
- [Planned Work After Hardware Bring-Up](#planned-work-after-hardware-bring-up)

## Hardware Overview

| Component            | Part       | Role                                            |
|-----------------------|------------|--------------------------------------------------|
| MCU                   | ESP32 DevKitC (WROOM-32) | Runs firmware, hosts SPI bus, I2C, ADC, Wi-Fi AP |
| DDS waveform generator| AD9833     | Generates sine / triangle / square at 1 Hz–20 kHz |
| Digital potentiometer | MCP41010 ×2 | One sets output **gain**, one sets output **offset** |
| Display               | SSD1306 128×64 OLED (I2C) | Local status readout |
| User input             | 3× analog potentiometer + 1× pushbutton | Frequency, gain, offset knobs; waveform-select button |
| Connectivity           | ESP32 Wi-Fi (SoftAP)      | Serves a read-only status web page |

All three SPI devices (AD9833 + two MCP41010s) share the ESP32's hardware **VSPI** bus
(`SCK=18`, `MOSI=23`, `MISO=19`) and are distinguished by separate chip-select lines.
MISO is wired but unused — none of these devices drive data back to the ESP32.

## Pinout

Defined centrally in `src/config.h`:

| Signal            | GPIO | Notes                                    |
|--------------------|------|-------------------------------------------|
| SPI SCK            | 18   | Shared VSPI clock                         |
| SPI MOSI           | 23   | Shared VSPI data out                      |
| SPI MISO           | 19   | Wired, unused by any device                |
| AD9833 CS          | 5    | DDS chip-select                            |
| MCP41010 (gain) CS | 17   | Gain pot chip-select                       |
| MCP41010 (offset) CS| 16  | Offset pot chip-select                     |
| I2C SDA            | 21   | OLED                                       |
| I2C SCL            | 22   | OLED                                       |
| Freq pot (ADC)     | 32   | ADC1_CH4                                   |
| Gain pot (ADC)     | 33   | ADC1_CH5                                   |
| Offset pot (ADC)   | 34   | ADC1_CH6                                   |
| Waveform button    | 25   | Active-low, internal pull-up               |

All analog inputs deliberately use **ADC1** channels — ADC2 is unusable while the
softAP Wi-Fi radio is active on the ESP32, so this was chosen up front rather than
discovered during bring-up.

## Firmware Architecture

```
src/
  config.h       Pin map, DDS/Wi-Fi constants — single source of truth for hardware wiring
  main.cpp        Wires modules together; owns the canonical InputState
  dds.{h,cpp}     AD9833 driver: frequency register math, waveform/control register, SPI framing
  analogctrl.{h,cpp}  MCP41010 driver: writes 8-bit wiper values for gain/offset pots
  display.{h,cpp} SSD1306 status screen renderer
  inputs.{h,cpp}  Reads pots/button, debounces, rolling-averages ADC noise, maps to InputState
  webui.{h,cpp}   SoftAP + HTTP server serving a live status/waveform-preview page
```

Each hardware concern is isolated behind its own class (`DDS`, `AnalogCtrl`, `Display`,
`Inputs`, `WebUI`); `main.cpp` is the only file that knows about all of them and mediates
state between "what the knobs say" and "what the chips are told."

## Current Behavior

### Boot sequence (`setup()`)

1. Serial console starts at 115200 baud.
2. VSPI bus initializes on the shared SCK/MOSI/MISO pins.
3. `DDS::begin()` pulses the AD9833's RESET bit, enables 28-bit frequency-write mode
   (`B28`), loads the default 1 kHz sine wave, then clears RESET to start output.
4. Both MCP41010 digital pots are initialized and set to their midpoint wiper value (128/255).
5. The SSD1306 OLED initializes over I2C and draws the initial status screen.
6. `Inputs::begin()` configures the button pin and **pre-fills** the ADC rolling-average
   buffers with real readings (avoids a startup glitch where the first `poll()` would
   otherwise average against zeros).
7. `WebUI::begin()` starts a Wi-Fi SoftAP (SSID `FuncGen`) and an HTTP server on port 80.

Default startup state: **1 kHz sine wave, gain = 128, offset = 128, output enabled.**

### Main loop

Every iteration:

1. `webui.handle()` services any pending HTTP client requests (non-blocking).
2. `webui.pollCommand()` checks for a pending `POST /set` command from the dashboard. If
   present, it switches the generator into **REMOTE** mode and merges the requested
   fields into the canonical `InputState` (plus the enable/disable flag).
3. `inputs.poll()` re-samples all three pots (8-sample rolling average) and the button,
   maps the frequency pot logarithmically across 1 Hz–20 kHz, and debounces the
   waveform-select button (50 ms). While in REMOTE mode it ignores the pots/button
   entirely *unless* one of them has moved/been pressed past the hysteresis threshold, in
   which case physical input immediately reclaims **LOCAL** control. It returns `true`
   only if something was actually applied (a physical change while LOCAL, a reclaim from
   REMOTE, or — via the command path above — a web-set value).
4. On a real change (from either source), `main.cpp`'s `applyState()` diffs the new
   `InputState` against what the DDS/pots currently hold and pushes only the values that
   actually moved:
   - Frequency → `DDS::setFrequency()` (re-writes the AD9833 FREQ0 register)
   - Waveform → `DDS::setWaveform()` (re-writes the AD9833 control register)
   - Gain / Offset → `AnalogCtrl::setGain/setOffset()` (re-writes the relevant MCP41010)
   - Enabled → `DDS::setEnabled()`
5. The OLED and the web dashboard's in-memory state are refreshed with the same values.

This "only write what changed" pattern keeps the SPI bus quiet and avoids flooding the
AD9833/MCP41010 with redundant writes while a pot sits at a noisy-but-stable ADC reading.

### Waveform button behavior

Each debounced press cycles **SINE → TRIANGLE → SQUARE → SINE …**, and (per the REMOTE/LOCAL
arbitration above) reclaims physical control if the dashboard had last set the waveform.
Disabling output entirely is not exposed on the physical UI — only from the web
dashboard's enable/disable button — even though `DDS::setEnabled()` / `isEnabled()` exist
and are wired through to the display and web state.

### OLED layout

- Row 0: `ON`/`OFF` + current waveform name
- Row 1 (large text): frequency, auto-formatted as Hz or kHz
- Row 2: gain wiper value + mini bar graph
- Row 3: offset wiper value + mini bar graph

## Web Dashboard

On boot the ESP32 creates its own Wi-Fi access point:

- **SSID:** `FuncGen`
- **Password:** `12345678` (hardcoded in `config.h` — see limitations below)

Connecting a phone/laptop to that AP and browsing to the device's SoftAP IP
(printed to serial at boot, typically `192.168.4.1`) loads a single-page dashboard that:

- Polls `GET /state` every 200 ms for `{freq, wave, gain, offset, enabled, remote}` as JSON.
- Renders the live numeric status and a REMOTE/LOCAL badge.
- Draws a schematic (not oscilloscope-accurate) preview of the current waveform shape
  on an HTML canvas, purely client-side from the reported waveform type.
- Provides controls (waveform buttons, frequency/gain/offset sliders + a frequency
  number entry, an enable/disable button) that `POST /set` with any subset of
  `freq`, `wave` (`SINE`/`TRIANGLE`/`SQUARE`), `gain`, `offset` (0–255), and `enabled`
  (`0`/`1`) as query args, e.g. `POST /set?freq=440&wave=SINE`. `GET /set` is also
  accepted for the same params, to make the endpoint easy to poke with a browser
  address bar or `curl` during bring-up.

**Control arbitrates between the browser and the physical pots/button like a bench
instrument's REMOTE/LOCAL mode:** any `/set` request immediately takes effect and
switches the generator into REMOTE, during which `Inputs::poll()` ignores the physical
pots and waveform button entirely. Turning a pot or pressing the button past its
existing hysteresis threshold immediately reclaims LOCAL control (see
`Inputs::poll()`'s `remoteMode` parameter and `physicalActivity()` in
`src/inputs.h`/`.cpp`, and the arbitration in `main.cpp`'s `loop()`). This avoids the
alternative failure mode where a physical pot sitting at an unrelated position would
silently overwrite a web-set value on the very next loop iteration.

Note: `data/main.html` is an earlier, WebSocket-based dashboard prototype. It is **not**
wired into the firmware (no `/ws` handler, no WebSocket library dependency, no
filesystem-upload step in `platformio.ini`) — the live dashboard is the PROGMEM-embedded
page in `src/webui.cpp`.

## Build & Flash

This is a [PlatformIO](https://platformio.org/) project (`platformio.ini`), pinned to
exact library versions so all teammates get identical builds:

```ini
platform  = espressif32@6.4.0
board     = esp32dev
framework = arduino
lib_deps  = adafruit/Adafruit SSD1306@2.5.7
            adafruit/Adafruit GFX Library@1.11.9
            adafruit/Adafruit BusIO@1.14.5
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
goes through `Serial.printf` calls in `dds.cpp`/`analogctrl.cpp`/`main.cpp`.

## Known Limitations / Unverified Assumptions

These are things the firmware assumes about the circuit that **must be checked against
the real, assembled board**:

- **Gain/offset scaling is unverified.** The MCP41010 wiper is written as a raw 0–255
  value; how that maps to actual output amplitude/DC offset in volts depends entirely on
  the surrounding op-amp/summing-junction circuit, which doesn't exist in this repo yet.
  The code comments in `analogctrl.cpp` flag this explicitly ("probe the offset summing
  junction to verify; sign depends on your schematic").
- **AD9833 output loading/filtering is unmodeled.** No assumptions are made in firmware
  about the analog output stage (reconstruction filter, buffer amp, load impedance) —
  those live entirely in hardware and will affect real amplitude/frequency accuracy.
- **Square-wave frequency correction (`DIV2`) is untested on hardware.** The control-register
  bit math follows the AD9833 datasheet but has not been scope-verified.
- **Wi-Fi AP password (`12345678`) is hardcoded and trivially weak** — fine for a bench
  instrument on an isolated network, not fine if this ever needs to be trusted.
- **No settings persistence.** Every power cycle resets to 1 kHz / sine / gain=128 /
  offset=128; knob positions at boot are not read back until the first pot move exceeds
  the hysteresis threshold.
- **No calibration step.** The log-frequency mapping (`mapFreqLog`) and pot midpoints are
  reasonable defaults, not calibrated against measured hardware behavior.
- **No unit/HIL tests** — correctness has only been checked by reading the datasheet math,
  not by scope/multimeter measurement.

## Planned Work After Hardware Bring-Up

Once the physical circuit (PCB or breadboard) exists and can be probed, the following
should be prioritized roughly in this order:

1. **Bring-up validation pass**
   - Scope the AD9833 output at a few known frequencies across the full 1 Hz–20 kHz range
     for all three waveforms; confirm `mapFreqLog` actually spans the intended musical/useful
     range and adjust `DDS_FREQ_MIN`/`DDS_FREQ_MAX` if needed.
   - Verify `DIV2` square-wave frequency is correct (not 2× or 0.5× actual).
   - Multimeter/scope the gain and offset pot outputs across their full wiper range and
     record actual mV/step; update `analogctrl.cpp` comments (or add a lookup/calibration
     table) with real numbers instead of "depends on your schematic."

2. **Calibration & persistence**
   - Add an NVS (`Preferences`)-backed calibration record (pot endpoints, offset zero point,
     amplitude scale factor) so gain/offset controls report real engineering units
     (Vpp, V offset) instead of raw 0–255 wiper counts.
   - Persist last-used frequency/waveform/gain/offset across power cycles.

3. **Web dashboard becomes a real control surface** — *done, see [Web Dashboard](#web-dashboard):*
   `POST /set?freq=&wave=&gain=&offset=&enabled=` now drives the generator from the
   browser, arbitrated against the physical pots/button via a REMOTE/LOCAL handoff.
   Remaining follow-ups:
   - Replace the schematic canvas preview with either a live ADC-sampled trace (if a
     feedback/scope input is added to the board) or clearly label it as illustrative only.
   - Consider WebSocket/SSE instead of 200 ms polling once real control round-trips matter.

4. **UX improvements on the device itself**
   - Long-press or second button for output enable/disable and/or a menu to select which
     pot maps to which parameter.
   - Sweep mode (linear/log frequency sweep) if the project scope calls for it.
   - OLED contrast/sleep timeout for battery-powered use, if applicable.

5. **Robustness**
   - Debounce/guard against pot "chatter" at hysteresis boundaries if it proves audible in
     the square-wave/triangle output during bring-up.
   - Change the default AP password and consider WPA2 station mode instead of an open AP,
     depending on how the instrument will actually be used/deployed.
   - Add basic HIL or bench-scripted regression tests (e.g., a Python script hitting `/state`
     while sweeping pots) once hardware exists to run them against.

6. **Documentation**
   - Add a schematic/BOM to this repo once finalized, and reference actual measured
     performance (accuracy, distortion, amplitude range) instead of datasheet theoreticals.
