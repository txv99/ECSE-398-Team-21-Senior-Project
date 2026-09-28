# ESP32 Function Generator — Team 21 Senior Project

A bench function generator built around an ESP32, an AD9833 DDS waveform chip, a
custom discrete analog output stage, and a USB-PD-negotiated multi-rail power supply
on a custom PCB (KiCad, `kicad-files/FuncGenPCB/`), plus firmware in `src/`.

**Status: two tracks that have diverged and need to be reconciled.**

- **Hardware (KiCad schematic):** actively being redesigned as a full custom PCB —
  USB-PD input negotiation, ±5 V/+12 V/+24 V-ish power rails, a buffered SPI interface
  between the ESP32 and the AD9833, and a discrete op-amp output stage (OPA810 +
  THS3091) targeting 0–10 V into 50 Ω up to 1 MHz. See
  [Current PCB Hardware Design](#current-pcb-hardware-design-in-progress) below —
  this is a direct transcription of the latest design status.
- **Firmware (`src/`):** still written against an **earlier, simpler breadboard-era
  design** — direct (unbuffered) AD9833 wiring, two MCP41010 digital pots for
  gain/offset, no USB-PD, a single 5 V rail, different GPIO assignments, and a
  1 Hz–20 kHz range. It compiles and has not been updated to match the PCB redesign.

**These two descriptions now actively disagree in several places** (pinout, gain/offset
hardware, power architecture, frequency range, DDS SPI interface). See
[⚠️ Firmware vs. Hardware Disagreements](#️-firmware-vs-hardware-disagreements-needs-your-review)
— nothing there has been resolved automatically; it's flagged for you to decide which
side is authoritative and update the other.

## Table of Contents

- [Current PCB Hardware Design (in progress)](#current-pcb-hardware-design-in-progress)
- [⚠️ Firmware vs. Hardware Disagreements](#️-firmware-vs-hardware-disagreements-needs-your-review)
- [Firmware: Hardware Overview (breadboard-era, out of date)](#firmware-hardware-overview-breadboard-era-out-of-date)
- [Firmware: Pinout (breadboard-era, out of date)](#firmware-pinout-breadboard-era-out-of-date)
- [Firmware Architecture](#firmware-architecture)
- [Current Behavior](#current-behavior)
- [Web Dashboard](#web-dashboard)
- [Build & Flash](#build--flash)
- [Known Limitations / Unverified Assumptions](#known-limitations--unverified-assumptions)
- [Planned Work After Hardware Bring-Up](#planned-work-after-hardware-bring-up)

## Current PCB Hardware Design (in progress)

Schematic development is happening in KiCad (`kicad-files/FuncGenPCB/`: `USBPD`,
`PSUs`, `ESP32Cont`, `DDS`, `AnalogOut` sheets). **Nothing below is fabrication-approved.**
Footprints, startup behavior, thermal performance, and several analog-control details
remain unresolved. This section is a snapshot, not a spec — treat every "still open"
line as a real gap, not boilerplate.

Target: sine, triangle, and square waveforms up to 1 MHz, with a requested 0–10 V
output into an external 50 Ω termination.

```text
USB-C
  │
STUSB4500 PD controller + two power MOSFETs
  │
VSNK → removable isolation jumper → +12V_SYS
                                      │
             ┌────────────────────────┼─────────────────────┐
             │                        │                     │
       TPS62163                  TPS63710              TPS55340
         +5 V                       −5 V                 +24 V
             │
       ┌─────┴─────────┐
       │               │
ESP32 dev board      AD9833 + logic buffer
       │
       ├── Four buttons
       ├── Three potentiometers
       ├── OLED
       ├── USB-PD control over I²C
       └── AD9833 control over SPI

AD9833 → OPA810 → amplitude/offset circuitry → THS3091
       → 50 Ω series resistor → BNC → external 50 Ω load
```

All circuits share **GND**. The −5 V rail is a supply voltage below GND, not a
separate ground.

### AD9833 interface through SN74AHCT125

Planned: an **SN74AHCT125PWR** buffer, powered from `+5V_SYS`, between the ESP32 and
the AD9833 (previously the ESP32 drove the AD9833 directly).

| Signal | ESP32 GPIO | Buffer input pin | Buffer output pin | AD9833 pin |
|---|---:|---:|---:|---:|
| SCLK | 18 | 2 | 3 | 7 |
| SDATA | 23 | 5 | 6 | 6 |
| FSYNC | 27 | 9 | 8 | 8 |

Other buffer connections: pin 14 → `+5V_SYS`; pin 7 → GND; active-low enable pins
1/4/10 → GND; 100 nF bypass cap across supply/GND. ESP32-side pull-ups: 10 kΩ on
SCLK and FSYNC to `+3V3_CTRL`; pull-down: 10 kΩ on SDATA to GND.

Fourth buffer channel is reserved for the planned 3.3 V, 25 MHz oscillator
(**ASE-25.000MHZ-LC-T**, exact ordering suffix/footprint TBD):

```text
Oscillator output → buffer pin 12
Buffer pin 11 → AD9833 MCLK pin 5
Buffer enable pin 13 → GND
```

Firmware starting settings for this interface: **SPI mode 2, MSB first, 1 MHz**,
complete 16-bit transfers with FSYNC low, no MISO connection. SPI only programs the
DDS — the oscillator supplies the continuous MCLK.

Planned AD9833 connections: supply → `+5V_SYS`; analog/digital grounds → GND; MCLK →
buffered 25 MHz oscillator (above); SCLK/SDATA/FSYNC → buffer outputs above; VOUT →
OPA810 signal buffer (see Analog output plan below).

**Still open:** complete pin-level AD9833 schematic, COMP/CAP decoupling, filtering,
oscillator implementation, routing, startup states, and behavior when the ESP32 is
USB-powered but the DDS rail is not.

### USB-PD interface

The PD programming interface now has to serve both the ESP32 and an external
programmer:

```text
GPIO21 → SDA isolation link → PD_SDA → STUSB4500 pin 8
GPIO22 → SCL isolation link → PD_SCL → STUSB4500 pin 7
GPIO33 → 1k → reset isolation link → PD_RESET → STUSB4500 pin 6
```

Existing 10 kΩ reset pull-down and programming header stay on the STUSB4500 side. The
two 4.7 kΩ I²C pull-ups move to a 3-position selector:

| Selector pin | Net |
|---|---|
| 1 | `+3V3_CTRL` |
| 2 | `PD_PULLUP_3V3` — feeds both pull-ups |
| 3 | `PROG_3V3` — external programmer supply |

Normal operation: shunt 1–2. External programming: shunt 2–3 and open the ESP32
signal links.

STUSB4500 address `0x28` (ADDR0/ADDR1 grounded) must negotiate **12 V autonomously
before the downstream ESP32 starts**; stored config should permit 5 V fallback plus
the 12 V profile while withholding downstream power at 5 V — **not yet
programmed/verified**.

**Still open:** implement the link changes, verify programmer compatibility, establish
reset/programming procedures. Resetting the PD controller may cut the ESP32's own power.

Existing test points: TP1 `USB_VBUS`, TP2 `VSNK`, TP3 `+12V_SYS`, TP4 `PD_GATE`,
TP5 `FET_SOURCE`, TP6 GND, TP7 `PD_SCL`, TP8 `PD_SDA`.

### OLED

Placeholder: assume a generic 4-pin, 3.3 V-compatible I²C module until the real part
is picked.

| OLED signal | Connection |
|---|---|
| GND | GND |
| VCC | `+3V3_CTRL` |
| SDA | GPIO21, ESP32 side of PD isolation link |
| SCL | GPIO22, ESP32 side of PD isolation link |

100 nF + 10 µF near the connector.

**Still open:** exact display/controller, pin order, footprint, supply requirements,
onboard pull-ups, address (common: `0x3C`/`0x3D`), firmware library. Also: check
combined pull-up resistance, and if the PD links are opened the OLED side needs its
own pull-ups — never allow 5 V pull-ups on ESP32 signals.

### Knobs and analog control

Four buttons + three 10 kΩ linear pots are planned. **Function assignment is not
final** — frequency/amplitude/offset were suggested for the pots but unconfirmed.

Reading the amplitude/offset pots with the ESP32 does **not**, by itself, change the
analog output. If those are meant to be software-controlled, gain/attenuation and
offset hardware must still be selected (see below); output mute/enable hardware is
also undefined.

**Possible amplitude/offset hardware** (none chosen yet):

- **Switched resistor attenuator** — analog switches/relays select precision dividers
  before the output amp; discrete steps, easy to calibrate.
- **Variable-gain amplifier** — e.g. [VCA810](https://www.ti.com/lit/ds/symlink/vca810.pdf)
  ahead of the THS3091, driven by an ESP32-controlled DAC's analog gain-control
  voltage. Supply/signal range/control-voltage requirements need a separate check.
- **DAC-controlled offset** — SPI/I²C DAC generates an adjustable DC level, filtered
  and buffered by an OPA810, applied to the amplifier's summing network.
- **Digital potentiometer** — possible for the DC reference only, not a drop-in
  replacement for the THS3091 gain resistor; see
  [AN-1291](https://www.analog.com/en/resources/app-notes/an-1291.html) for limits
  (terminal voltage, wiper current, parasitic capacitance, bandwidth).

**Proposed direction:** fixed-gain output driver, amplitude control upstream, separate
buffered DAC for offset, firmware reads the knobs and drives both — accounting for the
DDS's own DC level and keeping amplitude+offset inside 0–10 V at the load.

⚠️ **Open question — manual trim vs. software control:** the Analog output plan below
also documents a concrete **manual** offset-reference circuit (`REF_2V5` → 240 kΩ →
10 kΩ pot → GND → OPA810 follower) as the current provisional fallback, separate from
the three ADC-read `POT_1/2/3` knobs above. It's not yet decided whether offset (and
gain) end up as (a) that manual trim pot wired directly in the analog path with no
ESP32 involvement, or (b) one of `POT_1/2/3` read by the ESP32 and fed back through a
DAC as sketched above — the doc says software control "may replace" the manual circuit
but doesn't say it will. These are different PCB layouts (an analog trimmer pot vs. an
ADC input + DAC output), so this needs to be settled before finalizing the
`Analog_Output` sheet.

### ESP32_Control pin allocation

Board: **ELEGOO ESP-WROOM-32 USB-C dev board**. Powered from `+5V_SYS` through a
removable link into the board's designated 5 V input; the board's own onboard 3.3 V
regulator output becomes `+3V3_CTRL` (backfeed-vs-PCB-5V protection during USB
programming still an open issue — see below). GPIOs below are chip pin numbers,
**not** physical header positions — confirm the ELEGOO header layout/spacing before
laying out a footprint.

| Function | GPIO | Net |
|---|---:|---|
| Button 1 | 13 | `BTN_1` |
| Button 2 | 14 | `BTN_2` |
| Button 3 | 25 | `BTN_3` |
| Button 4 | 26 | `BTN_4` |
| Pot 1 | 34 | `POT_1_ADC` |
| Pot 2 | 35 | `POT_2_ADC` |
| Pot 3 | 32 | `POT_3_ADC` |
| DDS SCLK | 18 | `DDS_SCLK_3V3` |
| DDS SDATA | 23 | `DDS_SDATA_3V3` |
| DDS FSYNC | 27 | `DDS_FSYNC_3V3` |
| Shared I²C SDA | 21 | `ESP_PD_SDA` |
| Shared I²C SCL | 22 | `ESP_PD_SCL` |
| Optional PD reset | 33 | `ESP_PD_RESET` |

Button circuit: GPIO pulled up 10 kΩ to `+3V3_CTRL`, NO switch to GND, 100 nF
GPIO-to-GND, ~15–20 ms software debounce.

Each pot circuit:

```text
+3V3_CTRL → 4.7k → pot end
Other pot end → GND
Wiper → 1k → ADC input
ADC input → 100nF → GND
```

Nominal max ADC voltage: 3.3 × 10/(10+4.7) ≈ **2.24 V**. Use ADC1, highest
attenuation, firmware endpoint calibration.

**Open power issue:** prevent backfeed between the ELEGOO board's own USB connection
and the PCB's 5 V supply. A removable external-power link has been proposed;
simultaneous powering is not yet validated.

### USB_PD chips (STUSB4500QTR + 2× STL6P3LLH6 PFETs)

STUSB4500 (QFN-24, exposed pad): CC1/CC1DB (1,2) and CC2/CC2DB (4,5) → USB CC lines;
pin 3 NC; RESET (6) → `PD_RESET` + 10 kΩ to GND; SCL/SDA (7,8); DISCH (9) → 1 kΩ →
`VSNK`; GND (10 + exposed pad); ADDR0/ADDR1 (12,13) → GND; VBUS_EN_SNK (16) → gate
resistor; VBUS_VS_DISCH (18) → 470 Ω → `USB_VBUS`; VREG_1V2 (21) → 1 µF; VSYS (22) →
GND; VREG_2V7 (23) → 1 µF; VDD (24) → `USB_VBUS` + 1 µF; pins 11/14/15/17/19/20 unused
status outputs. USB connector: 4.7 µF VBUS-to-GND, shield through 0 Ω to GND, unused
data/SBU pins NC.

Two STL6P3LLH6 P-FETs give opposing body diodes when off: sources 1–3 tied together
at `FET_SOURCE`, gate 4 tied together at `PD_GATE`, drains 5–8 — Q1 drains to
`USB_VBUS`, Q2 drains to `VSNK`. 100 kΩ sources→gates, 22 kΩ gates→STUSB4500 pin 16.
**Controlled turn-on/inrush limiting is not finalized.**

Programming header J2: 1 GND, 2 PD_SCL, 3 PD_SDA, 4 PROG_3V3, 5 PD_RESET. Isolation
jumper J3: pin 1 `VSNK`, pin 2 `+12V_SYS`.

**Still open:** ESD protection, exposed-pad verification, final stored PD config, a
12 V-capable charger selection (a charger advertising USB PD doesn't guarantee fixed
12 V), input-ramp verification.

### Power_Supplies chips

| Rail | Chip | Notes |
|---|---|---|
| +5 V (`+5V_SYS`) | TPS62163DSGR | VIN/EN from `+12V_SYS`; fixed-5V FB tied to GND; 2.2 µH SW inductor; 10 µF in / 22 µF out starting caps |
| −5 V (`-5V_ANALOG`) | TPS63710DRRR | Charge-pump + inductor topology; VREF (not VOUT) is the divider's start node — 130 kΩ VREF→FB, FB 24 kΩ → GND gives V_OUT ≈ −0.778(1+130/24) ≈ **−4.99 V**; input limited to 14 V, input slew ≤ 0.1 V/µs (delaying EN does not fix excess slew); **must not receive a 15 V or 20 V PD-negotiated supply** |
| ~+24 V boost | TPS55340RTER | FB divider 187 kΩ/10 kΩ gives V_OUT = 1.229(1+187/10) ≈ **24.21 V**; B540C-13-F Schottky; reference-design inductor Würth **74437368100**; ~0.5 A provisional output budget; **disabling the boost does not isolate its output from its input** |
| 2.5 V reference | REF3125AIDBZR | IN from `+5V_SYS` → OUT `REF_2V5`; 100 nF in / 1 µF out |

Capacitor banks (−5 V rail) are proposed as: input 3×22 µF + 2.2 µF, flying 3×10 µF,
output 3×22 µF — **not finalized**; effective flying capacitance must meet datasheet
limits and effective input capacitance must be ≥2× that value, accounting for DC bias
derating.

**Not finalized anywhere in this section:** exact capacitor parts/DC-bias behavior,
loop stability, current ratings, thermal behavior, and startup sequencing/timing
across all four rails.

### Analog output plan

Target: **0–10 V across an external 50 Ω load, up to 1 MHz.**

```text
AD9833 → OPA810 buffer → gain/offset stage (THS3091)
       → 50 Ω series resistor → BNC → external 50 Ω load
```

Topology, more precisely: the first OPA810 is a unity-gain buffer (noninverting input
from the DDS, output tied to its own inverting input) on `+12V_SYS`/`-5V_ANALOG`. The
THS3091 (on `+24V_ANALOG`/`-5V_ANALOG`) takes the buffered DDS signal on its
noninverting input, with feedback resistor R_F from output to inverting input and gain
resistor R_G from inverting input to a buffered reference voltage:

\[
V_{AMP} = \left(1+\frac{R_F}{R_G}\right)V_{IN} - \frac{R_F}{R_G}V_{REF}
\]

THS3091 feedback is taken before the series 50 Ω output resistor. With matched 50/50 Ω
source/load, \(V_{LOAD} \approx V_{AMP}/2\), so 0–10 V at the load needs **~0–20 V
before the series resistor** and ~200 mA peak load current plus feedback-network
current.

Earlier/current provisional values (**need re-verification**): R_F = 1 kΩ;
sine/triangle R_G ≈ 31.6 Ω (gain ≈ 32.7); square R_G ≈ 333 Ω (gain ≈ 4). Reference
buffer: a second OPA810 follower. Manual reference proposal: `REF_2V5` → 240 kΩ →
10 kΩ pot → GND, wiper → 10 kΩ/1 µF filter → OPA810 follower — see the open
manual-vs-software-control question in the Knobs section above; the doc notes
software-controlled gain/offset **may** replace this manual circuit but that isn't
decided.

**Major open items:** package-specific amplifier pinouts, verified gain values,
waveform-dependent gain switching, electronic amplitude/offset control (see Knobs
section above), output mute/protection, guaranteed output-current/headroom margin,
amplifier dissipation and thermal performance, square-wave/1 MHz waveform fidelity,
reconstruction filtering, startup sequencing.

### KiCad implementation rules

- Sheets: `USB_PD`, `Power_Supplies`, `ESP32_Control`, `DDS`, `Analog_Output`.
- Global labels or properly wired hierarchical connections between sheets.
- One common GND; −5 V is a supply rail, not a return.
- Verify every symbol's pad mapping against the exact package.
- Represent the ELEGOO dev board by its actual carrier-board headers.
- Test points on power rails and control buses.
- `PWR_FLAG` on externally supplied nets where ERC needs it.
- **ERC passing validates none of:** regulator stability, power sequencing,
  footprints, or analog performance.

## ⚠️ Firmware vs. Hardware Disagreements (needs your review)

The firmware in `src/` was written for an earlier design and has **not** been updated
to match the PCB design above. Flagging each conflict here rather than silently
picking a side — resolve these once you decide which is still correct:

1. **Gain/offset hardware.** Firmware (`analogctrl.cpp`, `config.h`) drives two
   **MCP41010** digital pots over SPI (CS pins 17/16). The current PCB design has
   **dropped the MCP41010 approach** in favor of an undecided VCA810/DAC-based
   amplitude+offset scheme (see "Knobs and analog control" above), and explicitly
   notes a digital pot is *not* a drop-in replacement for the THS3091 gain resistor.
   `src/analogctrl.*` will need to be rewritten or removed once the real hardware is
   chosen.
2. **DDS SPI wiring/CS.** Firmware wires the AD9833 directly to the ESP32 with a
   dedicated **CS on GPIO 5**, SPI mode 2 at **8 MHz**, MISO wired on GPIO 19 (unused).
   The PCB design routes the ESP32 through an **SN74AHCT125 buffer** and uses
   **FSYNC on GPIO 27** (no GPIO 5 CS line at all), specifies **1 MHz** SPI, and
   explicitly says "no MISO connection." `PIN_DDS_CS` (config.h:25) and the DDS SPI
   clock (dds.cpp:46) are both stale.
3. **Button/pot GPIOs.** Firmware: one button on GPIO 25, pots on GPIO 32/33/34.
   PCB `ESP32_Control` table: four buttons on GPIO 13/14/25/26, pots on GPIO 34/35/32.
   Only GPIO 25 and GPIO 32/34 overlap, and they're assigned to different signals
   (firmware's single "waveform button" vs. PCB's `BTN_3`; firmware's freq/gain/offset
   pot roles vs. PCB's unassigned `POT_1/2/3`).
4. **Power architecture.** Firmware assumes a single 5 V-powered ESP32 with no
   knowledge of PD negotiation, multi-rail supplies, or USB backfeed protection. The
   PCB design requires the STUSB4500 to negotiate 12 V *before* the ESP32 (which it
   powers) even starts — firmware has no boot-order/startup-state handling for this,
   and none is designed yet either (see "Still open" under DDS/USB-PD above).
5. **I²C bus sharing.** Firmware wires the OLED directly to GPIO 21/22. The PCB
   design routes GPIO 21/22 through **removable PD isolation links** shared with the
   STUSB4500, with a pull-up source selector — functionally compatible if the links
   are shunted for normal operation, but firmware has no awareness of the link/selector
   states or of needing separate OLED-side pull-ups if the links are opened.
6. **Frequency range.** Firmware targets **1 Hz–20 kHz** (`DDS_FREQ_MIN/MAX`,
   `mapFreqLog`). The analog output design targets **up to 1 MHz**. If 1 MHz is the
   real target, the frequency-pot mapping, OLED formatting, and any output filtering
   assumptions in firmware will need to be revisited — 20 kHz square-wave fidelity
   assumptions won't carry to 1 MHz.
7. **Board identity.** Firmware/README describe a generic "ESP32 DevKitC (WROOM-32)."
   The PCB design specifies a specific **ELEGOO ESP-WROOM-32 USB-C dev board** with
   its own header/footprint concerns — cosmetic today, but matters once a footprint
   is chosen.
8. **MCLK agreement (not a conflict, for reference):** firmware's `DDS_MCLK_HZ =
   25000000UL` does match the PCB design's planned 25 MHz oscillator
   (ASE-25.000MHZ-LC-T) — worth keeping in sync as that part is finalized, but no
   action needed right now.

This is a hardware-design-internal open question rather than a firmware conflict, but
it blocks resolving #1 above, so it's tracked here too:

9. **Manual trim vs. software-controlled offset/gain (unresolved within the hardware
   design itself).** The `Analog_Output` sheet has a concrete manual offset-trim
   circuit (`REF_2V5` → 240 kΩ → 10 kΩ pot → GND → OPA810 follower) that needs no
   ESP32 involvement, alongside an unselected DAC/VCA-based software-control scheme
   that would use one of the ESP32's `POT_1/2/3` ADC inputs instead. Firmware's
   MCP41010 approach matches neither. Picking one determines both the
   `Analog_Output` schematic and whether `src/analogctrl.*` gets rewritten (DAC path)
   or deleted outright (manual-trim path).

## Firmware: Hardware Overview (breadboard-era, out of date)

> ⚠️ This section documents what `src/` is *currently coded against* — an earlier
> breadboard-era design — not the PCB in
> [Current PCB Hardware Design](#current-pcb-hardware-design-in-progress) above. See
> [Disagreements](#️-firmware-vs-hardware-disagreements-needs-your-review).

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

## Firmware: Pinout (breadboard-era, out of date)

> ⚠️ Matches `src/config.h` today, but conflicts with the PCB's `ESP32_Control` pin
> table in several places — see
> [Disagreements](#️-firmware-vs-hardware-disagreements-needs-your-review) items 2–3.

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

> These describe the firmware's own assumptions about *whatever board it ends up
> running on*. They're in addition to, not instead of, the
> [Disagreements](#️-firmware-vs-hardware-disagreements-needs-your-review) list above —
> some (e.g. gain/offset scaling) will be moot once that list is resolved, since the
> underlying hardware itself is changing (MCP41010 → TBD VCA/DAC scheme).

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

7. **Reconcile firmware with the PCB redesign** — *new, see
   [Disagreements](#️-firmware-vs-hardware-disagreements-needs-your-review):* the items
   above assume the breadboard-era MCP41010/direct-AD9833/1 Hz–20 kHz design. Before
   doing bring-up validation against the actual PCB, decide and implement:
   - Replace `src/analogctrl.*` (MCP41010) with whatever amplitude/offset hardware is
     finalized (switched attenuator / VCA810 / DAC+buffer — see "Knobs and analog
     control" above), or delete it if that control moves fully into hardware.
   - Update `PIN_DDS_CS`, the DDS SPI clock, and the SPI transfer framing in
     `dds.cpp`/`config.h` to match the buffered FSYNC interface (GPIO 27, 1 MHz, no
     CS/MISO).
   - Re-map `config.h`'s button/pot GPIOs to the PCB's `ESP32_Control` table (13/14/25/26
     buttons, 34/35/32 pots) and decide final knob-to-function assignments.
   - Decide whether `DDS_FREQ_MAX` stays at 20 kHz or needs to move toward the analog
     output stage's 1 MHz target, and what that implies for `mapFreqLog`, OLED
     formatting, and square-wave fidelity assumptions.
   - Add firmware-side handling (or at least a documented assumption) for the PD-negotiated
     boot order: the STUSB4500 must reach 12 V before the ESP32 it powers starts.
