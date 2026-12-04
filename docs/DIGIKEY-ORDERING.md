# Ordering components from DigiKey

How to turn [bom/FuncGenPCB-BOM.csv](bom/FuncGenPCB-BOM.csv) into a DigiKey cart, what to check before paying, and what to do when a part is out of stock. The full parts list with notes is in [BOM.md](BOM.md).

## 1. Upload the BOM

1. Sign in at [digikey.com](https://www.digikey.com) (BOM Manager needs an account).
2. Open **BOM Manager** (in the account menu, or search "BOM Manager") and choose **Upload a BOM**.
3. Upload `docs/bom/FuncGenPCB-BOM.csv`.
4. Map the columns when asked:

   | CSV column | DigiKey field |
   | --- | --- |
   | Manufacturer Part Number | **Manufacturer Part Number** |
   | Manufacturer | **Manufacturer** |
   | Suggested order qty | **Quantity** (for one board with spares) |
   | Designators | **Customer Reference** (or Reference Designator) |
   | everything else | ignore |

   For more than one board, edit the quantities in BOM Manager after upload: Qty per board × boards, plus a few spares for the small passives.
5. Set **Build quantity** to 1, because the quantities already include spares.

## 2. Check each line

BOM Manager matches each line to a DigiKey part. Go through all 73 lines:

- **Exact match:** the matched MPN must be the same as the CSV's. A different suffix can mean a different part. For example `-TR`, `T` and `R` at the end of TI part numbers are only reel sizes (`TPS62163DSGT` and `TPS62163DSGR` are the same chip), but a changed letter in the middle of a capacitor MPN can change the voltage or dielectric.
- **Packaging:** choose **Cut Tape (CT)** for SMD parts. Avoid **Digi-Reel**, which adds a reeling fee, and full **Tape & Reel**, which means thousands of parts.
- **Price breaks:** for cheap resistors and capacitors, 10 often costs about the same as 5. The suggested quantities already use at least 10.
- **Minimum quantities:** some parts have a minimum above what you need. Pick the cut-tape listing if there is one.
- **Lines that match nothing** are usually typos or parts DigiKey doesn't carry. See section 3.

## 3. Out of stock or not carried

Earlier Mouser pricing found these hard to get ([B1](OPEN-ITEMS.md#parts-and-bom)). Check them first:

| Part | MPN | Earlier alternative source |
| --- | --- | --- |
| C6 | `GRM31CR71A226KE15L` | LCSC C91604 |
| C14–C16 | `C2012X7S1A226M125AC` | Newark 84Y5725 |
| U12 | `AD9833BRMZ` | Newark 54AK0020 |
| L2 | `XGL4020-472MEC` | Newark, or direct from Coilcraft |
| C64, C65 | `C3225X7R1E226M250AB`, `C5750X7R1H226M250KB` | Not recorded |

If DigiKey is out of stock, either order that line elsewhere or substitute it using these rules:

- **Resistors:** same value, same tolerance or better, same package size, same power rating or higher. Any manufacturer.
- **Ceramic capacitors:** same capacitance, same package size, **same voltage or higher**, and the same dielectric or better (C0G is better than X7R, which is better than X5R). For the 10–47 µF parts on the power rails, check the manufacturer's DC-bias curve: a 22 µF capacitor can lose more than half its capacitance at its working voltage, and a substitute with worse DC bias can make a converter unstable.
- **C37 (100 nF, 1206) and C49/C51 (100 pF):** keep them **C0G**. C37 is in the signal path.
- **Inductors:** same inductance, same footprint, saturation current and DC resistance at least as good. Check the land pattern drawing against the KiCad footprint.
- **ICs, transistors, the oscillator, the relay and the USB-C connector:** don't substitute. Only reel-size suffix changes are safe. Anything else needs a footprint and schematic check in KiCad first.

Write any substitution into [BOM.md](BOM.md) and the schematic's `MPN` field, so the next order uses it.

## 4. Off-board parts

Also on DigiKey (search by description, see [BOM.md](BOM.md#off-board-parts)): jumper shunts, SMA-to-BNC bulkhead cable, USB cables and female jumper wires.

Usually bought elsewhere (Amazon, AliExpress, or the maker's store):

- **ESP32 DevKit V1, 30-pin.** Espressif's own ESP32-DevKitC, which DigiKey sells, is a 38-pin board with a different pin order and doesn't fit J4/J5. Buy a 30-pin DevKit V1 whose pinout matches [Bench-Guide.md §2](../funcgen-pcb-firmware/Bench-Guide.md).
- **E32R35T 3.5" ESP32-32E touchscreen** (LCDwiki/Hosyond).
- **USB-C PD charger with a 12 V profile.**

## 5. Before you pay

- [ ] All 73 lines matched, in stock, Cut Tape.
- [ ] The cart includes the off-board parts you want from DigiKey.
- [ ] Shipping: DigiKey's standard shipping is free above a threshold. A single order for all parts usually costs less than several small ones.
- [ ] Export the cart (BOM Manager → Export) and record the subtotal in [BOM.md](BOM.md#cost).

## 6. When the parts arrive

- Sort the bags by line number from the CSV, or write the designators on each bag.
- Keep moisture-sensitive ICs (the QFN and WSON parts) in their sealed bags until assembly day.
- Check that the 0402 parts are really 0402 (1.0 × 0.5 mm) and the 0603 parts are 0603. The October review found imperial and metric sizes mixed up in the schematic. That has been fixed, but a wrong-size part is easy to spot now and hard to fix later.

## Regenerating the BOM

After any schematic change, regenerate the CSV and the table in [BOM.md](BOM.md):

```sh
python3 docs/bom/make_bom.py > /tmp/bom-table.md
```

The script runs `kicad-cli` on the schematic, fills in the MPNs that the schematic is still missing, merges lines with the same MPN, and writes `docs/bom/FuncGenPCB-BOM.csv`. It prints the Markdown table, which you paste into BOM.md over the old one. It warns about any part with no MPN.
