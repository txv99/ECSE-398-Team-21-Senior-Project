# ESP32 Function Generator — Team 21 Senior Project

A bench function generator built around an ESP32, an AD9833 DDS waveform chip, a
custom discrete analog output stage, and a USB-PD-negotiated multi-rail power supply
on a custom PCB (KiCad, `kicad-files/FuncGenPCB/`), plus firmware for two ESP32s:

| Folder | Runs on | What it does |
| --- | --- | --- |
| `src/` (PlatformIO, `platformio.ini`) | 3.5" E32R35T touchscreen ESP32 | Touchscreen + Wi-Fi control panel. Sets the FuncGenPCB over a UART link. A **Settings** screen switches between FuncGenPCB mode and local + mirror mode (its own DAC), and between light and dark themes. An **Arb** picker plays 8 arbitrary demo shapes (heartbeat, sinc, AM, chirp, ...) on its DAC for scope demos. See [TOUCHSCREEN-FIRMWARE.md](TOUCHSCREEN-FIRMWARE.md), [RUNNING.md](RUNNING.md) and [FUNCGEN-LINK.md](FUNCGEN-LINK.md). |
| `funcgen-pcb-firmware/` (Arduino sketches) | ESP32 DevKit on the FuncGenPCB | `FuncGenControl` drives the AD9833, MCP41010 amplitude pot, DAC80502 offset DAC and gain relay, and accepts commands over USB and the UART link. Also contains the bench guide, bring-up test results and `LINK-PROTOCOL.md`. Start with [funcgen-pcb-firmware/NEXT-STEPS.md](funcgen-pcb-firmware/NEXT-STEPS.md). |

UART link wiring (115200 8N1): touchscreen GPIO21 (P3 pin 4) → FuncGenPCB GPIO16 (J5 pin 6), touchscreen GPIO32 (P4 pin 2) ← FuncGenPCB GPIO17 (J5 pin 7), and GND (P4 pin 4) to GND.

**Status:**

- **Hardware (KiCad schematic):** a full custom PCB with USB-PD input negotiation,
  ±5 V/+12 V/+24 V-ish power rails, a buffered SPI interface between the ESP32 and
  the AD9833, and a discrete op-amp output stage (OPA810 + THS3091) targeting
  0–10 V into 50 Ω up to 1 MHz. See
  [Current PCB Hardware Design](#current-pcb-hardware-design-in-progress) below.
- **Firmware:** `funcgen-pcb-firmware/FuncGenControl` uses the PCB's real pinout
  (FSYNC 27, pot CS 25, DAC SYNC 26, relay 33, SPI 18/23). The DDS, pot and offset
  DAC have been verified on the bench (see `funcgen-pcb-firmware/TEST-RESULTS.md`).
  The earlier breadboard-era firmware in `src/` (direct AD9833, two MCP41010 pots, OLED,
  GPIO 5/16/17 selects) has been replaced by the touchscreen controller. It is still in
  the git history, before the commit that added `funcgen-pcb-firmware/`.

## Table of Contents

- [Current PCB Hardware Design (in progress)](#current-pcb-hardware-design-in-progress)
- [Firmware](#firmware)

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

## Firmware

The firmware is described in its own documents:

- **Touchscreen controller (`src/`):** [TOUCHSCREEN-FIRMWARE.md](TOUCHSCREEN-FIRMWARE.md) covers the architecture, [RUNNING.md](RUNNING.md) covers build and flash (`pio run -t upload`), and [FUNCGEN-LINK.md](FUNCGEN-LINK.md) covers wiring to the FuncGenPCB, the two control modes and the themes.
- **FuncGenPCB ESP32 (`funcgen-pcb-firmware/`):** [NEXT-STEPS.md](funcgen-pcb-firmware/NEXT-STEPS.md) gives the order of work, [Bench-Guide.md](funcgen-pcb-firmware/Bench-Guide.md) covers jumpers and test points, [LINK-PROTOCOL.md](funcgen-pcb-firmware/LINK-PROTOCOL.md) covers the UART commands, and [TEST-RESULTS.md](funcgen-pcb-firmware/TEST-RESULTS.md) has the measurements so far. Open the sketches in Arduino IDE with board **ESP32 Dev Module**.

The "Firmware vs. Hardware Disagreements" list and the breadboard-era firmware sections that used to be here described the removed `src/` firmware. They are still in the git history.
