# FuncGenPCB bring-up test log

**Last updated:** 2026-11-30
**Status:** DDS, digital pot and offset DAC verified. Preamp check (step 4A) is in progress: the signals look fuzzy, cause not yet found.

| Stage | Result |
| --- | --- |
| Toolchain and firmware upload | ✅ Working |
| Power rails | ✅ Checked before testing |
| DDS (U12): waveform and frequency control | ✅ Pass |
| Digital pot (U6): amplitude control | ✅ Pass |
| Offset DAC (U9) | ✅ Pass |
| Bias amplifier (TP17) | ✅ Pass: TP17 = 2 × TP19 |
| Preamp (TP14), step 4A | ⚠️ In progress: fuzzy signals |
| Final amplifier (J19, TP16/TP18), relay | ⏳ Not started |

---

## 1. Test setup

| Item | Details |
| --- | --- |
| Controller | ESP32 DevKit V1 (30-pin), board setting **ESP32 Dev Module** |
| Firmware | `FuncGenControl/FuncGenControl.ino` (accepts all the Bench-Guide commands, plus `f`, `p`, `v`, `c`, `relay`, `s`) |
| Toolchain | Arduino IDE 2, esp32 by Espressif Systems 4.0.0 |
| Serial port | `/dev/cu.usbserial-0001`, 115200 baud, Newline line ending |
| Board power | Bench +12 V (current-limited) on the system side of J3; J3 removed, J6 disconnected, J17 open |
| Oscilloscope | Rigol **DS1102Z-E** (2-channel, 100 MHz, 1 GSa/s), 10× probes, ground at TP6 |
| DC measurements | DMM, referenced to TP6 |
| Jumpers | J18 open for the DDS tests, fitted from the pot test on. **J19 open** throughout. |
| Relay | Off (GPIO33 LOW) throughout |

### Setup problems fixed
| Problem | Cause | Fix |
| --- | --- | --- |
| ESP32 boards missing from Boards Manager | Only the Teensy URL was in the additional boards URLs | Installed the Espressif core with the IDE's built-in arduino-cli. **Still to do:** add `https://espressif.github.io/arduino-esp32/package_esp32_index.json` in IDE Settings |
| `Could not open usb:1100000` | A Teensy-style port was selected | Selected `/dev/cu.usbserial-0001` |
| `This chip is ESP32, not ESP32-S3` | ESP32S3 Dev Module was selected | Selected **ESP32 Dev Module** |

---

## 2. DDS: AD9833 (U12), output at TP13

**Setup:** J18 open. Command `1` (1 kHz sine). CH1 on TP13, DC coupled, 200 mV/div, 200 µs/div.

| Measurement | Measured | Expected | Result |
| --- | --- | --- | --- |
| Frequency / period | 1.00 kHz / 1.000 ms | 999.958 Hz (closest to 1 kHz the 25 MHz clock allows) | ✅ |
| Amplitude (Top − Base) | **591 mV** | ≈ 0.6 V | ✅ |
| Vpp (Max − Min) | 672 mV | ≈ 0.6–0.65 V | ✅ Max and Min include noise on the peaks |
| Max / Min | 688 mV / 16 mV | ≈ 0.65 V / ≈ 0.04 V | ✅ |
| DC bias (Vmid) | 350 mV | ≈ 0.3–0.35 V | ✅ |
| Duty cycle (+/−) | 50.80 % / 49.20 % | 50 / 50 | ✅ Symmetric |
| RMS (one period) | 412 mV | ≈ 409 mV (calculated from 0.35 V DC + 0.3 V peak) | ✅ |

Notes:
- **Amp (591 mV) is the amplitude figure to report.** Vpp and Min are pulled out by noise on the peaks.
- **Leave out Overshoot (7.15 %), Rise and Fall for a sine.** The scope calculates them as if it were a square wave.
- **Avg (376 mV) reads high** because the screen shows 2.4 cycles, not a whole number. Use Vmid (350 mV) for the DC bias.
- **Frequency and shape changes** (`2`, `t`, `f …`) were reported as working ("sine waves looking good"). Fill in which screenshots were saved:

| Shot | Command | Observed | Saved? |
| --- | --- | --- | --- |
| A1 | `1`: 1 kHz sine | Matches the table above | |
| A2 | `t`: 1 kHz triangle | | |
| A3 | `2`: 2 kHz sine | | |
| A4–A7 | `f 10`, `f 100000`, `f 1000000` | | |
| B1 | FFT of 1 kHz sine | First attempt unusable (25 kHz/div span). Redo at 5 ms/div, AC coupling, Center 5 kHz, 1 kHz/div | |
| B3 | Frequency counter | | |
| C1 | 25 MHz clock at Y1 pin 3 | | |
| C2 | SPI at U12 (FSYNC/SCLK, then FSYNC/SDATA) | | |

---

## 3. Digital pot: MCP41010 (U6), wiper at TP15

**Setup:** Power off, fit J18, power on. CH1 on TP13, CH2 on TP15, both 10× DC, with Vamp and Vavg measured on both.

**Result: ✅ Pass.** At code 128 (`m`, also the power-on default), TP15 was about half of TP13. Every other code (`p 0`, `l`, `h`, `p 255`, `m`) changed TP15 as expected. The ESP32 can set the pot over SPI through the U7 level translator.

Fill in from the scope:

| Command | Code | Expected ratio | Vamp TP13 | Vamp TP15 | Measured ratio |
| --- | --- | --- | --- | --- | --- |
| `p 0` | 0 | ≈ 0 % | | | |
| `l` | 64 | ≈ 25 % | | | |
| `m` | 128 | ≈ 50 % | 576 mV | 266 mV | 46.2 % (DC: 184/338 mV = 54.4 %) |
| `h` | 192 | ≈ 75 % | | | |
| `p 255` | 255 | ≈ 99.6 % | | | |

With J18 fitted, TP13's amplitude dropped from 591 mV to 576 mV (−2.5 %) because of the pot's load. That's expected. Full results with screenshots are in [TEST-RESULTS.md](TEST-RESULTS.md).

---

## 4. Offset DAC: DAC80502 (U9), output at TP19

**Setup:** DMM between TP19 and TP6. J19 open.

**Result: ✅ Pass.** Every reading matched the expected value **Vout = code × 2.5 V / 65536** (internal reference, gain 1).

| Command | Expected TP19 | Measured |
| --- | --- | --- |
| `z` | 0.000 V | Matches |
| `v 0.25` | 0.250 V | Matches |
| `v 0.5` | 0.500 V | Matches |
| `d` | 1.250 V | Matches |
| `v 2.0` | 2.000 V | Matches |
| `v 2.45` | 2.450 V | Matches |
| `z` | 0.000 V | Matches |

---

## 5. Bias amplifier output at TP17

**Setup:** DMM between TP17 and TP6.

**Result: ✅ Pass.** The stage has a gain of exactly 2 with no offset: **TP17 = 2 × TP19**, covering 0 to about 4.9 V over the DAC's range.

| Command | TP19 | TP17 measured | TP17 ÷ TP19 |
| --- | --- | --- | --- |
| `z` | 0.000 V | ≈ 0 V (as expected) | — |
| `v 0.5` | 0.500 V | 1.0 V | 2.0 |
| `d` | 1.250 V | 2.5 V | 2.0 |
| `v 2.0` | 2.000 V | 4.0 V | 2.0 |
| `v 2.45` | 2.450 V | ≈ 4.9 V (as expected) | 2.0 |

`d` puts TP17 at 2.5 V, the middle of its range. That makes it the most likely **zero-offset** point for the final amplifier, which step 4C will confirm.

---

## 6. Open issue: preamp check (step 4A)

**Setup:** J19 open. Commands `1`, `p 32`, `d`. CH1 on TP15, CH2 on TP14.

**What was seen:** both signals looked fuzzy. Not yet diagnosed.

**Plan for the next session, in order:**
1. **Trigger (most likely cause).** At `p 32`, TP15 only spans about 0–90 mV, so the trigger level used earlier (about 350 mV) is above the whole signal. Check that the top-left of the screen says **T'D** and not AUTO. Press the **LEVEL** knob to set it to 50%, and set CH1 to 20 mV/div.
2. **Identify the fuzz.** Zoom to 50 ns/div and press **Stop**:
   - Ripples about 40 ns apart (25 MHz): DDS clock coupling into the signal.
   - Spikes at a regular interval of µs: switching noise from the power converters.
   - A steady wiggle on TP14 that's still there at `p 0`: **the preamp is oscillating. Don't fit J19 until it's fixed.**
   - Random fuzz: ordinary noise.
   - Also try **BW Limit → 20M** on the channel menu. If the fuzz mostly disappears, it's above 20 MHz.
3. **Probe pickup.** Clip the probe tip to TP6 with its own ground. If the fuzz is still there, it's coming through the probe, not the circuit. Replace the clip ground lead with the probe's ground spring.
4. **Clean display:** Acquire → **High Res** or **Average** for screenshots and measurements.
5. Then finish 4A:
   - Preamp gain = Vamp(TP14) ÷ Vamp(TP15)
   - DC level at TP14
   - Highest pot code before TP14 clips
   - Oscillation check at `p 0`

---

## 7. Remaining steps

- [ ] Finish 4A (preamp, J19 open)
- [ ] 4B: power off, fit J19. After power-up, **send `p 32` straight away** (the firmware boots at code 128), then `d`. Measure gain and DC level at TP16, and check whether the output is inverted.
- [ ] 4C: at `p 0`, sweep `v` and measure TP16's DC level. Work out the `v` setting that gives 0 V at the output.
- [ ] 4D: bandwidth sweep at TP16 (100 Hz–1 MHz, find the −3 dB point). Check TP18 matches TP16 with no load. Only then test `relay on` at a small amplitude.
- [ ] Merge into the main firmware. Chip selects move to GPIO 27/25/26. Replace the second pot in `analogctrl.cpp` with the DAC80502 code. Move the old button (GPIO25) and analog input (GPIO33). Details are in [NEXT-STEPS.md](NEXT-STEPS.md) step 5.
- [ ] Add the Espressif boards URL in Arduino IDE Settings.

## Startup state for the next session
1. Power on the bench supply, then plug in the ESP32. The firmware boots with: 1 kHz sine, pot at code 128, DAC at 0 V, relay off.
2. Before probing the preamp, send `p 32` and `d`.
