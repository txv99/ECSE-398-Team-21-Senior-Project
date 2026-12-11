# Open-Source Function Generator

ECSE 398 Senior Design, Team 21, Case Western Reserve University. Presented at the Intersections poster symposium on December 4, 2026.

- **Team:** Luca C. Boyd, Nicholas F. Salamone, Tharun Viswanathan
- **Faculty advisor:** Dr. Steve Majerus
- **Course instructor:** Prof. Osama AlKhateeb

Most bench function generators don't publish their schematics or firmware. This one does: the schematic, PCB layout, firmware, BOM, enclosure and build guide are all in this repository, under open licenses ([License](#license)).

![FuncGenPCB with the ESP32 DevKit during bring-up](funcgen-pcb-firmware/images/00_board_setup.jpg)

A bench function generator made of two boards:

- **FuncGenPCB**, a custom 4-layer board (KiCad, `kicad-files/FuncGenPCB/`). It takes power from USB-C Power Delivery, makes +5 V, −5 V and +25 V rails, and generates sine and triangle waves up to 1 MHz with an AD9833 DDS. An MCP41010 digital pot sets the amplitude, a DAC80502 sets the DC offset, and an OPA810 preamp and THS3091 output amplifier drive the output. An ESP32 DevKit plugged into the board controls all of it.
- **Touchscreen controller**, a 3.5" ESP32 touch display (E32R35T). It sets the FuncGenPCB over a 3-wire UART link, serves a Wi-Fi control page, and can play eight arbitrary demo waveforms on its own DAC.

| Folder | What's in it |
| --- | --- |
| [docs/](docs/) | Build guide documents: BOM, open items, PCB, ordering, assembly, enclosure, programming |
| [kicad-files/FuncGenPCB/](kicad-files/FuncGenPCB/) | KiCad 10 schematic and PCB |
| [funcgen-pcb-firmware/](funcgen-pcb-firmware/) | Firmware for the FuncGenPCB's ESP32 (`FuncGenControl`), bench guide, bring-up test results, link protocol |
| [src/](src/) and `platformio.ini` | Firmware for the touchscreen |
| [enclosure/stl-files/](enclosure/stl-files/) | 3D-print files: the touchscreen case, and two older tray files (see step 8) |

## Status (2026-12-04)

| Part | State |
| --- | --- |
| PCB | Built. DRC has no errors or unrouted nets. |
| Power rails, DDS, digital pot, offset DAC, bias amplifier | Tested on the bench and working ([TEST-RESULTS.md](funcgen-pcb-firmware/TEST-RESULTS.md)) |
| Preamp | Under test: noisy signal at TP14 |
| Output amplifier, gain relay, SMA/BNC output | Not tested yet |
| USB-C PD power input | Not tested yet. Bring-up used a bench 12 V supply. |
| Touchscreen firmware and UART link | Working |
| Enclosure | Touchscreen case printed and in use. No housing for the PCB yet. |

Everything unfinished is listed in **[docs/OPEN-ITEMS.md](docs/OPEN-ITEMS.md)**. Read it before ordering anything.

## Build guide

Follow these steps in order. Each step links to a document with the details.

### 1. Install the software

| Tool | Used for |
| --- | --- |
| [KiCad 10](https://www.kicad.org/download/) | Viewing and changing the schematic and PCB, and exporting fabrication files. The files don't open in KiCad 9 or older. |
| [VS Code](https://code.visualstudio.com/) + the PlatformIO IDE extension | Building and flashing the touchscreen firmware |
| [Arduino IDE 2](https://www.arduino.cc/en/software) + "esp32 by Espressif Systems" 4.0.0 | Building and flashing the FuncGenPCB firmware |
| A slicer (PrusaSlicer, Bambu Studio, Cura…) | Printing the enclosure |
| Python 3 | Regenerating the BOM (optional) |

### 2. Review the open items

Read [docs/OPEN-ITEMS.md](docs/OPEN-ITEMS.md). Decide which items to fix before you order. The ones that change the PCB are worth doing now, because they mean ordering new boards later:

- **P1:** no mounting holes.
- **H7:** no 5 V output for the touchscreen.
- **H10:** no header for the UART link.
- **H1–H4:** anything that comes out of the output-stage tests.

### 3. Understand and, if needed, change the design in KiCad

Open `kicad-files/FuncGenPCB/FuncGenPCB.kicad_pro`. **[docs/PCB-DESIGN.md](docs/PCB-DESIGN.md)** explains:

- the five schematic sheets, the signal chain and the power rails
- the ESP32 pin map, jumpers and test points
- the library setup, which is needed before you can edit the custom symbols
- the board's design rules
- the checklist for making a change (ERC → update PCB → DRC with schematic parity → 3D check)

### 4. Order the PCB and stencil

**[docs/PCB-ORDERING.md](docs/PCB-ORDERING.md)** covers:

- exporting Gerbers and drill files, from the KiCad window or with `kicad-cli`
- checking them
- the fab settings: 4 layers, 1.6 mm, 105 × 64 mm, ENIG
- ordering a top-and-bottom stencil
- what to give a fab if you want them to assemble the board

### 5. Order the components

- **[docs/BOM.md](docs/BOM.md):** the full bill of materials. That's 73 lines (151 parts) for the PCB, plus the ESP32 DevKit, the touchscreen, jumpers, cables, enclosure hardware and tools.
- **[docs/DIGIKEY-ORDERING.md](docs/DIGIKEY-ORDERING.md):** uploading [docs/bom/FuncGenPCB-BOM.csv](docs/bom/FuncGenPCB-BOM.csv) to DigiKey's BOM Manager, checking matches and packaging, and substitution rules for out-of-stock parts.

### 6. Assemble and power up the PCB

**[docs/ASSEMBLY.md](docs/ASSEMBLY.md)**, sections 1–5:

1. Reflow the top side.
2. Hand-solder the 32 bottom-side passives.
3. Solder the through-hole parts.
4. Inspect.
5. Bring the rails up one at a time from a current-limited 12 V bench supply.

### 7. Program both ESP32s and run the bring-up tests

- **[docs/PROGRAMMING.md](docs/PROGRAMMING.md):** flash `FuncGenControl` to the FuncGenPCB's ESP32 with Arduino IDE, and the touchscreen firmware with PlatformIO. Don't swap them.
- **[funcgen-pcb-firmware/NEXT-STEPS.md](funcgen-pcb-firmware/NEXT-STEPS.md):** test each stage with a scope (DDS → pot → offset DAC → preamp → output amplifier). Compare with [TEST-RESULTS.md](funcgen-pcb-firmware/TEST-RESULTS.md).

### 8. Print the enclosure

**[docs/ENCLOSURE.md](docs/ENCLOSURE.md)** has:

- the touchscreen case (`Touchscreen Case.stl`) and its measurements
- measurements of the older tray and lid, and what a PCB housing still needs
- how to import the STLs (the touchscreen case is in millimeters, the older trays in meters)
- print settings, and heat-set inserts for the lid screws

### 9. Final assembly

**[docs/ASSEMBLY.md §7](docs/ASSEMBLY.md#7-final-assembly)** covers the final jumpers, mounting, the SMA-to-BNC output, the 3-wire UART link between the boards, and power. The link wiring is also in [FUNCGEN-LINK.md](FUNCGEN-LINK.md#wiring):

| Touchscreen | FuncGenPCB ESP32 |
| --- | --- |
| GPIO23 (P3 pin 1) | GPIO16 / RX2 (J5 pin 6) |
| GPIO32 (P4 pin 2) | GPIO17 / TX2 (J5 pin 7) |
| GND (P4 pin 4) | GND |

### 10. Use it

- **Touchscreen:** pick sine or triangle, then set frequency (1 Hz–1 MHz), amplitude and DC level. **Settings** switches between FuncGenPCB mode and local + mirror mode, and between light and dark themes. **Arb** plays the demo waveforms.
- **Wi-Fi:** join `FuncGen` (password `12345678`) and open **http://192.168.4.1**.
- **USB serial:** type commands straight into the FuncGenPCB's ESP32 at 115200 baud ([LINK-PROTOCOL.md](funcgen-pcb-firmware/LINK-PROTOCOL.md)).

## All documents

| Document | Contents |
| --- | --- |
| [docs/OPEN-ITEMS.md](docs/OPEN-ITEMS.md) | Everything unfinished, unverified or known to be wrong |
| [docs/BOM.md](docs/BOM.md) · [docs/bom/FuncGenPCB-BOM.csv](docs/bom/FuncGenPCB-BOM.csv) | Bill of materials, and the CSV for DigiKey |
| [docs/PCB-DESIGN.md](docs/PCB-DESIGN.md) | KiCad project, circuit, pin map, jumpers, test points, design rules |
| [docs/PCB-ORDERING.md](docs/PCB-ORDERING.md) | Fabrication files, board and stencil order |
| [docs/DIGIKEY-ORDERING.md](docs/DIGIKEY-ORDERING.md) | Ordering parts, substitutions, regenerating the BOM |
| [docs/ASSEMBLY.md](docs/ASSEMBLY.md) | Soldering, first power-up, final assembly |
| [docs/ENCLOSURE.md](docs/ENCLOSURE.md) | 3D printing and the enclosure redesign |
| [docs/PROGRAMMING.md](docs/PROGRAMMING.md) | Flashing both ESP32s |
| [funcgen-pcb-firmware/NEXT-STEPS.md](funcgen-pcb-firmware/NEXT-STEPS.md) | Bring-up order for the FuncGenPCB |
| [funcgen-pcb-firmware/Bench-Guide.md](funcgen-pcb-firmware/Bench-Guide.md) | Jumpers, test points and register-level details for bring-up |
| [funcgen-pcb-firmware/TEST-RESULTS.md](funcgen-pcb-firmware/TEST-RESULTS.md) · [TEST-LOG.md](funcgen-pcb-firmware/TEST-LOG.md) | Bench measurements so far |
| [funcgen-pcb-firmware/LINK-PROTOCOL.md](funcgen-pcb-firmware/LINK-PROTOCOL.md) | UART and USB command set |
| [TOUCHSCREEN-FIRMWARE.md](TOUCHSCREEN-FIRMWARE.md) · [RUNNING.md](RUNNING.md) · [FUNCGEN-LINK.md](FUNCGEN-LINK.md) | Touchscreen firmware design, build steps, and the link to the FuncGenPCB |
| [docs/archive/early-design-notes.md](docs/archive/early-design-notes.md) | The pre-layout hardware notes that used to be in this readme (superseded) |

## License

- **Firmware and software** (`src/`, `data/`, `platformio.ini`, the sketches in `funcgen-pcb-firmware/`, and `docs/bom/make_bom.py`): [MIT](LICENSE).
- **Hardware design files and documentation** (`kicad-files/`, `enclosure/`, `docs/`, and the other documents and images): [CERN Open Hardware Licence v2, Permissive](LICENSE-HARDWARE) (CERN-OHL-P-2.0).

Copyright © 2026 Luca C. Boyd, Nicholas F. Salamone, Tharun Viswanathan.

**Not covered by these licenses:**

- The manufacturer 3D models in `kicad-files/FuncGenPCB/3dmods/` remain under their suppliers' terms.
- The USB-C connector footprint (from SnapEDA) remains under its supplier's terms.
- Footprints based on the KiCad standard library remain under the KiCad library license.
- The Case Western Reserve University and IEEE logos on the silkscreen are trademarks of their owners.
