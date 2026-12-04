#!/usr/bin/env python3
"""Regenerate docs/bom/FuncGenPCB-BOM.csv (and a Markdown table for docs/BOM.md)
from the KiCad schematic.

Usage, from the repo root:

    python3 docs/bom/make_bom.py            # writes the CSV and prints the Markdown table
    python3 docs/bom/make_bom.py > /tmp/t.md

Needs KiCad 10's kicad-cli. Set KICAD_CLI if it isn't in the default macOS location
or on PATH. Uses only the Python standard library.
"""
import csv
import os
import re
import shutil
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SCH = os.path.join(ROOT, "kicad-files", "FuncGenPCB", "FuncGenPCB.kicad_sch")
OUT_CSV = os.path.join(ROOT, "docs", "bom", "FuncGenPCB-BOM.csv")

# MPNs that are missing from the schematic's MPN field. They come from the
# Mouser spreadsheet (kicad-files/FuncGenPCB-Mouser-BOM_v1). Once the MPN
# fields are filled in KiCad (open item P4), these entries are ignored.
MPN_FILL = {
    "D2": "1N4148W-E3-08", "J2": "PH1-05-UA", "J6": "10171746-00021LF", "K1": "G6K-2F-TR DC5",
    "Q1,Q2": "STL6P3LLH6", "Q3": "MMBT3904LT1G", "U1": "STUSB4500QTR", "U2": "TPS62163DSGT",
    "U3": "TPS63710DRRR", "U4": "TPS55340RTET", "U6": "MCP41010-I/SN", "U7": "SN74AHCT125DR",
    "U8,U10": "OPA810IDR", "U11": "THS3091DDAR", "U12": "AD9833BRMZ", "U13": "SN74AHCT125DR",
    "Y1": "ECS-2520MVLC-250-BN-TR",
}

# Manufacturer, chosen by MPN prefix.
MANUFACTURER = [
    ("C0805C", "KEMET"), ("C0603C", "KEMET"), ("TMK", "Taiyo Yuden"), ("EMK", "Taiyo Yuden"),
    ("GRM", "Murata"), ("CGA", "TDK"), ("C1608", "TDK"), ("C2012", "TDK"), ("C3216", "TDK"),
    ("C3225", "TDK"), ("C5750", "TDK"), ("885012", "Würth Elektronik"), ("08053C", "KYOCERA AVX"),
    ("CL31", "Samsung Electro-Mechanics"), ("CC0805", "YAGEO"), ("SSA36", "onsemi"),
    ("1N4148W", "Vishay"), ("PH1-", "Adam Tech"), ("SSW-", "Samtec"), ("10171746", "Amphenol ICC (FCI)"),
    ("132134", "Amphenol RF"), ("G6K", "Omron"), ("PA4332", "Pulse Electronics"), ("XGL", "Coilcraft"),
    ("VLS", "TDK"), ("STL6", "STMicroelectronics"), ("STUSB", "STMicroelectronics"), ("MMBT", "onsemi"),
    ("RC0", "YAGEO"), ("RT0", "YAGEO"), ("RCA", "Vishay Dale"), ("CRCW", "Vishay Dale"),
    ("CPF3", "Vishay Dale"), ("RMCP", "Stackpole"), ("TPS", "Texas Instruments"),
    ("SN74", "Texas Instruments"), ("OPA", "Texas Instruments"), ("THS", "Texas Instruments"),
    ("DAC8", "Texas Instruments"), ("MCP", "Microchip Technology"), ("AD9833", "Analog Devices"),
    ("ECS-", "ECS Inc."),
]

# Readable values for parts whose KiCad value is a symbol name.
VALUE = {
    "C0603C104K5RACTU": "100 nF", "PH1-02-UA": "2-pin header", "PH1-03-UA": "3-pin header",
    "PH1-05-UA": "5-pin header", "SSW-115-01-T-S": "15-pin socket",
    "10171746-00021LF": "USB-C receptacle (power only)", "132134": "SMA jack", "SSA36": "Schottky diode",
    "SN74AHCT125DR": "Quad buffer", "OPA810IDR": "Op amp", "THS3091DDAR": "Current-feedback amp",
    "DAC80502DRXT": "16-bit dual DAC", "AD9833BRMZ": "DDS waveform generator",
    "ECS-2520MVLC-250-BN-TR": "25 MHz oscillator", "MCP41010-I/SN": "Digital pot, 10k",
    "STUSB4500QTR": "USB-PD sink controller", "TPS62163DSGT": "Buck, 5 V", "TPS63710DRRR": "Inverter, -5 V",
    "TPS55340RTET": "Boost, +25 V", "STL6P3LLH6": "P-channel MOSFET", "MMBT3904LT1G": "NPN transistor",
    "G6K-2F-TR DC5": "DPDT relay, 5 V coil", "1N4148W-E3-08": "Switching diode",
    "C5750X7R1V476M230KC": "47 µF", "C3225X7R1E226M250AB": "22 µF",
}

NOTES = {
    "C61": 'Schematic value field says "47"; part is 47 µF. Old Mouser sheet listed 35SVPD47M (electrolytic): superseded.',
    "C64": 'Schematic value field says "20uF"; the MPN is a 22 µF part. Old Mouser sheet listed EEH-ZC1H100R: superseded.',
    "C65": "Old Mouser sheet listed EEH-ZC1H100R: superseded by this MLCC.",
    "C6": "Earlier sourcing note: stock found at LCSC (C91604) when Mouser was short.",
    "C14-C16": "Earlier sourcing note: stock found at Newark (84Y5725).",
    "U12": "Earlier sourcing note: stock found at Newark (54AK0020).",
    "L2": "Coilcraft part; earlier sourcing note found it at Newark. Coilcraft also sells direct.",
    "R45": "Through-hole, 3 W axial. Output series resistor.",
    "J9": "SMA, vertical. A short SMA-to-panel-BNC pigtail goes to the front panel (see off-board parts).",
    "J4": "15-pin sockets for the ESP32 DevKit (rows 25.4 mm apart).",
    "K1": "Gain relay, 5 V coil.",
}


def kicad_cli():
    env = os.environ.get("KICAD_CLI")
    mac = "/Applications/KiCad/KiCad.app/Contents/MacOS/kicad-cli"
    return env or (mac if os.path.exists(mac) else shutil.which("kicad-cli"))


def export(tmp):
    cli = kicad_cli()
    if not cli:
        sys.exit("kicad-cli not found; set KICAD_CLI")
    out = os.path.join(tmp, "raw.csv")
    subprocess.run([cli, "sch", "export", "bom",
                    "--fields", "Reference,${QUANTITY},Value,Footprint,MPN",
                    "--labels", "Refs,Qty,Value,Footprint,MPN",
                    "--group-by", "Value,Footprint,MPN", "-o", out, SCH],
                   check=True, stdout=subprocess.DEVNULL)
    return list(csv.DictReader(open(out, encoding="utf-8")))


def sort_key(refs):
    m = re.match(r"([A-Z]+)(\d+)", refs)
    order = "CRDJKLQUY"
    return (order.index(m.group(1)[0]) if m.group(1)[0] in order else 9, int(m.group(2)))


def main():
    with tempfile.TemporaryDirectory() as tmp:
        raw = export(tmp)
    lines = {}
    for r in sorted(raw, key=lambda r: sort_key(r["Refs"])):
        refs = r["Refs"]
        if refs.startswith("TP"):          # test points are copper pads, not parts
            continue
        mpn = (r["MPN"] or MPN_FILL.get(refs, "")).strip()
        mpn = re.sub(r"^(YAGEO|Yageo|Murata|onsemi|Amphenol RF|Vishay Dale)\s+", "", mpn).strip()
        if not mpn:
            print(f"warning: {refs} has no MPN", file=sys.stderr)
            mpn = f"(no MPN: {refs})"
        fp = r["Footprint"].split(":", 1)[-1]
        size = re.search(r"_(\d{4})_\d{4}Metric", fp)
        pkg = size.group(1) if size else (fp.replace("R_Axial_DIN0516_L15.5mm_D5.0mm_P20.32mm_Horizontal", "Axial THT")
                                          .replace("PinHeader_1x0", "1x0").replace("PinSocket_1x15", "1x15")
                                          .replace("_P2.54mm_Vertical", " 2.54 mm"))
        value = r["Value"].replace("uF", " µF").replace("nF", " nF").replace("pF", " pF").replace("uH", " µH")
        note = NOTES.get(refs, "")
        if mpn in lines:
            line = lines[mpn]
            line["refs"] += "," + refs
            line["qty"] += int(r["Qty"])
            if note and note not in line["note"]:
                line["note"] = (line["note"] + " " + note).strip()
        else:
            lines[mpn] = dict(refs=refs, qty=int(r["Qty"]), mpn=mpn, pkg=pkg, note=note,
                              value=VALUE.get(mpn, value),
                              man=next((m for p, m in MANUFACTURER if mpn.startswith(p)), ""))
    rows = list(lines.values())
    for row in rows:
        first = row["refs"][0]
        passive = first in "CR" and not row["refs"].startswith("R45")
        if passive:
            row["order"] = max(row["qty"] + 5, 10)
        elif first in "UQD" or row["refs"] == "Y1":
            row["order"] = row["qty"] + 1
        else:
            row["order"] = row["qty"]

    with open(OUT_CSV, "w", newline="", encoding="utf-8") as f:
        w = csv.writer(f)
        w.writerow(["Line", "Designators", "Qty per board", "Suggested order qty", "Manufacturer",
                    "Manufacturer Part Number", "Value", "Package", "Notes"])
        for i, r in enumerate(rows, 1):
            w.writerow([i, r["refs"], r["qty"], r["order"], r["man"], r["mpn"], r["value"], r["pkg"], r["note"]])

    print("| # | Designators | Qty | Order | Value | Manufacturer | MPN | Package | Notes |")
    print("| ---: | --- | ---: | ---: | --- | --- | --- | --- | --- |")
    for i, r in enumerate(rows, 1):
        print(f"| {i} | {r['refs']} | {r['qty']} | {r['order']} | {r['value']} | {r['man']} | `{r['mpn']}` | {r['pkg']} | {r['note']} |")
    print(f"{len(rows)} lines, {sum(r['qty'] for r in rows)} parts -> {os.path.relpath(OUT_CSV, ROOT)}", file=sys.stderr)


if __name__ == "__main__":
    main()
