# Function generator: wiring and footprint review

Reviewed October 24, 2026 from the saved KiCad files, using KiCad 10.0.6 netlist export and ERC. Original project files were not edited. The handoff was used as historical reference; present connectivity takes precedence. User confirmed ELEGOO ESP32 DevKit V1 with ESP32-WROOM-32 and a panel-mounted BNC connected by short coax.

## Resolve these electrical issues first

1. **GPIO27 is on a 5 V output net.** J4.10 presently joins `DDS_FSYNC_5V`, U13.8, and U12.8. U13.9 is alone on `DDS_FSYNC_3V3`. Change the MCU-side global label to `DDS_FSYNC_3V3`; keep U13.8 and U12.8 on `DDS_FSYNC_5V`. This restores the translator between the ESP32 and DDS. Add 10 kΩ from the 3.3 V FSYNC net to `+3V3_ESP32`.
2. **THS3091 feedback is absent.** `THS_FB` contains only U11.2; `AMP_OUT` contains only U11.6. R36 is now 200 Ω from the noninverting input to ground, not an output-feedback resistor. Complete the intended feedback network before testing. The THS3091 is a current-feedback amplifier: choose its feedback resistance from the manufacturer's guidance for the intended gain, supply and load, then validate stability. Do not replace the missing network with a direct unity-gain wire.
3. **THS supply/bypass nets disagree.** U11.7 is on `+25V_ANALOG`, but C51/C52 remain on an otherwise isolated `+24V_ANALOG`. Move their supply connection to the actual positive rail. U11.4 is now grounded; C49/C50 remain on −5 V and therefore are not bypassing U11's negative supply. Resolve the intended single-supply versus split-supply architecture before changing these capacitors. A 0/+25 V THS stage needs an input-common-mode/output-swing review for the previous 0–10 V loaded-output target; this part is not rail-to-rail.
4. **Gain relay is unconnected to the MCU.** `GAIN_RELAY_GPIO` contains only R27.2. Use GPIO33 as below.
5. **PD I²C still stops at each sheet.** ESP_PD_SCL/SDA and PD_SCL/SDA are different local nets. Join the intended buses using global labels or hierarchical pins, including any desired programmer-isolation links. R7/R8 pull up to `PROG_3V3`, currently connected only to the programming header. Provide a deliberate 3.3 V pull-up supply for normal operation; avoid directly paralleling independent programmer and board supplies.

TI sources: [THS3091 datasheet](https://www.ti.com/lit/ds/symlink/ths3091.pdf), [AHCT125 datasheet](https://www.ti.com/lit/ds/symlink/sn74ahct125.pdf).

## ESP32 allocation

Header pin numbers below are **the existing J4/J5 schematic numbers**, not ESP32 chip/module pad numbers. Electrical allocations are ready to use. Compare the physical ELEGOO board labels and measure the socket row spacing before PCB placement: an accessible manufacturer mechanical drawing was not obtained in this review.

| J4 pin | Board signal | Target use | Action |
|---|---|---|---|
| 1 | EN | Board reset | Leave external connection unused unless adding reset control |
| 2 | GPIO36 / VP | BTN_3 | Connect existing BTN_3 network here |
| 3 | GPIO39 / VN | BTN_4 | Connect existing BTN_4 network here |
| 4 | GPIO34 | POT_1_ADC | Keep |
| 5 | GPIO35 | POT_2_ADC | Keep |
| 6 | GPIO32 | POT_3_ADC | Keep |
| 7 | GPIO33 | GAIN_RELAY_GPIO | Add global label and wire |
| 8 | GPIO25 | POT_CS_3V3 | Keep; R18 provides pull-up |
| 9 | GPIO26 | DAC_CS_3V3 | Keep; add 10 kΩ pull-up to 3.3 V |
| 10 | GPIO27 | DDS_FSYNC_3V3 | Correct the current 5 V label; add 10 kΩ pull-up |
| 11 | GPIO14 | BTN_2 | Keep |
| 12 | GPIO12 | Reserved | Boot strap; leave unused |
| 13 | GPIO13 | BTN_1 | Keep |
| 14 | GND | Ground | Keep |
| 15 | VIN | +5V_SYS | Keep; verify board USB/external-5-V power isolation before simultaneous use |

| J5 pin | Board signal | Target use | Action |
|---|---|---|---|
| 1 | GPIO23 | SPI_MOSI_3V3 | Keep |
| 2 | GPIO22 | PD_SCL | Join across sheets through the intended interface |
| 3 | GPIO1 / TX0 | Programming/logging | Reserve |
| 4 | GPIO3 / RX0 | Programming/logging | Reserve |
| 5 | GPIO21 | PD_SDA | Join across sheets through the intended interface |
| 6 | GPIO19 | Future SPI MISO | Reserve; current three devices need no MISO |
| 7 | GPIO18 | SPI_SCK_3V3 | Replace unused local DDS_SCLK_3V3 with this shared clock |
| 8 | GPIO5 | Reserved | Boot strap; leave unused |
| 9 | GPIO17 / TX2 | Spare output | Remove present SPI_SCK_3V3 connection |
| 10 | GPIO16 / RX2 | Spare output | Available with the confirmed WROOM board |
| 11 | GPIO4 | Spare I/O | Available |
| 12 | GPIO2 | Reserved | Boot strap/onboard LED |
| 13 | GPIO15 | Reserved | Boot strap |
| 14 | GND | Ground | Connect to GND; currently unconnected |
| 15 | 3V3 | +3V3_ESP32 | Keep; oscillator supply is now connected correctly |

GPIO34–39 are input-only and lack internal pull-ups/pull-downs. BTN_3/BTN_4 already have external 10 kΩ pull-ups and 100 nF capacitors, so GPIO36/GPIO39 are suitable here. All three potentiometer inputs remain on ADC1. Source: [Espressif GPIO documentation](https://docs.espressif.com/projects/esp-idf/en/v5.1/esp32/api-reference/peripherals/gpio.html).

### Add the relay control in KiCad

1. Open ESP32Cont, remove any no-connect marker at J4 pin 7, and draw a short wire from GPIO33.
2. Place a **global** label `GAIN_RELAY_GPIO` on that wire. It must exactly match the label at R27.2 in AnalogOut.
3. Keep R27 = 1 kΩ in series with Q3 base, R19 = 100 kΩ from base to ground, Q3 emitter to ground, and the existing coil flyback diode. The MCU drives the transistor, not the coil directly.
4. Initialize GPIO33 low during startup. Low de-energizes the coil; high energizes it.
5. With the present contact wiring, **de-energized selects the NC high-gain path; energized selects the NO attenuated/low-gain path**. Name the firmware states accordingly. If you want low gain at reset, swap the contact-path design deliberately; merely changing software cannot change the reset default.
6. Avoid switching ranges during an active waveform without controlling the resulting output transient. Verify both settled ranges after the analog stage is completed.

## Shared SPI; no ADGS multiplexer required

The [ADGS1408/1409](https://www.analog.com/en/products/ADGS1408.html) is an **analog multiplexer controlled by SPI**. It does not provide the missing SPI chip-select connections.

Use GPIO18 for shared SCLK and GPIO23 for shared MOSI. Keep independent select lines GPIO25/26/27. Existing U7 translates the MCP41010 signals; U13 translates the DDS signals. DAC80502 accepts the present 3.3 V digital signals directly while powered at 5 V.

| Device | Select | Data/clock path | Suggested initial transaction configuration |
|---|---|---|---|
| MCP41010 U6 | GPIO25 → U7.9 → U7.8 → U6.1 | MOSI U7.5→6→U6.3; SCLK U7.2→3→U6.2 | Mode 0, 16 clocks, MSB first |
| DAC80502 U9 | GPIO26 → U9.7 | MOSI→U9.8; SCLK→U9.6 | Mode 2, 24 clocks, MSB first |
| AD9833 U12 | GPIO27 → U13.9 → U13.8 → U12.8 | MOSI U13.5→6→U12.6; SCLK U13.2→3→U12.7 | Mode 2, 16-clock words, MSB first |

Start conservatively at 1 MHz SPI clock for bring-up, separate from the output waveform frequency. Set all selects high before configuring/changing the bus clock mode; establish the correct idle clock level before asserting a select. Configure mode per device transaction. Do not join GPIO17 and GPIO18 together. DDS MCLK comes from the oscillator and is separate from SPI SCLK.

Sources: [Microchip MCP41XXX](https://ww1.microchip.com/downloads/en/DeviceDoc/11195c.pdf), [TI DAC80502](https://www.ti.com/lit/gpn/dac80502), [ADI AD9833](https://www.analog.com/media/en/technical-documentation/data-sheets/ad9833.pdf).

## Panel BNC walkthrough

Assumption retained from the handoff: the target is 0–10 V **across an external 50 Ω load**, with an onboard 50 Ω source resistor. If the intended load is high impedance, the amplitude calibration and resistor dissipation change.

```text
THS3091 pin 6 / AMP_OUT ── source resistor ≈50 Ω ── OUT_BNC ── coax center ── BNC center
                       │
                       └── intended feedback network to THS_FB

PCB GND ───────────────────────────────────────── coax shield ── BNC shell
```

1. Complete the THS feedback network first. Feedback is sensed at AMP_OUT, before the source resistor.
2. In AnalogOut, place a new resistor after AMP_OUT. Use a new reference; **R31 is already the 49.9 Ω resistor at the OPA810 output and is not the BNC source resistor**.
3. Set the new source resistance to 49.9 Ω or 50 Ω and label its far end `OUT_BNC`.
4. Add a two-contact PCB cable connection: pin 1 `OUT_BNC`, pin 2 GND. For direct soldered coax, choose solder-pad/hole sizes for the actual center conductor and shield, and provide cable strain relief. A suitable coax connector is another option if serviceability is preferred.
5. Connect the short 50 Ω coax center to pin 1 and its shield to pin 2. Keep the exposed shield/center length short at the PCB.
6. At the panel, connect the coax center to the BNC center terminal and the shield to the BNC shell terminal. Choose a **50 Ω female panel/bulkhead BNC** compatible with the enclosure thickness and cable termination.
7. If you draw the physical BNC separately in the schematic, mark that panel part as excluded from the PCB; include it in the BOM. The PCB cable landing still needs a footprint. A panel BNC does not need a PCB-mounted BNC footprint.
8. Do not add a second 50 Ω shunt termination onboard unless you intentionally redesign the loading. The source resistor and external termination already form the intended divider.

Under the assumed load, AMP_OUT must swing approximately 0–20 V. The source resistor dissipates 0.75 W for a full-span sine, 1 W for a 50%-duty square, and 2 W at a sustained 10 V load level. Select a low-inductance resistor with thermal margin (for example, a suitably derated 3–5 W part), or two 100 Ω, 2 W resistors in parallel for nominal 50 Ω/4 W total. Final footprints must follow the chosen parts. Connector protection and an output short-circuit strategy still require design; neither is established by adding the BNC.

## Footprint corrections

There are 145 physical schematic components in the exported netlist. Twelve have no assignment; five assigned names do not resolve. A name resolving and pin numbers matching does not certify mechanical geometry, electrical rating, or assembly suitability.

### Twelve blank assignments

| References | Assignment/action |
|---|---|
| TP4 | `TestPoint:TestPoint_Pad_D2.0mm` |
| J4, J5 | `Connector_PinSocket_2.54mm:PinSocket_1x15_P2.54mm_Vertical` for removable board sockets; verify actual socket drill requirement, row spacing, pin-1 orientation and board clearance |
| C41, C42, C48 | Candidate `Capacitor_SMD:C_0603_1608Metric`; select 100 nF X7R, ≥16 V parts in that package |
| C47 | Candidate `Capacitor_SMD:C_0603_1608Metric`; select 10 nF part, ≥16 V |
| C46 | Candidate `Capacitor_SMD:C_0805_2012Metric`; select 10 µF X7R, ≥16 V with adequate effective capacitance at 5 V |
| C49, C51 | Candidate `Capacitor_SMD:C_0603_1608Metric`; select 100 pF C0G, 50 V; first reconcile the THS supply wiring |
| C50, C52 | Candidate `Capacitor_SMD:C_0603_1608Metric`; select 100 nF X7R, 50 V; first reconcile the THS supply wiring |

Capacitor package entries above are selection targets, not a completed manufacturer BOM.

### Assigned footprints that need action

| References | Finding and correction |
|---|---|
| TP2, TP3, TP5, TP7, TP8 | Replace nonexistent `TestPoint:TestPoint_PAD_D2.0` with `TestPoint:TestPoint_Pad_D2.0mm`. |
| R9, R10, R39, R41 | These 0402 resistors currently use **capacitor** footprints. Change to `Resistor_SMD:R_0402_1005Metric`. |
| U6 | MCP41010 has no exposed pad in its SOIC-8 version. If ordering the /SN package, use `Package_SO:SOIC-8_3.9x4.9mm_P1.27mm`; current footprint includes pad 9. Record the full ordering code. |
| Q1, Q2 | Symbol drain pin `5_8` does not match footprint pads `5`, `6`, `7`, `8`. Correct the symbol to include all four actual drain pins, connected together to the intended net; recheck against the device pinout before board update. |
| Y1 | Assigned generic crystal footprint is not yet verified against ECS-2520MVLC. The installed `Oscillator:Oscillator_SMD_ECS_2520MV-xxx-xx-4Pin_2.5x2.0mm` is a candidate, but compare LC land dimensions and orientation with the [actual LC datasheet](https://ecsxtal.com/store/pdf/ECS-2520MVLC.pdf). The current symbol's datasheet field points to the non-LC part. |
| D1 | MPN is now FSV360FP. Compare the generic SOD-123F land pattern with the [onsemi SOD-123EP drawing](https://www.onsemi.com/pdf/datasheet/fsv360fp-d.pdf), including the larger cathode land. Package aliases alone do not establish a match. |
| U11 | Symbol and footprint both use `EPAD`, so pad naming matches. The custom 2.28 × 2.28 mm thermal land, lead lands and paste pattern still require comparison with the applicable TI DDA drawing. Include the required thermal copper/vias in PCB design. |
| SW1–SW4 | Footprint has a numbered shield pad `SH` absent from the generic switch symbol. Decide its intended shell connection and represent it if electrical; confirm the exact KMS2 switch part. |
| C61 | 35SVPD47M is polarized, but the symbol is `Device:C`. Use a polarized symbol, preserve pin 1 to +25 V and pin 2 to GND. Its assigned 10 × 12.6 mm package agrees with the manufacturer's body size; still verify lands. [Panasonic catalog](https://industrial.panasonic.com/cdbs/www-data/pdf/AAB8000/AAB8000C181.pdf). |

C26/C27, C32, C45, R16/R40 now have package names consistent with their current MPN size families. C29–C31 were changed to Murata GRM31CC71H475KA12L, so the current 1206 direction supersedes the handoff's old 1210 advice. These improvements should not be reverted to the older part selections.

The USB-C connector's two VBUS groups are now connected, and its symbol/footprint pad names match. Custom libraries for J6, Q1/Q2, L1 and U11 still point into Downloads. Bundle verified copies in the existing project library before sharing or fabrication so the design does not depend on another computer's global library table.

### KiCad cleanup procedure

1. Use Edit Symbol Fields to review Reference, Value, Footprint, MPN and voltage/power ratings together. Assign the exact footprint identifiers above only after part selection where noted.
2. Clear invalid footprint contents from GND power symbols; the current ERC lists 40 such warnings. Power symbols are not physical components and should not receive physical footprints.
3. Correct the Q1/Q2 symbol pin mapping and inspect the other custom pad mappings before updating the PCB.
4. Re-enable the disabled single-use-global-label and footprint-filter checks. Single-use global labels are particularly useful for catching the disconnected control/rail labels here.
5. Run ERC, then Update PCB from Schematic. Check for missing symbol pins or unmatched footprint pads. Inspect component orientation and connector fit before routing.

Current ERC: **2 errors, 65 warnings**. The errors are U11's undriven feedback input and connected power-output flags. The low error count does not validate the analog design; several relevant checks are disabled and generic header pins cannot enforce ESP32 voltage limits.

## Remaining design decisions

- Complete the intended THS gain/feedback and supply configuration; no stability or output-range signoff is possible for the present open-loop schematic.
- U6 PB0 now connects to BIAS_FILTERED, a change from the old plan. Confirm this is intentional: it loads the DAC-filter node and couples amplitude setting to the bias network. Do not silently apply the old recommendation to ground it.
- Verify header spacing/orientation on the actual ELEGOO board, choose socket MPNs, and confirm its external-5-V/USB power behavior.
- Select the panel BNC, coax/cable landing and power-rated source resistor before completing their BOM/footprints.
- Select missing capacitor MPNs and finish custom-land-pattern checks. Existing correct-looking assignments still need rating/assembly checks before manufacture.

The accompanying component-footprint-inventory.md lists every exported physical component and the basic library/pin-number audit.
