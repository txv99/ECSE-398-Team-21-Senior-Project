# Open items

Everything that is unfinished, unverified or known to be wrong, in one place. The build guide in the [readme](../readme.md) links here wherever a step depends on one of these items. Close an item by fixing it and deleting its row, or by moving it to the **Closed** table at the bottom with the date.

**Last reviewed:** 2026-12-04, against the KiCad files on the `Nick` branch (commit `dbcb52d`) and the bring-up results in [TEST-RESULTS.md](../funcgen-pcb-firmware/TEST-RESULTS.md).

Priority key: **High** blocks a working device or risks damage. **Medium** blocks a clean rebuild by someone else. **Low** is housekeeping.

## Hardware: circuit and bring-up

| # | Priority | Item | Next action |
| --- | --- | --- | --- |
| H1 | High | **Preamp output (TP14) looks noisy.** Bring-up step 4A is unfinished, so J19 has never been fitted and the output amplifier (U11), relay (K1) and BNC output are untested. | Follow the checklist in [TEST-LOG.md §6](../funcgen-pcb-firmware/TEST-LOG.md): check the scope trigger first, then 50 ns/div and 20 MHz bandwidth limit to identify the noise. |
| H2 | High | **Output stage never powered with a load.** Gain, DC offset, bandwidth and heat at U11 (THS3091, +25 V/−5 V) and R45 (49.9 Ω, 3 W) are unmeasured. | Steps 4B–4D in [NEXT-STEPS.md](../funcgen-pcb-firmware/NEXT-STEPS.md). Start at `p 32` and a high-impedance probe before any 50 Ω load. |
| H3 | High | **USB-C power path untested.** All bring-up used a bench +12 V on J3 pin 2. The STUSB4500 (U1) has never negotiated 12 V from a charger, and its NVM has not been programmed. | Program U1's NVM through J2 (pinout in [PCB-DESIGN.md](PCB-DESIGN.md#jumpers-and-headers)): request a fixed 12 V PDO, and keep the load switched off if only 5 V is offered. Then test with J3 fitted and a charger that advertises a fixed 12 V PDO (many PD chargers don't). |
| H4 | High | **0–10 V into 50 Ω is not demonstrated.** The October review found the gain values leave almost no headroom for a 20 V p-p swing at AMP_OUT. | Measure after H1/H2. If the swing is short, revisit R43/R44 (THS gain) and R1/R30 (preamp gain). |
| H5 | Medium | **Gain relay (K1) behavior unverified.** Which contact gives which gain has not been measured on the board. | Step 4D in [NEXT-STEPS.md](../funcgen-pcb-firmware/NEXT-STEPS.md), at small amplitude. |
| H6 | Medium | **Front-panel buttons and pots are not used.** J13–J16 (buttons, GPIO 13/14/36/39) and J1/J7/J8 (pots, GPIO 34/35/32) are on the board, but `FuncGenControl` doesn't read them. The touchscreen replaced them as the user interface. | Decide whether to keep them. If not, mark them do-not-populate in KiCad. If yes, add them to `FuncGenControl` without touching GPIO 16–18, 23, 25–27 or 33. |
| H7 | Medium | **Touchscreen board power.** The E32R35T is powered from its own USB-C cable. The FuncGenPCB has no 5 V output for it. | Either run a second USB cable, or add a 5 V output header from `+5V_SYS` in the next board revision. Check the TPS62163's 1 A budget first. |
| H8 | Medium | **ESP32 USB and +5 V_SYS back-feed.** J17 joins the PCB's +5 V to the DevKit's VIN. With J17 fitted and the DevKit's USB plugged in, the two supplies are tied together. | Keep J17 open whenever the DevKit's USB is connected. A diode or ideal-diode on VIN would remove this rule in a future revision. |
| H10 | Medium | **The UART link has no header on the FuncGenPCB.** GPIO16/17 (J5 pins 6 and 7) are unconnected on the PCB, so the link wires must attach at the ESP32 socket itself. | For now, solder short wires to the J5 pins 6/7 pads on the bottom of the board, or use a DevKit with pins on top. In the next revision, add a 3-pin header (GPIO16, GPIO17, GND). |
| H9 | Low | **Output connector is SMA, not BNC.** J9 is an Amphenol 132134 vertical SMA. The panel BNC needs a pigtail. | Buy the SMA-to-BNC bulkhead pigtail in [BOM.md](BOM.md#off-board-parts). |

## PCB files

| # | Priority | Item | Next action |
| --- | --- | --- | --- |
| P1 | Medium | **No mounting holes.** The 105 × 64 mm board has no holes, so it can't be screwed down in the enclosure. | Add four M3 holes (3.2 mm, 6 mm keep-out) in the next revision, placed to match the enclosure bosses. |
| P2 | Medium | **DRC warnings.** 10 silkscreen-overlap, 10 silk-over-copper, 3 footprint-differs-from-library, 1 dangling via and 1 dangling track. No errors and no unrouted nets. | Remove the dangling via and track. Move the silkscreen. Update or accept the three changed footprints. |
| P3 | Low | **ERC warnings.** 11 footprint-link and 7 library-symbol warnings, no errors. They come from symbols whose library isn't in a project library table. | Add a project `sym-lib-table` that points to `SeniorProj.kicad_sym` (see [PCB-DESIGN.md](PCB-DESIGN.md#libraries)). |
| P4 | Low | **Schematic field typos.** C61's value reads `47` (should be 47 µF) and C64's reads `20uF` (the MPN is 22 µF). Many MPN fields have leading spaces or a manufacturer name in front. ICs and connectors have no MPN field. | Fix in KiCad. [BOM.md](BOM.md) already has the corrected values. |

## Parts and BOM

| # | Priority | Item | Next action |
| --- | --- | --- | --- |
| B1 | Medium | **Hard-to-find parts.** When the Mouser BOM was priced, these weren't in stock there: C6 `GRM31CR71A226KE15L` (found at LCSC, C91604), C14–C16 `C2012X7S1A226M125AC` (found at Newark, 84Y5725), U12 `AD9833BRMZ` (found at Newark, 54AK0020), L2 `XGL4020-472MEC` (found at Newark; Coilcraft also sells direct), and C64/C65 (check stock). | Check DigiKey stock first ([DIGIKEY-ORDERING.md](DIGIKEY-ORDERING.md)). Use the listed alternatives only if DigiKey is out. |
| B2 | Medium | **Old Mouser spreadsheet is out of date.** `kicad-files/FuncGenPCB-Mouser-BOM_v1` lists electrolytics for C61, C64 and C65. The schematic now uses MLCCs. | Use [bom/FuncGenPCB-BOM.csv](bom/FuncGenPCB-BOM.csv). The spreadsheet is kept only for its history. |
| B3 | Medium | **No priced BOM.** No cost total has been recorded. | After the DigiKey cart is built, write the total and date into [BOM.md](BOM.md#cost). |
| B4 | Low | **3D model for J9.** The old BOM notes list J9 (SMA) as needing a 3D model. | Download the Amphenol 132134 STEP model into `kicad-files/FuncGenPCB/3dmods/` and assign it to J9. |

## Enclosure

| # | Priority | Item | Next action |
| --- | --- | --- | --- |
| E1 | Medium | **No enclosure for the FuncGenPCB yet.** The touchscreen has its own case (`Touchscreen Case.stl`, added 2026-12-10). The older `Tray V1/V2.stl` files were made for the OLED, knob and button front panel and don't fit this build. | Design a housing for the PCB with a panel BNC and a USB-C opening, or confirm the PCB fits inside the touchscreen case. Measurements are in [ENCLOSURE.md](ENCLOSURE.md). |
| E2 | High | **PCB doesn't fit the tray as drawn.** The tray's inside is about 105.2 × 70.2 mm. The PCB is 105 × 64 mm, which leaves 0.2 mm in length, and the four corner screw bosses sit where the PCB's corners would go. | Lengthen the tray, or move the bosses, when redesigning. Also needs P1 (mounting holes). |
| E3 | Medium | **The tray's single wall slot (13.6 × 8 mm) isn't checked against J6 or J9.** | Check it against J6's position when redesigning. |
| E4 | Low | **No source CAD for the older trays.** The touchscreen case's source is in [Onshape](https://cad.onshape.com/documents/54de4487b129bc7e4ee9ddd9/w/2f0d7c13b7eb3c93fca7b993/e/aa95a1608914b2bb6e26ce1f). The two `Tray` STLs have no source and are in meters (they import 1000× too small). | Nothing needed unless the trays are reused. |

## Firmware

| # | Priority | Item | Next action |
| --- | --- | --- | --- |
| F1 | Low | **Arduino IDE Espressif URL not added.** The core was installed through arduino-cli. | Add `https://espressif.github.io/arduino-esp32/package_esp32_index.json` in Arduino IDE → Settings. |
| F2 | Low | **Two ESP32 Arduino core versions.** `FuncGenControl` was tested on core 4.0.0. The touchscreen firmware needs core 2.0.17 (PlatformIO `espressif32@6.4.0`) because of TFT_eSPI. | Use PlatformIO for the touchscreen and Arduino IDE for the FuncGenPCB, as described in [PROGRAMMING.md](PROGRAMMING.md). |
| F3 | Low | **No firmware calibration of amplitude or offset to output volts.** The touchscreen shows pot % and DAC volts, not volts at the BNC. | Add after H2/H4 give the transfer function. |
| F4 | Low | **Wi-Fi password is a fixed development default** (`FuncGen` / `12345678`), and anyone in range can change the output. `src/config.h` points to the readme for an explanation, but the readme doesn't have one. | Change `WIFI_AP_PASS` before any public demo, and fix the comment in `config.h` to point here. |

## Closed

| # | Item | Closed |
| --- | --- | --- |
| — | DDS, digital pot, offset DAC and bias amplifier verified on the bench | 2026-11-30 ([TEST-RESULTS.md](../funcgen-pcb-firmware/TEST-RESULTS.md)) |
| — | Touchscreen link TX moved from GPIO21 (P3 pin 4) to GPIO23 (P3 pin 1) | 2026-12-04 |
| P5 | Editor and backup files removed from git, and ignored in `.gitignore` | 2026-12-10 |
| — | Location data removed from the bring-up photos | 2026-12-10 |
| — | License added: MIT (firmware), CERN-OHL-P v2 (hardware) | 2026-12-10 |
