# Assembling the FuncGenPCB and the finished unit

From bare board and parts to a powered, tested board, and then the complete device in its enclosure. You need the parts from [BOM.md](BOM.md) and boards and a stencil from [PCB-ORDERING.md](PCB-ORDERING.md).

Before you start, read [OPEN-ITEMS.md](OPEN-ITEMS.md). The output stage (H1, H2) and the USB-C power input (H3) haven't been tested yet, so the power-up order below matters.

## Overview

1. Top side: paste, place and reflow all 137 top parts (including the ICs).
2. Bottom side: hand-solder the 32 bottom parts. None of them are ICs.
3. Through-hole parts: headers, sockets, R45 and J9.
4. Clean and inspect.
5. Power up one rail at a time.
6. Program the ESP32 and run the bring-up tests.
7. Final assembly with the touchscreen and enclosure.

The top side goes first because it has all the fine-pitch and exposed-pad parts, which are easiest to reflow on a bare board lying flat on a hot plate. The bottom side then only has 0603–2220 passives and one SOD-123 diode, which are easy to solder with an iron or hot air without disturbing the top.

## Which parts go on the bottom

C35, C36, C39, C41, C42, C46–C51, C54–C58, C60, C62, C64, C65, D2, R1, R27, R29, R31–R34, R36, R37, R43, R44.

Most of these are the bypass capacitors and gain resistors for the op amps and the output amplifier, placed directly under their ICs. Use the KiCad 3D viewer (bottom view) or the PCB editor with **View → Flip Board View** to see where each one goes.

## 1. Top side (reflow)

1. Wipe the board with isopropyl alcohol. Tape the board down with spare PCBs around it at the same thickness, so the stencil lies flat.
2. Line the stencil up with the **top** apertures (F.Paste) and apply paste in one firm pass. Lift the stencil straight up. Check the 0.5 mm-pitch pads (U1, U2, U3, U4, U9, U12): the paste should be separate bricks, not a bridge. If not, clean the board and try again.
3. Place the parts, small to large. Print the KiCad layout (top, with references) or keep it open on a screen. Watch these:
   - **Pin 1 / orientation:** all U parts, Q1–Q3, D1, Y1 and K1. Check each against the silkscreen dot or bevel.
   - **Exposed pads:** U1, U2, U3, U4 and U11 have a thermal pad underneath that must be soldered. The paste on it is enough. Don't add more.
   - **J6 (USB-C):** its pegs go through the board. Seat it fully before reflow.
   - **Look-alike capacitors:** 1206 and 0805 parts of different values look the same. Place one line of the BOM at a time and close each bag before opening the next.
4. Reflow on a hot plate or in an oven, using your solder paste's profile. For a hot plate, heat until all the paste goes shiny and the parts settle, then hold for about 30 seconds and lift the board off to cool.
5. Inspect under magnification before going further (see step 4).

## 2. Bottom side (hand soldering)

1. Flip the board onto a soft, clean surface, or onto standoffs, so the top parts aren't pressed.
2. Solder the 32 bottom parts with an iron (tin one pad, place, solder the other pad, then reflow the first). Use hot air only for the large capacitors (C64 1210, C65 2220), at a low air flow, and keep the heat away from the edges so the top parts don't move.
3. You can also use the bottom half of the stencil (B.Paste) and hot air.

## 3. Through-hole parts

Solder these from the bottom, with each part held square:

| Parts | Notes |
| --- | --- |
| J4, J5 (15-pin sockets) | Plug the ESP32 DevKit into both sockets **before** soldering, so the rows line up with its pins. Then remove the DevKit, so it doesn't get heated, and solder. |
| J3, J10–J19 (2-pin), J1, J7, J8 (3-pin), J2 (5-pin) | Leave J1, J7, J8 and J13–J16 off if you aren't using the panel pots and buttons ([H6](OPEN-ITEMS.md#hardware-circuit-and-bring-up)). |
| J9 (SMA, vertical) | Heavy ground pins: use a hot iron. |
| R45 (49.9 Ω, 3 W, axial) | Lift it about 2 mm off the board so heat can escape. |

## 4. Clean and inspect

1. Clean off the flux with isopropyl alcohol and a brush, and let it dry.
2. Check under magnification:
   - Bridges on U1, U2, U3, U4, U9 and U12 (0.5 mm pitch).
   - Every 2-terminal part has two good joints, with no part standing on end.
   - Diodes and ICs face the right way.
3. With a multimeter on resistance, measure each rail to GND (TP6): TP3 (`+12V_SYS`), TP10 (`+5V_SYS`), TP11 (`-5V_ANALOG`) and TP12 (`+25V_ANALOG`). None should read near 0 Ω. A short here is easiest to find before power is applied.

## 5. Power up one rail at a time

The three converters have their own links (J10, J11, J12), so you can turn on one rail at a time. **Change jumpers with power off.** Write down the current at each step: there is no recorded baseline yet, and future builders will use your numbers.

| Step | Jumpers fitted | Supply | Check | Pass |
| --- | --- | --- | --- | --- |
| a | None (J3, J10–J12, J17–J19 all open) | Bench 12 V, current limit 100 mA, to **J3 pin 2** and GND | TP3 | 12 V, current near zero |
| b | J10 | Same | TP10 | 5.0 V |
| c | J10, J12 | Same | TP11 | about −5 V |
| d | J10, J12, J11 | Raise the limit to 300 mA | TP12 | about 25.3 V |

If any rail is wrong, or the supply hits its current limit, turn the power off and look for a solder fault around that converter (U2, U3 or U4 and their inductors) before trying again.

Keep using the bench supply on J3 pin 2 until the USB-C input is verified ([H3](OPEN-ITEMS.md#hardware-circuit-and-bring-up)). **Never fit J3 while a bench supply is connected to pin 2.**

## 6. Program and bring up

1. Plug the ESP32 DevKit into J4/J5. Check that its EN pin is at J4 pin 1 and 3V3 at J5 pin 1. Leave **J17 open** while its USB is connected.
2. Flash `FuncGenControl` ([PROGRAMMING.md](PROGRAMMING.md#1-the-funcgenpcb-esp32)).
3. Follow [NEXT-STEPS.md](../funcgen-pcb-firmware/NEXT-STEPS.md) steps 1–4. It tests one stage at a time: DDS (J18 open), then the pot (J18 fitted), the offset DAC, the preamp, and finally the output amplifier (J19 fitted). Compare your results with [TEST-RESULTS.md](../funcgen-pcb-firmware/TEST-RESULTS.md).

## 7. Final assembly

The current enclosure files don't fit this electronics ([E1, E2](OPEN-ITEMS.md#enclosure)). Until a new enclosure exists, mount both boards on standoffs or a base plate. When a new enclosure is printed ([ENCLOSURE.md](ENCLOSURE.md)), follow the same order:

1. **Fit the final jumpers:** J3, J10, J11, J12, J18, J19. Fit J17 only if the ESP32 will run without its USB cable ([H8](OPEN-ITEMS.md#hardware-circuit-and-bring-up)).
2. **Mount the FuncGenPCB.** It has no mounting holes yet ([P1](OPEN-ITEMS.md#pcb-files)). Use a slot or clips in the enclosure, or double-sided foam tape on the bottom side away from parts, until a revised board has holes.
3. **Output:** screw the BNC end of the SMA-to-BNC pigtail into the front panel and the SMA end onto J9.
4. **UART link** (3 wires, [FUNCGEN-LINK.md](../FUNCGEN-LINK.md#wiring)), with power off:

   | Touchscreen (E32R35T) | FuncGenPCB ESP32 |
   | --- | --- |
   | GPIO23, P3 pin 1 | GPIO16 (RX2), J5 pin 6 |
   | GPIO32, P4 pin 2 | GPIO17 (TX2), J5 pin 7 |
   | GND, P4 pin 4 | GND |

   J5 pins 6 and 7 are not connected to anything on the PCB ([H10](OPEN-ITEMS.md#hardware-circuit-and-bring-up)), so solder short wires to those socket pads on the bottom of the board, or use a DevKit that has pins on top.
5. **Touchscreen:** mount the E32R35T in the lid cut-out and connect its USB-C cable for power ([H7](OPEN-ITEMS.md#hardware-circuit-and-bring-up)).
6. **Power:** a USB-C PD charger with a 12 V profile into J6, once H3 is closed. Until then, the bench supply on J3 pin 2, with J3 open.
7. Turn it on. The touchscreen should show the main screen, and the FuncGenPCB should answer link commands: change the frequency on the screen and watch TP13 or the output.
