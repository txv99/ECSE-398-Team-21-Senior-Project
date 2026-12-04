# FuncGenPCB ESP32: what to do next

This folder contains two sketches. Both drive the same three chips: the AD9833 DDS (U12), the MCP41010 pot (U6) and the DAC80502 (U9).

| Sketch | Use it for |
| --- | --- |
| `FuncGenBringup/FuncGenBringup.ino` | The original minimal test from `Bench-Guide.md` |
| `FuncGenControl/FuncGenControl.ino` | **Recommended.** All the same keys, plus any frequency, amplitude or offset, a status readout and relay control. Also accepts the same commands from a second ESP32 over UART2 (GPIO17 TX, GPIO16 RX) |
| `FuncGenRemote/FuncGenRemote.ino` | Runs on the **second** ESP32. Forwards what you type to the FuncGen over UART2 and parses its replies. A starting point for your own controller code |

`Bench-Guide.md` is still the reference for wiring, jumpers and test points. This file gives the order to do things in.

---

## Step 0: Install the toolchain (one time)

**Done on this Mac (esp32 by Espressif Systems 4.0.0 installed; both sketches compile).** To keep it updatable from the IDE:

1. Restart Arduino IDE so it picks up the new boards.
2. In **Arduino IDE → Settings**, *Additional boards manager URLs*, add this on a new line (keep the Teensy one):
   `https://espressif.github.io/arduino-esp32/package_esp32_index.json`
3. Boards Manager search **esp32** now shows **esp32 by Espressif Systems** as installed.
4. Plug the ESP32 into the Mac by USB and look under **Tools → Port** for something like `/dev/cu.usbserial-XXXX` or `/dev/cu.wchusbserial-XXXX`.
   - If no port appears, install the USB-serial driver for the chip on your module. The chip next to the USB connector is either a **CP2102** (Silicon Labs CP210x driver) or a **CH340** (WCH CH34x driver). Also try a different cable, because many USB cables carry power only.

## Step 1: Pre-power checks (power off)

- [ ] Compare the ESP32 module labels against the pin table in Bench-Guide §2: GPIO 18, 23, 27, 25, 26, 33. If any differ, edit the `constexpr` pin lines at the top of the sketch.
- [ ] **J3 removed** and **J6 (USB-C) disconnected**.
- [ ] **J17 open**, so the ESP32 USB does not back-feed the board's +5 V.
- [ ] **J18 and J19 open**, BNC unloaded, scope at high impedance with a 10× probe.
- [ ] Bench supply set to **+12 V** with a current limit. Connect it to the **system side of J3** (J3 pin 2; confirm continuity to TP3), with the return to GND.

## Step 2: Power up and upload

1. Turn on the bench +12 V, then plug in the ESP32 USB.
2. Measure **TP10 ≈ 5 V** and **J5 pin 1 ≈ 3.3 V**. Stop if either is wrong.
3. In Arduino IDE, open `FuncGenControl/FuncGenControl.ino`.
4. Select **Tools → Board → esp32 → ESP32 Dev Module** and the port from Step 0.
5. Click **Upload**. If it hangs at `Connecting....`, hold the module's **BOOT** button until uploading starts.
6. Open **Serial Monitor**, set it to **115200 baud** with the **Newline** line ending, and press the module's **EN/RST** button. The menu and a status block should print.

## Step 3: Test one stage at a time

Type each command and press Enter. "Sent ..." only confirms the ESP32 transmitted the command. The scope or meter is the real check.

| # | Setup | Probe | Command | Pass if |
| --- | --- | --- | --- | --- |
| 3a | J18 open | TP13, DC, 200 µs/div, 200 mV/div | (boot) | ~0.6 Vpp sine at 1 kHz (1 ms period) with positive DC bias |
| 3b | | TP13 | `2` | Period drops to 0.5 ms |
| 3c | | TP13 | `t`, then `1` | Triangle, then back to sine |
| 3d | | TP13 | `f 10000` | 0.1 ms period (confirms arbitrary-frequency control) |
| 3e | **Power off, fit J18**, power on | TP13 vs **TP15** | `l`, `m`, `h` | TP15 amplitude ≈ 25 %, 50 %, 75 % of TP13 |
| 3f | | TP15 | `p 0`, `p 255` | Near zero, then near full TP13 amplitude |
| 3g | DC meter, TP19 to TP6 | TP19 | `z`, `d`, `z` | ≈ 0 V, ≈ 1.250 V, ≈ 0 V |
| 3h | | TP19 | `v 0.5`, `v 2.0` | ≈ 0.500 V, ≈ 2.000 V |

Write down the measured values for your report. Type `s` at any time to see what the ESP32 last sent.

If a stage fails, see the troubleshooting paragraph at the end of Bench-Guide §4 for which chip pins to probe, starting at 10 µs/div and triggering on the falling chip-select edge.

## Step 4: Amplifier bring-up (after 3a–3h pass)

1. Power off. Probe **TP14** (preamp link) **before** fitting J19.
2. Fit J19 with power off. Use a small amplitude (`p 32`) and check **TP16** (final amp output) and **TP18** (BNC side of the series resistor).
3. Sweep `v` (for example `v 0.5`, `v 1.25`, `v 2.0`) while watching **TP17** (bias amp) and TP16. Record how the DAC voltage maps to the output DC offset.
4. Only after the gain and offset are characterized with the relay off, try `relay on` at a small amplitude, compare the gain, then send `relay off`.
5. Sweep frequency (`f 100`, `f 10000`, `f 100000`, `f 1000000`) and record the amplitude at TP16 to get the amplifier's bandwidth.

Always change jumpers with the power off.

## Step 4b: Remote control from a second ESP32 over UART2

See `LINK-PROTOCOL.md` for wiring, the command set and the acceptance test. In short:

1. With power off, wire FuncGen **GPIO17 (TX2, J5 pin 7) → remote RX**, FuncGen **GPIO16 (RX2, J5 pin 6) ← remote TX**, and connect GND to GND. Check the RX2/TX2 silkscreen first.
2. Flash `FuncGenRemote` to the second ESP32. Keep J17 open whenever the FuncGen DevKit is on USB.
3. In the remote's Serial Monitor (115200, Newline), expect an `FG,...` heartbeat every second. Type `f 10000`, `tri` or `p 64`. Each accepted command returns an `ST,...` line. The FuncGen's own console logs `RX:` and `TX:` lines.
4. `hb off` stops the heartbeat once you no longer need it.

## Step 5: Firmware layout in the team repo

In the team repo (ECSE-398-Team-21-Senior-Project, `Nick` branch) these sketches live in `funcgen-pcb-firmware/`. `FuncGenControl` is the FuncGenPCB's firmware. The repo's `src/` is now the touchscreen controller (E32R35T), which sends commands to `FuncGenControl` over the UART link. The old breadboard-era firmware that used to be in `src/` (MCP41010 pots, GPIO 5/16/17 chip selects, OLED) has been removed. It is still in the git history, but its pins conflict with this board, so don't use it here.

Before adding the PCB's buttons and pots (GPIO 13, 14, 36, 39 and 34, 35, 32) to `FuncGenControl`, keep the pins it already uses: 18, 23, 25, 26, 27, 33, plus 16/17 for the link.
