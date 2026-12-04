# Ordering the FuncGenPCB

How to turn the KiCad layout into fabrication files and order bare boards and a solder-paste stencil. For changes to the design itself, see [PCB-DESIGN.md](PCB-DESIGN.md).

## 1. Before you export

- [ ] Decide on [P1](OPEN-ITEMS.md#pcb-files): the board has **no mounting holes**. Add them now if the next enclosure will screw the board down. Adding them later means ordering again.
- [ ] Read [OPEN-ITEMS.md](OPEN-ITEMS.md). If you plan to change the circuit (for example after the output-stage tests, H1–H4), change it before you order.
- [ ] Run DRC with the schematic parity check (**Inspect → Design Rules Checker**, "Test for parity between PCB and schematic" ticked). Order only with **0 errors, 0 unconnected items and 0 parity problems**. Warnings are allowed, but read each one. On 2026-12-04 the board had 25 warnings and nothing else.
- [ ] Refill all zones (**Edit → Fill All Zones**, or B) and save.
- [ ] Look at the board in **View → 3D Viewer**, top and bottom.

## 2. Export the files

### From the KiCad window

1. In the PCB editor, **File → Fabrication Outputs → Gerbers (.gbr)…**
2. Output directory: `fab/` (KiCad creates it next to the board file).
3. Tick these layers: **F.Cu, In1.Cu, In2.Cu, B.Cu, F.Paste, B.Paste, F.Silkscreen, B.Silkscreen, F.Mask, B.Mask, Edge.Cuts**.
4. Leave the defaults for the rest (Gerber X2 on, "Plot footprint values" off). Click **Plot**.
5. In the same dialog click **Generate Drill Files…**: format **Excellon**, **PTH and NPTH in separate files**, map format **Gerber X2**. Click **Generate**.
6. Zip the contents of `fab/` (the files themselves, not the folder).

### From a terminal

These commands produce the same set of files. They were tested on 2026-12-04 with KiCad 10.0.6. Run them from `kicad-files/FuncGenPCB/`:

```sh
K=/Applications/KiCad/KiCad.app/Contents/MacOS/kicad-cli   # macOS; on Windows/Linux, kicad-cli is on PATH
mkdir -p fab
$K pcb export gerbers --board-plot-params -o fab/ FuncGenPCB.kicad_pcb
$K pcb export drill --format excellon --excellon-separate-th \
   --generate-map --map-format gerberx2 -o fab/ FuncGenPCB.kicad_pcb
cd fab && zip ../FuncGenPCB-gerbers.zip * && cd ..
```

`--board-plot-params` uses the layer selection saved in the board file, which covers all the layers in step 3.

You should get 11 Gerber files (`FuncGenPCB-F_Cu.gbr` … `FuncGenPCB-Edge_Cuts.gbr`), `FuncGenPCB-PTH.drl`, `FuncGenPCB-NPTH.drl`, two drill maps and `FuncGenPCB-job.gbrjob`.

### Check the files

Open the zip in KiCad's **GerbView**, or in the fab's online viewer after uploading. Check that:

- The outline is one closed 105 × 64 mm shape.
- There are four copper layers. In1.Cu is a solid ground plane. In2.Cu has the `+12V_SYS`, `USB_VBUS` and ground pours.
- The paste layers have openings on the bottom too (32 parts go there).
- The drill file shows holes for J1–J5, J7–J19, R45, J6's pegs and the vias.

## 3. Order the bare boards

Any fab that does standard 4-layer boards can make this one. JLCPCB and PCBWay are common, inexpensive choices. Enter these options (names vary by fab):

| Option | Value | Why |
| --- | --- | --- |
| Layers | **4** | |
| Dimensions | 105 × 64 mm | The fab usually reads this from Edge.Cuts |
| Quantity | 5 (usually the minimum) | Spares for rework or a second unit |
| Material | FR-4, TG 150 or higher if offered | |
| Thickness | **1.6 mm** | Matches the KiCad stackup |
| Stackup / impedance control | Fab's standard stackup, **no** impedance control | No controlled-impedance traces |
| Outer / inner copper | 1 oz / 0.5 oz (standard) | |
| Minimum track / spacing | 0.15 mm (6 mil) or finer | The board's minimum rule |
| Minimum hole | 0.3 mm | Via drill |
| Via covering | Tented (or the fab's default) | |
| Surface finish | **ENIG** | Flat pads for the 0.5 mm-pitch QFN, WSON and MSOP parts and their exposed pads. HASL leaves bumps that make these hard to paste. |
| Solder mask / silkscreen | Any color / white | |
| Remove order number / "specify location" | Yes, if offered | Keeps the fab's tracking number off the silkscreen |

Upload `FuncGenPCB-gerbers.zip`. Check the fab's preview before paying.

## 4. Order a stencil

Order a stainless steel stencil with the boards. This board needs both sides:

- **Stencil type:** framework-free (cheaper, for hand use) is fine.
- **Sides:** top **and** bottom. Most fabs can put both on one stencil sheet ("top + bottom on one stencil") or make two.
- **Thickness:** 0.12 mm is the usual choice for 0.5 mm-pitch parts.
- **Electropolishing:** helpful for the 0.5 mm pitch parts, if offered.

The fab cuts the stencil from F.Paste and B.Paste in the same zip.

## 5. Optional: have the fab assemble it

The guide assumes hand assembly ([ASSEMBLY.md](ASSEMBLY.md)). If you want the fab to place the parts instead:

1. Export the position file (CPL):

   ```sh
   $K pcb export pos --format csv --units mm --side both -o fab/FuncGenPCB-pos.csv FuncGenPCB.kicad_pcb
   ```

2. Give them the BOM in their format. Start from [bom/FuncGenPCB-BOM.csv](bom/FuncGenPCB-BOM.csv), and rename the columns to the fab's template (usually Comment, Designator, Footprint, and their own part number).
3. Expect these costs and limits:
   - Parts on both sides cost more than parts on one side.
   - Several ICs (THS3091, DAC80502, STUSB4500, AD9833) may not be in the fab's own stock. You may have to send them the parts or pay for sourcing.
   - The fab will ask you to confirm rotations. Check each IC's pin 1 in their preview against the KiCad 3D view.
4. Through-hole parts (headers, sockets, R45) are cheaper to solder yourself.

## 6. When the boards arrive

- Check the boards against the 3D view and the Gerbers: holes, pads and silkscreen.
- Measure resistance from `+12V_SYS` (TP3), `+5V_SYS` (TP10), `-5V_ANALOG` (TP11) and `+25V_ANALOG` (TP12) to GND (TP6) on a bare board. All should read open (no short).
- Keep the Gerber zip for the revision you ordered. Committing it under `kicad-files/FuncGenPCB/fab/` with the date makes it clear later which files built which board.
