# 3D-printed enclosure

The current touchscreen case, the earlier tray files, and how to print them.

## Touchscreen case (current)

`enclosure/stl-files/Touchscreen Case.stl` is the 3D-printed case used for the touchscreen controller at the December 2026 demo. It is saved in **millimeters**, unlike the older tray files below.

| Feature | Measurement (from the STL) |
| --- | --- |
| Outside | 110.4 × 73.4 × 43.0 mm |
| Walls | 2.0 mm (inside about 106.4 × 69.4 mm) |
| Display window | about 76 × 52 mm at the face, stepping to 85 × 56 mm just behind it |
| Front screw holes | 4 × 3 mm, at the corners of the bezel |

**CAD source:** [Onshape document](https://cad.onshape.com/documents/54de4487b129bc7e4ee9ddd9/w/2f0d7c13b7eb3c93fca7b993/e/aa95a1608914b2bb6e26ce1f). Open it to edit the case or export other formats (STEP, Parasolid). The STL in this repo is a single closed body exported from that assembly. Whether the FuncGenPCB fits inside has not been checked ([E2](OPEN-ITEMS.md#enclosure)). The PCB is 105 × 64 mm, so test-fit before relying on it.

## Earlier tray files (superseded)

The two `Tray` files in `enclosure/stl-files/` date from September 2026, before the PCB layout existed. They were made for the earlier front panel (a small OLED, three knobs and three buttons). They **don't fit** the current build ([E1–E4](OPEN-ITEMS.md#enclosure)):

- The lid has no cut-out for the 3.5" touchscreen, the panel BNC or USB-C.
- The tray's inside is 105.2 × 70.2 mm. The PCB is 105 × 64 mm, which leaves 0.2 mm in length, and the corner screw bosses are where the PCB's corners would go.
- The PCB has no mounting holes ([P1](OPEN-ITEMS.md#pcb-files)).
- Only STL exports are in the repo, with no editable CAD source.

You can still print them to check fit, or as a starting point. The measurements below are taken from the STL files, so a redesign can start from them.

## Tray file measurements

All coordinates are in millimeters from the part's corner, with X along the 110 mm side and Y along the 75 mm side.

### `Tray V1.stl`: the base

| Feature | Measurement |
| --- | --- |
| Outside | 110 × 75 × 37.5 mm, rounded vertical corners |
| Walls and floor | 2.4 mm thick |
| Inside | about 105.2 × 70.2 × 35.1 mm |
| Corner bosses | 4, centered 6 mm in from each corner (at X 6/104, Y 6/69), 8 mm across, full height. Each has a 4.0 mm hole 7 mm deep from the top, sized for an M3 heat-set insert. |
| Wall cut-out | 1, in the Y = 75 mm wall: 13.6 mm wide (X 48.2–61.8) and 8 mm tall (4–12 mm above the bottom). Probably for a USB cable. |

### `Tray V2.stl`: the lid

| Feature | Measurement |
| --- | --- |
| Outside | 110 × 75 × 2.5 mm, same corners as the tray |
| Screw holes | 4 × 3.4 mm (M3 clearance), matching the bosses |
| Display window | 25.0 × 16.7 mm, at X 16.4–41.4, Y 38.1–54.8 (sized for a 0.96" OLED) |
| Knob holes | 3 × 7.4 mm, at Y 18 and X 25, 55, 85 |
| Button holes | 3 × 4.0 mm, at Y 52 and X 64.8, 80, 95.2 |

## What a redesign needs

For a version that fits this build:

- **Touchscreen:** a cut-out for the E32R35T's display area and a way to hold the board behind the lid. Take its outline and hole positions from the [LCDwiki page](http://www.lcdwiki.com/3.5inch_ESP32-32E_Display) or measure your board. It also needs access to its USB-C (for power and programming) and its BOOT button (for touch recalibration).
- **PCB:** more inside length than 105.2 mm, or bosses moved away from the corners. Use `kicad-files/FuncGenPCB/FuncGenPCB.step` for the board's 3D shape. Leave height for the ESP32 DevKit plugged into J4/J5, which is the tallest thing on the board.
- **Openings:** a panel hole for the BNC bulkhead (usually 9.5 mm, D-shaped), a slot for J6 (USB-C power) lined up with its position on the board, and a way to reach the DevKit's USB port for reprogramming.
- **Airflow:** a few vents near U11 (THS3091) and R45, which can get warm with a 50 Ω load.
- **Source files:** commit the CAD source (Fusion 360, Onshape, FreeCAD, etc.), and export STLs in **millimeters**.

## Printing

### 1. Import and scale

The touchscreen case is in millimeters and imports at the right size. The two `Tray` STLs are saved in **meters**, so they import 1000× too small (0.11 mm instead of 110 mm). Most slicers ask whether to convert. Answer yes, or scale by 1000 % by hand. Check that the tray shows as 110 × 75 × 37.5 mm before slicing.

### 2. Orientation

- **Tray:** open side up, floor on the bed. No supports needed. The top of the wall cut-out is a 13.6 mm bridge, which prints fine.
- **Lid:** flat on the bed. No supports.

### 3. Settings

These are starting points for a 0.4 mm nozzle:

| Setting | Value |
| --- | --- |
| Material | PETG (better near warm parts) or PLA |
| Layer height | 0.2 mm |
| Walls / perimeters | 4 or more. The 2.4 mm walls will print almost solid. |
| Top and bottom layers | 5 |
| Infill | 20 % (only the floor and lid have any) |
| Supports | None |
| Brim | Optional. Use one for PETG on a large flat part if corners lift. |

Both parts together use about 100 g of filament ([BOM.md](BOM.md#enclosure-materials)).

### 4. After printing

1. Check the outside size with calipers. Then test-fit the PCB and the panel parts before inserting anything permanent.
2. Press an M3 heat-set insert into each corner boss with a soldering iron at about 220 °C (PLA) or 245 °C (PETG). Keep it straight and stop when it's flush.
3. Fasten the lid with 4 × M3 × 8 mm screws. Don't over-tighten.
