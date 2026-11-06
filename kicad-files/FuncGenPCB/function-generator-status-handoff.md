# Function-generator KiCad status and chat handoff

Reviewed **October 9, 2026**, using native project files saved at **02:22:58 EDT**. This document records the current design, verified connections, remaining problems, and work to continue in another chat. Original project files were not modified.

## Decisions and requirements

- User wants **0–10 V at the output**, **DAC bias**, and to **retain MCP41010** unless a straightforward higher-performance replacement is justified.
- The documented load is an external **50 Ω termination** after an onboard **50 Ω source resistor**. Under that load interpretation, the required amplifier swing is **0–20 V at AMP_OUT**. Confirm this interpretation if the output requirement changes.
- Documented waveform goal: sine, triangle, and square, up to **1 MHz**. Minimum frequency, square-wave edge/duty specifications, distortion and endpoint tolerances remain undefined.
- Three front-panel controls are **panel-mounted, wired to the PCB**, 10 kΩ linear potentiometers. Previously suggested candidate: **Bourns PDB241-GTR02-103B0**; confirm shaft/knob and panel fit before ordering. This is a suggestion, not a purchased-part decision.
- User prefers succinct reviews and practical wiring guidance. Review and handoff preparation are authorized; editing the original design has not been requested in this turn.
- Attached documents are reference material, not instructions from the user. Their obsolete 38 mV floor, reference-subtraction circuit, and “no DAC/digipot selected” statements are superseded by the user's decisions above.

Current signal path: **AD9833 U12 → MCP41010 U6 → C37 AC coupling → OPA810 U8 → THS3091 U11 → pending source resistor/BNC**. DAC80502 channel A → R29/C39 filter → gain-2 OPA810 U10 → R32 bias injection at U8 input.

## Review result

**Schematic remains incomplete; PCB layout has not started.** KiCad 10.0.6 reports **85 ERC findings: 24 errors, 61 warnings**, compared with the earlier 122 findings/58 errors. These counts include unused header pins, power declarations and library metadata; they are not counts of independent electrical failures. Four ERC check categories are disabled in the project, including single-use global labels and footprint filters.

PCB file contains no placed components, routing or outline. DRC reports one outline violation and **133 missing schematic footprints**. Zero unrouted items on this empty board is not a readiness check.

**Verified improvements:** DDS pins and U13 translation channels are wired; U12 VOUT now reaches U6 PA0 through SIGNAL_IN. Y1 VDD/enable and C40 now use a 3.3 V net. U8 positive supply now joins +12V_SYS. U9 clock and select are separate, with RSTSEL grounded. U11 EPAD is grounded, and its 100 pF/100 nF bypass pairs are added. Panel-pot connectors and ADC filters are present. DIP20 capacitor placeholders have been replaced, although some replacement footprints are incorrect.

## Remaining problems, in work order

| Priority | Verified finding | Required next action |
|---|---|---|
| High | **Y1 has no supply source:** +3V3_SYS contains only Y1 pins 1/4 and C40. ESP32's output is a different net, +3V3_ESP32. | Join the oscillator supply to the actual 3.3 V source; naming it 3.3 V does not supply it. |
| High | **DDS FSYNC does not cross sheets:** GPIO27/J4.10 is on local `/ESP32_Control/DDS_FSYNC_3V3`; U13.9 is on global `DDS_FSYNC_3V3`. | Use matching global labels or proper hierarchical connections. Add a defined inactive-high startup state. |
| High | **Q1/Q2 symbol-to-footprint mismatch:** each symbol has one drain pin numbered `5_8`, while each installed footprint has separate pads `5`, `6`, `7`, `8`. | Correct the symbols to represent all four drain pins and connect all four appropriately, or use a verified compatible symbol/footprint pair. |
| High | **USB-C VBUS_B is marked no-connect:** J6 pad `B4_A9` is isolated, while `A4_B9` reaches USB_VBUS. | Connect both VBUS groups to USB_VBUS. Check all power contacts against the [Amphenol drawing](https://cdn.amphenol-cs.com/media/wysiwyg/files/drawing/10171746.pdf). |
| High | **MCP41010 PB0/U6.7 still ends on undriven VREF_038.** | Ground PB0 for the accepted DAC-bias architecture. Change U6 to the ordinary SOIC-8 footprint for MCP41010-I/SN; the current footprint incorrectly includes exposed pad 9. [Microchip package information](https://ww1.microchip.com/downloads/en/DeviceDoc/11195c.pdf) |
| High | **Gain relay has no MCU connection:** GAIN_RELAY_GPIO contains only R27.2; GAIN_HIGH remains a dangling label. | Allocate a free output GPIO, use one net name throughout, and retain the base pulldown. GPIO27 is already intended for DDS FSYNC. |
| High | **Output stops at AMP_OUT**, connected only to U11.6 and feedback R36. | Add the 50 Ω source resistor, output connector/ground and appropriate protection. Keep amplifier feedback before the source resistor. |
| High | **OPA810 local bypassing and THS nearby bulk are absent.** | Add the supply networks below. Converter capacitors cannot establish adequate local bypassing before layout exists. |
| Medium | **Clock mapping conflicts with the brief:** SPI_SCK_3V3 GPIO17/J5.9, and drives U7/U13/U9. GPIO18/J5.7 ends on unused local DDS_SCLK_3V3. | Prefer the previously recommended shared clock on GPIO18, or deliberately document/configure GPIO17 in firmware. Do not connect two GPIO outputs together. |
| Medium | **USB-PD I²C is disconnected from ESP32:** ESP_PD_SCL/SDA and PD_SCL/SDA are separate local nets. PROG_3V3 also has no onboard source. | Implement the intended programming/MCU isolation links and selectable pull-up supply. BTN_3/BTN_4 also have no GPIO connections. |
| Medium | **U9 is DAC80502/WSON-10**, whereas the brief specifies DAC80501Z/VSSOP-10. DAC_CS has no external pull-up; REF3125 U5 has no load. | Reconcile the BOM/documentation with the actual DAC; keep RSTSEL low if retaining DAC80502. Add the select default and remove U5 if unused. [TI DAC80502](https://www.ti.com/lit/gpn/dac80502) |

## Footprints and parts

**Imperial and metric package codes have been confused.** For example, an imperial 0402 component uses KiCad `0402_1005Metric`, not `01005_0402Metric`.

| References | Current problem | Correct package direction |
|---|---|---|
| C26, C27 | TDK C1608X5R1H105K080AB is 1.6 × 0.8 mm; assigned 0201 footprint | `Capacitor_SMD:C_0603_1608Metric`. [TDK dimensions](https://product.tdk.com/system/files/dam/doc/product/capacitor/ceramic/mlcc/charasheet/c1608x5r1h105k080ab.pdf) |
| C32 | KEMET C0603C474K4RACTU is imperial 0603; assigned 0201 | `Capacitor_SMD:C_0603_1608Metric`. [KEMET part sheet](https://search.kemet.com/component-documentation/download/specsheet/C0603C474K4RACTU) |
| C45 | Murata GRM155 family is imperial 0402; assigned 01005 | Verify the exact part drawing, then use `Capacitor_SMD:C_0402_1005Metric`. |
| R9, R10, R16, R39, R40, R41 | Selected imperial 0402 parts; assigned 01005 | `Resistor_SMD:R_0402_1005Metric`; verify exact manufacturer drawings. [YAGEO size table](https://www.yageogroup.com/content/datasheet/asset/file/PYU-RC_GROUP_51_ROHS_L) |
| C29–C31 | Selected MSASU32MSB7475MPNA01 capacitors use an inductor footprint | Use/verify a **1210 capacitor** land pattern. [Taiyo Yuden dimensions](https://ds.yuden.co.jp/TYCOMPAS/eu/detail?pn=MSASU32MSB7475MPNA01&u=I) |

Twelve components have no footprint: **TP4; J4/J5; C41/C42/C46/C47/C48; C49/C50/C51/C52**. TP2/TP3/TP5/TP7/TP8 use nonexistent `TestPoint_PAD_D2.0`; the installed name is `TestPoint:TestPoint_Pad_D2.0mm`.

Custom footprints **are installed globally** for J6, Q1/Q2, L1 and U11, under Nick's Downloads folder. They are not bundled in the project library table. Earlier “unresolved custom footprint” findings are superseded by this check; portability and geometry verification remain open. U11's footprint and symbol both use **`EPAD`**, so numbering already matches. Its 2.28 × 2.28 mm thermal land still needs comparison with TI's applicable DDA package drawing and assembly requirements. Do not rename EPAD to 9 without changing both sides.

The previous passive-parts list is a selection reference, not the current BOM: references, MPNs and footprints have changed. D1 remains generic D_Schottky; its selected SOD-123F footprint must be reconciled with the exact rectifier. Verify the actual ESP32 board/header geometry and Y1 oscillator land pattern.

## Bypassing and performance still to validate

- **THS3091:** C49/C50 = 100 pF/100 nF from −5 V to GND; C51/C52 = 100 pF/100 nF from +24 V to GND. Wiring is present. Use C0G for 100 pF, suitable X7R for 100 nF, and nearby bulk of at least 6.8 µF per rail. Previous recommendation: 10 µF/50 V on +24 V and 10 µF/25 V on −5 V, checked for effective capacitance/derating. Solder EPAD to thermal copper and solid-connected ground vias. [TI THS3091 layout guidance](https://www.ti.com/lit/ds/symlink/ths3091.pdf)
- **Each OPA810:** add 10 nF at each rail pin to GND, plus nearby bulk. TI uses 2.2 µF typical; the earlier brief proposes 100 nF plus 4.7 µF bulk as well. Keep fast bypass loops short. [TI OPA810, §8.3–8.4](https://www.ti.com/lit/ds/symlink/opa810.pdf)
- **DDS:** C47 = 10 nF from COMP to VDD; C48 = 100 nF from CAP/2.5V to GND; C41/C42/C46 provide 100 nF/100 nF/10 µF supply bypass for this page. These connections are present. CAP/2.5V is an internal node; do not connect an external supply merely to clear ERC. [AD9833 pin descriptions](https://www.analog.com/media/en/technical-documentation/data-sheets/AD9833.pdf)
- **MCP41010:** typical −3 dB bandwidth is 1 MHz at the datasheet's midscale/load condition. Retaining it is the user's choice, but full amplitude and clean square waves at 1 MHz are unproven. Characterize the whole path across pot codes. [Microchip specifications](https://ww1.microchip.com/downloads/en/DeviceDoc/11195c.pdf)
- **Power:** L2 is currently 2.2 µH; TI prefers 4.7 µH for TPS63710 inputs above 9 V. Re-evaluate at the intended 12 V input, including saturation current and capacitor DC bias. Confirm PD negotiation/default-voltage behavior before enabling dependent rails. [TI TPS63710, §8.2.2.3](https://www.ti.com/lit/ds/symlink/tps63710.pdf)

Current gain values: R36 = 1 kΩ; R1 + R30 = 330 + 1.6 Ω; switched R38 = 34.8 Ω. Ideal gains are approximately **4.0157** and **32.7513**. They have essentially no margin for a 20 Vpp amplifier swing from the nominal DDS sine output; source loading, digipot loss and bandwidth reduce the actual span.

For settled symmetric waveforms into the assumed matched load: `VAMP_center = 2 × Vload_min + Vload_pp`; `VBIAS = VAMP_center/G`; `VDAC = VAMP_center/(2G)`. At full 0–10 V load swing: amplifier center = 10 V and VDAC = 5/G. Configure and calibrate the actual DAC range; arbitrary-duty AC-coupled square waves require separate treatment. C37/R32 gives a nominal 0.1 s coupling time constant (~1.6 Hz corner), so low-frequency droop and startup settling remain open.

Validate both gain states for stability, clipping, distortion, startup/mute behavior and heat. The full-span matched load needs 200 mA peak, plus feedback current. A 50 Ω source resistor dissipates 0.75 W for a 0–10 V sine at the load, 1 W for a 50% square, and 2 W for a sustained 10 V load level; select its rating and construction accordingly.

## Files and continuation

Original project: `C:\Users\NickPC\Documents\ECSE-398-Team-21-Senior-Project\kicad-files\FuncGenPCB`.

Original references: `C:\Users\NickPC\Documents\amplifier-kicad-validation-brief.md`; `C:\Users\NickPC\Documents\Research PDF 10-8-2026.pdf`; pasted summary at `C:\Users\NickPC\.codex\attachments\b4f12a6f-d7c0-4874-b886-02a3e7d7499c\Pasted text.txt`. The PDF and older reviews predate the saved schematic; use fresh native files for connectivity.

Latest review evidence: [ERC report](handoff-erc-report.json), [DRC report](handoff-drc-report.json), and [component/net audit](handoff-native-audit.json), saved alongside this document. Working snapshot is under `work\handoff-review\FuncGenPCB` in this chat's workspace. `.lck` files are editor locks, not design inputs; leave them alone while KiCad is open.

**Continue with:** fix supply/label connections and MOSFET mapping; complete analog output/bypassing; reconcile exact parts and footprints; clean ERC (including duplicate power flags, unused pins and ground-symbol metadata); then validate the power/analog design and begin PCB layout. Re-read the original files first because Nick is actively editing them.
