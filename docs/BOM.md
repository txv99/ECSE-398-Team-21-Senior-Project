# Bill of materials

Everything needed to build one function generator. There are four parts:

1. [FuncGenPCB components](#funcgenpcb-components): the parts soldered to the custom board, generated from the KiCad schematic.
2. [Off-board parts](#off-board-parts): the two ESP32 boards, cables, jumpers and panel hardware.
3. [Enclosure](#enclosure-materials): filament, inserts and screws.
4. [Tools and consumables](#tools-and-consumables) for assembly.

How to order these from DigiKey is in [DIGIKEY-ORDERING.md](DIGIKEY-ORDERING.md). Known BOM problems are in [OPEN-ITEMS.md](OPEN-ITEMS.md#parts-and-bom).

## FuncGenPCB components

**Machine-readable copy:** [bom/FuncGenPCB-BOM.csv](bom/FuncGenPCB-BOM.csv). Upload that file to DigiKey's BOM Manager.

**Source:** exported from `kicad-files/FuncGenPCB/FuncGenPCB.kicad_sch` with KiCad 10.0.6 on 2026-12-04. ICs and connectors have no MPN in the schematic, so their MPNs come from `kicad-files/FuncGenPCB-Mouser-BOM_v1`. Lines that share an MPN are merged, and leading spaces and manufacturer prefixes in the MPN fields are removed. Test points TP2–TP19 are copper pads, not parts, so they aren't listed.

**Totals:** 73 order lines, 151 placed parts. 32 parts go on the bottom side of the board (see [ASSEMBLY.md](ASSEMBLY.md#which-parts-go-on-the-bottom)).

**Order column:** the quantity to buy for one board, with spares for parts that are easy to lose or damage. For SMD resistors and capacitors it's the larger of quantity + 5 and 10. For ICs, transistors, diodes and the oscillator it's quantity + 1, because fine-pitch parts are easy to ruin while learning. Connectors, inductors and the relay are ordered at the exact quantity. For more than one board, multiply **Qty** by the number of boards, then add the spares.

| # | Designators | Qty | Order | Value | Manufacturer | MPN | Package | Notes |
| ---: | --- | ---: | ---: | --- | --- | --- | --- | --- |
| 1 | C1-C4,C17,C38,C39 | 7 | 12 | 1 µF | KEMET | `C0805C105K5RACTU` | 0805 |  |
| 2 | C5,C19 | 2 | 10 | 10 µF | Taiyo Yuden | `TMK212BBJ106MG-T` | 0805 |  |
| 3 | C6 | 1 | 10 | 22 µF | Murata | `GRM31CR71A226KE15L` | 1206 | Earlier sourcing note: stock found at LCSC (C91604) when Mouser was short. |
| 4 | C7,C8,C10 | 3 | 10 | 22 µF | Taiyo Yuden | `EMK316BB7226ML-T` | 1206 |  |
| 5 | C9 | 1 | 10 | 2.2 µF | Taiyo Yuden | `EMK107BB7225KA-T` | 0603 |  |
| 6 | C11-C13 | 3 | 10 | 10 µF | Taiyo Yuden | `EMK212BB7106MG-T` | 0805 |  |
| 7 | C14-C16 | 3 | 10 | 22 µF | TDK | `C2012X7S1A226M125AC` | 0805 | Earlier sourcing note: stock found at Newark (84Y5725). |
| 8 | C18 | 1 | 10 | 220 nF | Würth Elektronik | `885012206022` | 0603 |  |
| 9 | C20-C24,C33-C36,C40-C42,C48,C50,C52,C63,C53,C55,C57,C59,C62 | 21 | 26 | 100 nF | KEMET | `C0603C104K5RACTU` | 0603 |  |
| 10 | C25 | 1 | 10 | 100 nF | KYOCERA AVX | `08053C104KAT2A` | 0805 |  |
| 11 | C26,C27 | 2 | 10 | 1 µF | TDK | `C1608X5R1H105K080AB` | 0603 |  |
| 12 | C28-C31 | 4 | 10 | 4.7 µF | Samsung Electro-Mechanics | `CL31B475KBHNFNE` | 1206 |  |
| 13 | C32,C61 | 2 | 10 | 47 µF | TDK | `C5750X7R1V476M230KC` | 2220 | Schematic value field says "47"; part is 47 µF. Old Mouser sheet listed 35SVPD47M (electrolytic): superseded. |
| 14 | C37 | 1 | 10 | 100 nF | TDK | `C3216C0G1H104J160AA` | 1206 |  |
| 15 | C43 | 1 | 10 | 4.7 nF | KEMET | `C0603C472K5RACTU` | 0603 |  |
| 16 | C44 | 1 | 10 | 330 pF | Murata | `GRM1885C1H331JA01D` | 0603 |  |
| 17 | C45 | 1 | 10 | 27 nF | Murata | `GRM155R71A273KA01D` | 0402 |  |
| 18 | C46 | 1 | 10 | 10 µF | YAGEO | `CC0805KRX5R7BB106` | 0805 |  |
| 19 | C47 | 1 | 10 | 10 nF | KEMET | `C0603C103K5RACTU` | 0603 |  |
| 20 | C49,C51 | 2 | 10 | 100 pF | KEMET | `C0603C101J5GACTU` | 0603 |  |
| 21 | C54,C56,C58,C60 | 4 | 10 | 10 µF | TDK | `CGA4J1X7S1E106K125AE` | 0805 |  |
| 22 | C64 | 1 | 10 | 22 µF | TDK | `C3225X7R1E226M250AB` | 1210 | Schematic value field says "20uF"; the MPN is a 22 µF part. Old Mouser sheet listed EEH-ZC1H100R: superseded. |
| 23 | C65 | 1 | 10 | 22 µF | TDK | `C5750X7R1H226M250KB` | 2220 | Old Mouser sheet listed EEH-ZC1H100R: superseded by this MLCC. |
| 24 | R1,R34,R35 | 3 | 10 | 1k | YAGEO | `RC0603FR-071KL` | 0603 |  |
| 25 | R2,R11,R13-R15,R18,R38,R42 | 8 | 13 | 10k | YAGEO | `RC0805FR-0710KL` | 0805 |  |
| 26 | R3 | 1 | 10 | 1k | Vishay Dale | `RCA12061K00FKEAHP` | 1206 |  |
| 27 | R4 | 1 | 10 | 470 | Stackpole | `RMCP2010FT470R` | 2010 |  |
| 28 | R5,R19,R20,R28 | 4 | 10 | 100k | YAGEO | `RC0805FR-07100KL` | 0805 |  |
| 29 | R6 | 1 | 10 | 22k | YAGEO | `RC0805FR-0722KL` | 0805 |  |
| 30 | R7,R8,R21,R23,R25 | 5 | 10 | 4.7k | YAGEO | `RC0805FR-074K7L` | 0805 |  |
| 31 | R9 | 1 | 10 | 280k | YAGEO | `RC0402FR-13280KL` | 0402 |  |
| 32 | R10 | 1 | 10 | 52.3k | YAGEO | `RC0402FR-0752K3L` | 0402 |  |
| 33 | R12 | 1 | 10 | 0 | YAGEO | `RC0805JR-070RL` | 0805 |  |
| 34 | R16 | 1 | 10 | 196k | YAGEO | `RC0603FR-07196KL` | 0603 |  |
| 35 | R17 | 1 | 10 | 10k | YAGEO | `RC0402FR-0710KL` | 0402 |  |
| 36 | R22,R24,R26,R27,R29 | 5 | 10 | 1k | YAGEO | `RC0805FR-071KL` | 0805 |  |
| 37 | R30 | 1 | 10 | 249 | YAGEO | `RC0603FR-07249RL` | 0603 |  |
| 38 | R31 | 1 | 10 | 49.9 | YAGEO | `RC0603FR-0749R9L` | 0603 |  |
| 39 | R32 | 1 | 10 | 1M | YAGEO | `RT0805BRD071ML` | 0805 |  |
| 40 | R33 | 1 | 10 | 2k | Vishay Dale | `CRCW06032K00FKEA` | 0603 |  |
| 41 | R36 | 1 | 10 | 200 | YAGEO | `RC0603FR-07200RL` | 0603 |  |
| 42 | R37 | 1 | 10 | 49.9k | Vishay Dale | `CRCW060349K9FKEA` | 0603 |  |
| 43 | R39 | 1 | 10 | 100k | Vishay Dale | `CRCW0402100KFKED` | 0402 |  |
| 44 | R40 | 1 | 10 | 11.3k | YAGEO | `RC0603FR-0711K3L` | 0603 |  |
| 45 | R41 | 1 | 10 | 60.4k | Vishay Dale | `CRCW040260K4FKED` | 0402 |  |
| 46 | R43 | 1 | 10 | 1.21k | Vishay Dale | `CRCW12061K21FKEAHP` | 1206 |  |
| 47 | R44 | 1 | 10 | 150 | YAGEO | `RC0603FR-07150RL` | 0603 |  |
| 48 | R45 | 1 | 1 | 49.9 | Vishay Dale | `CPF349R900FKE14` | Axial THT | Through-hole, 3 W axial. Output series resistor. |
| 49 | D1 | 1 | 2 | Schottky diode | onsemi | `SSA36` | D_SMA |  |
| 50 | D2 | 1 | 2 | Switching diode | Vishay | `1N4148W-E3-08` | D_SOD-123 |  |
| 51 | J1,J7,J8 | 3 | 3 | 3-pin header | Adam Tech | `PH1-03-UA` | 1x03 2.54 mm |  |
| 52 | J2 | 1 | 1 | 5-pin header | Adam Tech | `PH1-05-UA` | 1x05 2.54 mm |  |
| 53 | J3,J10,J11,J12,J13,J14,J15,J16,J17,J18,J19 | 11 | 11 | 2-pin header | Adam Tech | `PH1-02-UA` | 1x02 2.54 mm |  |
| 54 | J4,J5 | 2 | 2 | 15-pin socket | Samtec | `SSW-115-01-T-S` | 1x15 2.54 mm | 15-pin sockets for the ESP32 DevKit (rows 25.4 mm apart). |
| 55 | J6 | 1 | 1 | USB-C receptacle (power only) | Amphenol ICC (FCI) | `10171746-00021LF` | AMPHENOL_10171746-00021LF |  |
| 56 | J9 | 1 | 1 | SMA jack | Amphenol RF | `132134` | SMA_Amphenol_132134_Vertical | SMA, vertical. A short SMA-to-panel-BNC pigtail goes to the front panel (see off-board parts). |
| 57 | K1 | 1 | 1 | DPDT relay, 5 V coil | Omron | `G6K-2F-TR DC5` | Relay_DPDT_Omron_G6K-2F | Gain relay, 5 V coil. |
| 58 | L1 | 1 | 1 | 2.2 µH | Pulse Electronics | `PA4332.222NLT` | IND_PA4332.222NLT_PUL |  |
| 59 | L2 | 1 | 1 | 4.7 µH | Coilcraft | `XGL4020-472MEC` | L_Coilcraft_XxL4020 | Coilcraft part; earlier sourcing note found it at Newark. Coilcraft also sells direct. |
| 60 | L4 | 1 | 1 | 10 µH | TDK | `VLS6045EX-100M` | L_TDK_VLS6045EX_VLS6045AF |  |
| 61 | Q1,Q2 | 2 | 3 | P-channel MOSFET | STMicroelectronics | `STL6P3LLH6` | POWERFLAT_3P3X3P3_STM |  |
| 62 | Q3 | 1 | 2 | NPN transistor | onsemi | `MMBT3904LT1G` | SOT-23 |  |
| 63 | U1 | 1 | 2 | USB-PD sink controller | STMicroelectronics | `STUSB4500QTR` | QFN-24-1EP_4x4mm_P0.5mm_EP2.7x2.7mm |  |
| 64 | U2 | 1 | 2 | Buck, 5 V | Texas Instruments | `TPS62163DSGT` | Texas_DSG0008A_WSON-8-1EP_2x2mm_P0.5mm_EP0.9x1.6mm_ThermalVias |  |
| 65 | U3 | 1 | 2 | Inverter, -5 V | Texas Instruments | `TPS63710DRRR` | WSON-12-1EP_3x3mm_P0.5mm_EP1.5x2.5mm |  |
| 66 | U4 | 1 | 2 | Boost, +25 V | Texas Instruments | `TPS55340RTET` | RTE0016C |  |
| 67 | U6 | 1 | 2 | Digital pot, 10k | Microchip Technology | `MCP41010-I/SN` | SOIC-8_3.9x4.9mm_P1.27mm |  |
| 68 | U7,U13 | 2 | 3 | Quad buffer | Texas Instruments | `SN74AHCT125DR` | SOIC-14_3.9x8.7mm_P1.27mm |  |
| 69 | U8,U10 | 2 | 3 | Op amp | Texas Instruments | `OPA810IDR` | SOIC-8_3.9x4.9mm_P1.27mm |  |
| 70 | U9 | 1 | 2 | 16-bit dual DAC | Texas Instruments | `DAC80502DRXT` | Texas_DRX_WSON-10_2.5x2.5mm_P0.5mm |  |
| 71 | U11 | 1 | 2 | Current-feedback amp | Texas Instruments | `THS3091DDAR` | DDA0008B |  |
| 72 | U12 | 1 | 2 | DDS waveform generator | Analog Devices | `AD9833BRMZ` | MSOP-10_3x3mm_P0.5mm | Earlier sourcing note: stock found at Newark (54AK0020). |
| 73 | Y1 | 1 | 2 | 25 MHz oscillator | ECS Inc. | `ECS-2520MVLC-250-BN-TR` | Oscillator_SMD_ECS_2520MV-xxx-xx-4Pin_2.5x2.0mm |  |

Values to watch:

- **C61** and **C64**: the schematic's value fields are wrong (`47` and `20uF`). The MPNs are correct, so order by MPN. This is tracked as [P4](OPEN-ITEMS.md#pcb-files).
- **C61, C64, C65**: the old Mouser sheet lists electrolytic capacitors for these. The board's footprints are MLCC pads (2220 and 1210), so electrolytics won't fit. Use the MLCCs above.
- **R45** is the only through-hole resistor. It is rated 3 W because the 50 Ω source resistor can dissipate up to about 2 W with a sustained 10 V output.

## Off-board parts

These aren't on the PCB. Part numbers are given only where the project chose a specific part. Everything else is a generic item: buy whatever matches the description.

| Qty | Item | Used for | Notes |
| ---: | --- | --- | --- |
| 1 | **ESP32 DevKit V1, 30-pin, ESP-WROOM-32** | Plugs into J4/J5 on the FuncGenPCB and runs `FuncGenControl` | The board tested is an ELEGOO ESP-WROOM-32 with USB-C. The two header rows must be 25.4 mm (1.0 in) apart and the pinout must match [Bench-Guide.md §2](../funcgen-pcb-firmware/Bench-Guide.md). Some 30-pin boards swap pins, so check before ordering a different brand. |
| 1 | **3.5" ESP32-32E display, model E32R35T** (LCDwiki/Hosyond, ST7796 + XPT2046 resistive touch) | Touchscreen and Wi-Fi control panel, runs the `src/` firmware | Buy the **E32R35T**. The E32N35T has no touch controller. |
| 7 | 2.54 mm jumper shunt, 2 position (for example Sullins `SPC02SYAN`) | J3, J10, J11, J12, J17, J18, J19 | Buy a few extra. |
| 3 | Female-to-female jumper wire, 2.54 mm, about 20 cm | UART link between the boards | See [FUNCGEN-LINK.md](../FUNCGEN-LINK.md#wiring). The E32R35T's P3/P4 headers are 1.25 mm pitch: use the 4-pin cables that come with the display, or 1.25 mm-to-Dupont cables. |
| 1 | SMA male to BNC female bulkhead (panel-mount) pigtail, 50 Ω, about 10–15 cm | J9 to the front-panel output | J9 is SMA. See [H9](OPEN-ITEMS.md#hardware-circuit-and-bring-up). |
| 1 | USB-C PD charger with a fixed **12 V** output profile (PDO), 30 W or more | Powers the FuncGenPCB through J6 | Check the charger label lists 12 V. Many list only 5/9/15/20 V. Untested: see [H3](OPEN-ITEMS.md#hardware-circuit-and-bring-up). |
| 1 | Bench power supply, 12 V with current limit | First power-up and bring-up, through J3 pin 2 | Needed until H3 is closed. |
| 2 | USB cables (data-capable) | Programming both ESP32s. The touchscreen also runs from USB power. | Match the connector on your DevKit (USB-C or micro-USB). Some cables carry power only and won't program. |
| 3 | 10 kΩ linear panel potentiometer (suggested: Bourns `PDB241-GTR02-103B0`) and knobs | J1, J7, J8 | **Optional.** Not read by the current firmware ([H6](OPEN-ITEMS.md#hardware-circuit-and-bring-up)). |
| 4 | Momentary pushbutton, panel-mount, normally open | J13–J16 | **Optional.** Same as above. |

## Enclosure materials

| Qty | Item | Notes |
| ---: | --- | --- |
| ~100 g | PLA or PETG filament | The meshes are 56 cm³ (tray) and 19 cm³ (lid), about 93 g of PLA if printed solid. Both are mostly 2.4–2.5 mm walls, so they print close to solid. PETG handles the warm regulators better. |
| 4 | M3 heat-set inserts, about 5 mm OD × 4–6 mm long | Pressed into the tray's corner bosses. The boss holes are 4.0 mm across and 7 mm deep. |
| 4 | M3 × 8 mm screws | Lid to tray, through the lid's 3.4 mm holes into the inserts. |

The current enclosure files don't fit the current electronics. See [ENCLOSURE.md](ENCLOSURE.md) and [E1/E2](OPEN-ITEMS.md#enclosure).

## Tools and consumables

| Item | Why |
| --- | --- |
| Solder paste stencil for the top and bottom of the board | The board has 0.5 mm-pitch QFN, WSON and MSOP parts with exposed pads. Order the stencil with the PCB ([PCB-ORDERING.md](PCB-ORDERING.md)). |
| Leaded or lead-free solder paste (Type 4 for 0.5 mm pitch) and flux | Reflow and touch-up |
| Hot plate or reflow oven, and a hot-air station | Reflow the top side, and hot air for the bottom side and for rework |
| Fine-tip soldering iron and 0.5 mm solder wire | Through-hole parts and touch-up |
| Tweezers, magnifier or microscope, isopropyl alcohol, flux remover | Placement and inspection |
| Multimeter | Rail checks before and after power-up |
| Oscilloscope with 10× probes | Bring-up ([NEXT-STEPS.md](../funcgen-pcb-firmware/NEXT-STEPS.md)). Testing used a Rigol DS1102Z-E. |
| 3D printer (at least 110 × 75 mm bed) | Enclosure |

## Cost

Not yet recorded ([B3](OPEN-ITEMS.md#parts-and-bom)). After building the DigiKey cart, write the date, the board count and the subtotal here, along with the PCB, stencil and shipping cost.

| Date | Boards | DigiKey parts | PCB + stencil | Off-board parts | Total |
| --- | ---: | ---: | ---: | ---: | ---: |
| | | | | | |
