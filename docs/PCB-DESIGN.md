# FuncGenPCB: KiCad schematic and PCB

How the FuncGenPCB is designed, how the KiCad project is organized, and how to change it safely. Every value here comes from the KiCad files on 2026-12-04 (netlist and DRC exported with `kicad-cli`). If the files change, trust the files over this page.

Unfinished design work is in [OPEN-ITEMS.md](OPEN-ITEMS.md#pcb-files). The earlier design notes (from before layout) are in [archive/early-design-notes.md](archive/early-design-notes.md). They describe an OLED and knob front panel that was later dropped, so don't build from them.

## Tools

- **KiCad 10.0** (the files are saved in KiCad 10's format, version `20260206`, and won't open in KiCad 9 or older). Install it from [kicad.org](https://www.kicad.org/download/).
- `kicad-cli` comes with KiCad. On macOS it's at `/Applications/KiCad/KiCad.app/Contents/MacOS/kicad-cli`.

## Project files

Everything is in `kicad-files/FuncGenPCB/`:

| File | What it is |
| --- | --- |
| `FuncGenPCB.kicad_pro` | Project. Open this one. |
| `FuncGenPCB.kicad_sch` | Top-level schematic. It contains the five sheets below. |
| `USBPD.kicad_sch`, `PSUs.kicad_sch`, `ESP32Cont.kicad_sch`, `DDS.kicad_sch`, `AnalogOut.kicad_sch` | The five hierarchical sheets |
| `FuncGenPCB.kicad_pcb` | Board layout (4 layers, 105 × 64 mm) |
| `FuncGenPCB.kicad_dru` | Custom design rule: 0.15 mm pad clearance inside U12 (AD9833 MSOP-10) |
| `SeniorProj.pretty/` | Custom footprints (USB-C connector, MOSFETs, inductor, relay, TI packages) |
| `SeniorProj.kicad_sym`, `vivek.kicad_sym`, `case logo.kicad_sym`, `2_case logo.kicad_sym` | Custom symbols and the logo |
| `3dmods/` | STEP models for the custom footprints |
| `FuncGenPCB.step`, `FuncGenPCB.stl` | 3D exports of the assembled board, for enclosure design |
| `FuncGenPCB.csv` | An older BOM export. Use [bom/FuncGenPCB-BOM.csv](bom/FuncGenPCB-BOM.csv) instead. |

`kicad-files/SchematicP.pdf` and the dated PDFs are old schematic exports from the progress reports.

## Libraries

- **Footprints:** the project's `fp-lib-table` loads `SeniorProj.pretty` through `${KIPRJMOD}`, so the custom footprints work on any computer that clones the repo.
- **3D models:** custom parts use `${KIPRJMOD}/3dmods/...`, and standard parts use KiCad's own library (`${KICAD10_3DMODEL_DIR}`). Both work after a clone.
- **Symbols:** there is no project `sym-lib-table`. The schematic opens correctly because KiCad stores a copy of every symbol inside the schematic. To edit a custom symbol, or to place one again, first add the library: **Preferences → Manage Symbol Libraries → Project Specific Libraries → +**, name `SeniorProj`, path `${KIPRJMOD}/SeniorProj.kicad_sym`. Do the same for the `10171746-00021LF` symbol (the USB-C connector) if you need it. This also clears the ERC library warnings ([P3](OPEN-ITEMS.md#pcb-files)).

## What the board does

```text
USB-C (J6) ─ STUSB4500 (U1) + back-to-back P-FETs (Q1, Q2) ─ VSNK ─ J3 ─ +12V_SYS
                                                                          │
               ┌─────────────────────────────┬────────────────────────────┤
              J10                           J12                          J11
               │                             │                            │
        TPS62163 (U2)                TPS63710 (U3)                TPS55340 (U4)
          +5V_SYS                      -5V_ANALOG                  +25V_ANALOG
   (DDS, DAC, buffers, relay,       (op amp and THS3091         (THS3091 positive
    ESP32 VIN through J17)            negative supply)             supply)

ESP32 DevKit (J4/J5) ── SPI ── U13 buffer ── AD9833 DDS (U12) ← 25 MHz oscillator (Y1, via U13)
                          ├── U7 buffer ── MCP41010 digital pot (U6)
                          └────────────── DAC80502 offset DAC (U9)

AD9833 ─ J18 ─ MCP41010 (amplitude) ─ C37 ─ OPA810 preamp U8 (gain ≈ 5.0) ─ R31 ─ J19
       ─ relay K1 (gain select) ─ THS3091 U11 (gain ≈ 9.1) ─ R45 49.9 Ω ─ J9 (SMA)
DAC80502 ch A ─ R29/C39 filter ─ OPA810 U10 (gain 2) ─ VBIAS ─ R32 1 MΩ ─ U8 input (DC offset)
```

### Sheets

| Sheet | Contents |
| --- | --- |
| **USB_PD** | J6 USB-C power-only receptacle. U1 STUSB4500 negotiates the PD voltage and switches Q1/Q2 (STL6P3LLH6, sources tied, so their body diodes block both ways when off). J2 is the PD programming header. U1's I²C goes only to J2: the ESP32 doesn't talk to it. |
| **Power_Supplies** | Three converters, each fed from `+12V_SYS` through its own link (J10, J11, J12) so each rail can be brought up alone. U2 TPS62163 → `+5V_SYS` (fixed 5 V, L1 2.2 µH). U3 TPS63710 → `-5V_ANALOG` (L2 4.7 µH, divider R9 280k / R10 52.3k). U4 TPS55340 boost → `+25V_ANALOG` (L4 10 µH, D1 SSA36, divider R16 196k / R17 10k gives 1.229 × (1 + 19.6) ≈ 25.3 V). |
| **ESP32_Control** | J4/J5 15-pin sockets for a 30-pin ESP32 DevKit. Pull-ups on the chip selects. Four button inputs (J13–J16) and three pot inputs (J1, J7, J8), which the current firmware doesn't use. |
| **DDS** | U12 AD9833 on `+5V_SYS`. Y1 (25 MHz, 3.3 V, powered from the ESP32's 3V3 pin) clocks it through U13. U13 SN74AHCT125 also translates SCLK, SDATA and FSYNC from 3.3 V to 5 V. |
| **Analog_Output** | U6 MCP41010 sets the amplitude (its PB0 is grounded, PA0 takes the DDS output through J18). U7 translates the pot's SPI lines. U9 DAC80502 sets the DC offset through U10. U8 is the preamp. K1 (G6K-2F, driven by Q3 from GPIO33, flyback diode D2) selects the gain into U11 THS3091. R45 is the 50 Ω source resistor to J9. |

## ESP32 pin map

GPIO numbers are for a 30-pin ESP32 DevKit V1 with EN at J4 pin 1 and 3V3 at J5 pin 1. Check your board's labels against this table with the power off ([Bench-Guide.md §2](../funcgen-pcb-firmware/Bench-Guide.md)).

| Header pin | GPIO | Net | Used by firmware |
| --- | ---: | --- | --- |
| J5 pin 9 | 18 | `SPI_SCK_3V3` (U7, U13, U9) | Yes |
| J5 pin 15 | 23 | `SPI_MOSI_3V3` (U7, U13, U9) | Yes |
| J4 pin 10 | 27 | `DDS_FSYNC_3V3` → U13 → AD9833 FSYNC | Yes |
| J4 pin 8 | 25 | `POT_CS_3V3` → U7 → MCP41010 CS | Yes |
| J4 pin 9 | 26 | `DAC_CS_3V3` → DAC80502 SYNC | Yes |
| J4 pin 7 | 33 | `GAIN_RELAY_GPIO` → R27 → Q3 → K1 | Yes |
| J5 pin 6 / 7 | 16 / 17 | Not connected on the PCB | Yes: UART link to the touchscreen (RX2/TX2) |
| J4 pins 13, 11, 2, 3 | 13, 14, 36, 39 | `BTN_1`–`BTN_4` (J13–J16) | No |
| J4 pins 4, 5, 6 | 34, 35, 32 | `POT_1/2/3_ADC` (J1, J7, J8) | No |
| J4 pin 15 | VIN | Through J17 to `+5V_SYS` | Power |
| J5 pin 1 | 3V3 | `+3V3_ESP32` (pull-ups and Y1) | Power |
| J4 pin 14, J5 pin 2 | GND | GND | Power |

## Jumpers and headers

Always change jumpers with the power off.

| Ref | Name | Pins | Normal use | Fit it when |
| --- | --- | --- | --- | --- |
| J3 | SYSTEM_POWER_LINK | 1 `VSNK`, 2 `+12V_SYS` | Fitted | Running from USB-C. Leave it **open** when powering from a bench supply on pin 2. |
| J10 | +5V_POWER_LINK | 1 `+12V_SYS`, 2 U2 input | Fitted | The +5 V rail is needed (always, in normal use) |
| J11 | +25V_POWER_LINK | 1 `+12V_SYS`, 2 U4 input | Fitted | The output amplifier is needed |
| J12 | -5V_POWER_LINK | 1 `+12V_SYS`, 2 U3 input | Fitted | The op amps are needed |
| J17 | ESP32_5V_SYS | 1 `+5V_SYS`, 2 ESP32 VIN | Fitted only without USB on the DevKit | **Never** with the DevKit's USB plugged in ([H8](OPEN-ITEMS.md#hardware-circuit-and-bring-up)) |
| J18 | DDS_SIGNAL_OUT | 1 pot PA0, 2 AD9833 VOUT | Fitted | Open it to measure the raw DDS output at TP13 |
| J19 | PREAMP_OPA_OUT | 1 preamp out (TP14), 2 relay common | Fitted after bring-up step 4A | Open during bring-up until the preamp is checked |
| J2 | PD_PROGRAM | 1 GND, 2 SCL, 3 SDA, 4 `PROG_3V3` (I²C pull-up supply), 5 RESET | Unused | Programming the STUSB4500 with an external I²C programmer |
| J1, J7, J8 | Pot inputs | 1 pot top (via 4.7k to 3V3), 2 wiper (via 1k to ADC), 3 GND | Unused | Panel pots fitted |
| J13–J16 | Button inputs | 1 button (10k pull-up), 2 GND | Unused | Panel buttons fitted |

## Test points

All test points are 2 mm round pads on the top side.

| TP | Net | Expect |
| --- | --- | --- |
| TP9 | `USB_VBUS` | 5 V, then the negotiated voltage |
| TP2 | `VSNK` | Switched PD voltage |
| TP3 | `+12V_SYS` | 12 V |
| TP4 / TP5 | `PD_GATE` / `FET_SOURCE` | P-FET gate and source |
| TP7 / TP8 | `PD_SCL` / `PD_SDA` | STUSB4500 I²C |
| TP10 | `+5V_SYS` | 5.0 V |
| TP11 | `-5V_ANALOG` | about −5.0 V |
| TP12 | `+25V_ANALOG` | about 25.3 V |
| TP6 | GND | Scope and meter ground |
| TP13 | `DDS_OUT` (AD9833 VOUT) | about 0.6 V p-p with about 0.35 V DC bias |
| TP15 | `POT_WIPER` | TP13 × code / 256 |
| TP19 | `DAC_OUT` | 0–2.5 V, set by `v` |
| TP17 | `VBIAS` | 2 × TP19 |
| TP14 | `PREAMP_OUT` | Preamp output |
| TP16 | `AMP_OUT` | THS3091 output |
| TP18 | `BNC_OUT` | J9 side of R45 |

## Board and design rules

| Property | Value |
| --- | --- |
| Size | 105 × 64 mm |
| Layers | 4 copper: F.Cu (signals and pours), In1.Cu (ground plane), In2.Cu (`+12V_SYS`, `USB_VBUS` and ground pours), B.Cu |
| Thickness | 1.6 mm |
| Default track / clearance | 0.2 mm / 0.2 mm (power tracks up to 0.6 mm) |
| Minimum track / clearance | 0.15 mm / 0.15 mm |
| Vias | 0.6 mm pad, 0.3 mm drill (218 vias) |
| Minimum copper-to-edge | 0.3 mm |
| Parts | 137 top, 32 bottom. Through-hole: J1–J5, J7–J19, J6 pegs, R45 |
| Mounting holes | **None** ([P1](OPEN-ITEMS.md#pcb-files)) |

The board has no controlled-impedance traces, so a fab's standard 4-layer stackup is fine.

## Changing the design

1. Pull the latest `Nick` branch. Close KiCad on other computers: committed `.lck` files mean someone had it open ([P5](OPEN-ITEMS.md#pcb-files)).
2. **Schematic:** edit, then **Inspect → Electrical Rules Checker**. Fix every error. The 18 current warnings are library-table warnings ([P3](OPEN-ITEMS.md#pcb-files)).
3. Give every new part an `MPN` field, so it appears in the BOM. Use the part's exact MPN with no leading space or manufacturer prefix.
4. **PCB:** **Tools → Update PCB from Schematic** (F8). Place, route, and refill zones (B).
5. **Inspect → Design Rules Checker**, with "Test for parity between PCB and schematic" ticked. The current result is 0 errors, 0 unrouted, 0 parity problems and 25 warnings ([P2](OPEN-ITEMS.md#pcb-files)). Don't order a board with any errors or unrouted nets.
6. **View → 3D Viewer**, check that parts don't collide, and export a new `FuncGenPCB.step` for the enclosure.
7. Regenerate the BOM ([DIGIKEY-ORDERING.md](DIGIKEY-ORDERING.md#regenerating-the-bom)) and update [OPEN-ITEMS.md](OPEN-ITEMS.md).
8. Commit the `.kicad_sch`, `.kicad_pcb` and `.kicad_pro` files together.

The same checks from a terminal (run them from `kicad-files/FuncGenPCB/`):

```sh
K=/Applications/KiCad/KiCad.app/Contents/MacOS/kicad-cli
$K sch erc --format json -o /tmp/erc.json FuncGenPCB.kicad_sch
$K pcb drc --schematic-parity --format json -o /tmp/drc.json FuncGenPCB.kicad_pcb
```

## Datasheets

[STUSB4500](https://www.st.com/resource/en/datasheet/stusb4500.pdf) ·
[TPS62163](https://www.ti.com/lit/ds/symlink/tps62160.pdf) ·
[TPS63710](https://www.ti.com/lit/gpn/tps63710) ·
[TPS55340](https://www.ti.com/lit/gpn/tps55340) ·
[AD9833](https://www.analog.com/media/en/technical-documentation/data-sheets/ad9833.pdf) ·
[MCP41010](https://ww1.microchip.com/downloads/en/DeviceDoc/11195c.pdf) ·
[DAC80502](https://www.ti.com/lit/ds/symlink/dac80502.pdf) ·
[OPA810](https://www.ti.com/lit/ds/symlink/opa810.pdf) ·
[THS3091](https://www.ti.com/lit/ds/symlink/ths3091.pdf) ·
[SN74AHCT125](https://www.ti.com/lit/ds/symlink/sn74ahct125.pdf) ·
[ECS-2520MVLC](https://ecsxtal.com/store/pdf/ECS-2520MVLC.pdf) ·
[Amphenol 10171746 drawing](https://cdn.amphenol-cs.com/media/wysiwyg/files/drawing/10171746.pdf)
