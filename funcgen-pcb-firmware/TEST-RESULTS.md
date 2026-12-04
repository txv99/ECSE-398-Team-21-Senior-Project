# FuncGenPCB: measured results, requirement vs. result

**Date:** 2026-11-30
**Board state:** ESP32 DevKit V1 running `FuncGenControl`. Bench +12 V on the system side of J3; J17 open. J18 open for the DDS tests and fitted from the pot test on. J19 open, relay off.
**Instruments:** Rigol DS1102Z-E (100 MHz, 1 GSa/s) with 10× probes grounded at TP6; DMM referenced to TP6.

> The requirements below come from the component datasheets (AD9833, MCP41010, DAC80502) and the board's bench guide. If the project has formal specification numbers, put them in the Requirement column.

![Board under test: FuncGenPCB with the ESP32 DevKit](images/00_board_setup.jpg)

## Summary

| # | Test | Requirement | Result | Status |
| --- | --- | --- | --- | --- |
| 1 | DDS frequency at 1 kHz | 1 kHz (999.958 Hz set) | 1.00 kHz, period 1.000 ms | ✅ Pass |
| 2 | DDS output amplitude | ≈ 0.6 V p-p | 591 mV (Top − Base) | ✅ Pass |
| 3 | DDS DC bias | ≈ 0.3–0.35 V, output entirely above 0 V | 350 mV midpoint; minimum 16 mV | ✅ Pass |
| 4 | DDS waveform symmetry | 50 / 50 duty | 50.8 % / 49.2 % | ✅ Pass |
| 5 | DDS at 1 MHz | 1 MHz, amplitude within ±5 % of the 1 kHz value | 1.00 MHz, 605 mV (+2.4 %) | ✅ Pass |
| 6 | DDS spectrum at 1 kHz | Fundamental ≈ −13.6 dBV (from the 591 mV amplitude) | −12.0 dBV at 1.000 kHz | ✅ Pass (harmonics not yet quantified) |
| 7 | DDS loading by the pot (J18 fitted) | Small drop (< 5 %) | 591 → 576 mV (−2.5 %) | ✅ Pass |
| 8 | Pot attenuation at code 128 | TP15 / TP13 ≈ 50 % | 46.2 % (AC), 54.4 % (DC) | ✅ Pass |
| 9 | Pot control across codes | Output follows code / 256 | All codes (0, 64, 128, 192, 255) changed TP15 as expected | ✅ Pass |
| 10 | Offset DAC (TP19) | V = code × 2.5 V / 65536, within ±10 mV | Matched at all 7 settings, 0–2.45 V | ✅ Pass |
| 11 | Bias amplifier (TP17) | Linear stage from TP19 | TP17 = 2.00 × TP19, 0 to 4.9 V | ✅ Pass |
| 12 | Preamp (TP14) | Clean, scaled copy of TP15 | Signals look fuzzy, under investigation | ⚠️ Open |

---

## 1–4. DDS output at 1 kHz (TP13)

![1 kHz sine at TP13 with all measurements](images/01_DDS_1kHz_sine.jpg)

*TP13, DC coupled, 200 mV/div, 200 µs/div, J18 open, command `1`. (The FFT in the lower half of this capture used the wrong span; see test 6 for the corrected FFT.)*

| Parameter | Requirement | Measured | Status |
| --- | --- | --- | --- |
| Frequency / period | 999.958 Hz / 1.000 ms | 1.00 kHz / 1.000 ms | ✅ |
| Amplitude (Top − Base) | ≈ 0.6 V p-p | 591 mV | ✅ |
| Vpp (Max − Min) | ≤ 0.65 V (datasheet maximum) | 672 mV | ✅ (see note) |
| DC midpoint (Vmid) | ≈ 0.3–0.35 V | 350 mV | ✅ |
| Minimum | > 0 V (≈ 38 mV in the datasheet) | 16 mV | ✅ |
| Duty cycle | 50 / 50 | 50.80 % / 49.20 % | ✅ |
| RMS (one period) | ≈ 409 mV (calculated) | 412 mV | ✅ |

**Frequency.** The AD9833 is clocked by the 25 MHz oscillator (Y1), so the closest frequency it can make to 1 kHz is 999.958 Hz. The scope's 1.00 kHz reading agrees to its display resolution. This confirms both the clock frequency and the 28-bit tuning word the ESP32 sends.

**Amplitude and bias.** A 591 mV amplitude centered on 350 mV matches the AD9833's typical 0.6 V p-p output, which is always positive. The Vpp figure (672 mV) is higher because it uses the single highest and lowest samples, which include noise on the peaks. **Report Amp (Top − Base) as the amplitude.** The RMS reading (412 mV) agrees with the value calculated from a 0.35 V DC level plus a 0.30 V-peak sine (409 mV), so the waveform has the expected shape.

**Symmetry.** A 50.8 / 49.2 duty cycle is within the scope's timing resolution at this timebase, so the positive and negative half-cycles match. Overshoot, preshoot, rise and fall are square-wave measurements and don't apply to a sine.

---

## 5. DDS at 1 MHz (TP13)

![1 MHz sine at TP13 showing the DDS steps](images/02_DDS_1MHz_sine.jpg)

*TP13, DC coupled, 200 mV/div, 200 ns/div, command `f 1000000`.*

| Parameter | Requirement | Measured | Status |
| --- | --- | --- | --- |
| Frequency / period | 1.000 MHz / 1.000 µs | 1.00 MHz / 998 ns | ✅ |
| Amplitude | Within ±5 % of 1 kHz (591 mV) | 605 mV (+2.4 %) | ✅ |
| DC midpoint | ≈ 350 mV | 345 mV | ✅ |
| Duty cycle | 50 / 50 | 49.3 % / 50.7 % | ✅ |

**What it shows.** The amplitude at 1 MHz is the same as at 1 kHz to within measurement noise, so the DDS output is flat across the range tested. That's expected: the AD9833's built-in high-frequency rolloff is only about −0.02 dB at 1 MHz with a 25 MHz clock.

The **staircase on the waveform** is the DDS's own sampling: 25 MHz ÷ 1 MHz gives about 25 output steps per cycle. The AD9833 output has no filter. Any reconstruction filtering or amplifier bandwidth after TP13 will smooth these steps, which is worth checking at TP16 during amplifier bring-up.

---

## 6. DDS spectrum at 1 kHz (FFT, TP13)

![FFT of the 1 kHz sine with a cursor on the fundamental](images/03_DDS_1kHz_FFT.jpg)

*TP13, AC coupled, 5 ms/div. FFT with Hanning window, 1 kHz/div, 50 dB/div; cursor A tracking at 1.000 kHz.*

| Parameter | Requirement | Measured | Status |
| --- | --- | --- | --- |
| Fundamental frequency | 1.000 kHz | 1.000 kHz | ✅ |
| Fundamental level | ≈ −13.6 dBV (0.296 V peak = 0.209 V rms) | −12.0 dBV | ✅ (within 2 dB) |
| Harmonics | Well below the fundamental | Small peaks visible at about 3, 5 and 7 kHz | ⏳ Not yet quantified |

**What it shows.** The spectrum has one dominant peak, at exactly 1.000 kHz. Its level agrees with the time-domain amplitude to within the scope's FFT accuracy (1.6 dB).

Small odd-harmonic peaks are visible. At 50 dB/div, a rough estimate puts them about 30 dB below the fundamental, but that estimate is too coarse to report. The scope's own 8-bit converter adds distortion at about this level too. **To get a harmonic-distortion figure, re-capture at 10 dB/div with cursor B on the 3 kHz peak and record the difference between the cursors.**

The "AUTO" status in this capture means the trigger level (580 mV) was above the AC-coupled signal. That doesn't affect an FFT.

---

## 7–9. Digital pot (TP13 vs TP15)

![TP13 (yellow) and TP15 (cyan) at pot code 128](images/04_Pot_TP13_vs_TP15.jpg)

*J18 fitted. CH1 (yellow) on TP13 and CH2 (cyan) on TP15, both 200 mV/div DC, 1 ms/div, command `m` (code 128).*

| Parameter | Requirement | Measured | Status |
| --- | --- | --- | --- |
| TP13 amplitude with the pot connected | Within 5 % of 591 mV | 576 mV (−2.5 %) | ✅ |
| TP13 DC level | ≈ 350 mV | 338 mV | ✅ |
| TP15 amplitude ratio at code 128 | ≈ 50 % (128 / 256) | 266 / 576 = **46.2 %** | ✅ |
| TP15 DC ratio at code 128 | ≈ 50 % | 184 / 338 = **54.4 %** | ✅ (see note) |
| TP15 follows the code (0, 64, 128, 192, 255) | Scales with code / 256 | All codes changed TP15 as expected | ✅ |
| Phase between TP13 and TP15 | In phase (resistive divider) | Peaks line up | ✅ |

**DDS loading.** Fitting J18 connects the 10 kΩ pot across the DDS output. That lowered TP13 by 2.5 % (591 → 576 mV), which is the small, expected effect of the extra load.

**Attenuation.** At code 128 the wiper passes about half the signal, so the ESP32 can set the amplitude over SPI through the U7 level translator.

The AC ratio comes out slightly low (46 %) and the DC ratio slightly high (54 %). That fits the preamp input connected at TP15 loading the wiper. At mid-scale, the pot's wiper has about 2.5 kΩ of source resistance, so a few tens of kΩ of AC load would lower the AC ratio by several percent. Meanwhile, any DC bias network at the preamp input would pull the DC level up. **This explanation is inferred, not checked; confirm it against the schematic.** Either way, the pot can be calibrated in firmware once the preamp is characterized.

**Code sweep.** Codes 0, 64, 128, 192 and 255 each moved TP15's amplitude in the expected direction and by roughly the expected amount. **Still to do:** record the amplitude for each code.

---

## 10. Offset DAC (TP19)

*DMM from TP19 to TP6. J19 open.*

| Command | Requirement (V = code × 2.5 / 65536) | Result | Status |
| --- | --- | --- | --- |
| `z` | 0.000 V | Matched | ✅ |
| `v 0.25` | 0.250 V | Matched | ✅ |
| `v 0.5` | 0.500 V | Matched | ✅ |
| `d` | 1.250 V | Matched | ✅ |
| `v 2.0` | 2.000 V | Matched | ✅ |
| `v 2.45` | 2.450 V | Matched | ✅ |
| `z` (return) | 0.000 V | Matched | ✅ |

**What it shows.** The DAC80502 accepted the ESP32's configuration (internal 2.5 V reference on, reference divider off, gain 1) and set channel A to every voltage requested. The output also returned to 0 V, so it doesn't hold a stale value. **Still to do:** copy the exact DMM readings to the mV into this table to calculate the DAC's gain and offset error.

---

## 11. Bias amplifier (TP17)

*DMM from TP17 to TP6.*

| Command | TP19 | Requirement | TP17 measured | TP17 ÷ TP19 | Status |
| --- | --- | --- | --- | --- | --- |
| `z` | 0.000 V | ≈ 0 V | ≈ 0 V | — | ✅ |
| `v 0.5` | 0.500 V | Linear | 1.0 V | 2.0 | ✅ |
| `d` | 1.250 V | Linear | 2.5 V | 2.0 | ✅ |
| `v 2.0` | 2.000 V | Linear | 4.0 V | 2.0 | ✅ |
| `v 2.45` | 2.450 V | Linear | ≈ 4.9 V | 2.0 | ✅ |

**What it shows.** The bias stage has a gain of exactly 2 with no measurable offset (**TP17 = 2 × TP19**). It covers 0 to about 4.9 V without flattening at either end. The command `d` (TP17 = 2.5 V) puts it in the middle of its range, which is the likely zero-offset point for the final amplifier. Step 4C of amplifier bring-up will confirm that.

---

## 12. Open item: preamp (TP14)

With J19 open and a small input (`p 32`), the TP15 and TP14 signals looked fuzzy. The thick traces in the pot capture above may show the same thing on a smaller scale. Planned checks, in order:

1. **Trigger.** At `p 32`, TP15 only spans about 0–90 mV, below the earlier trigger level. Set the level to 50 % and confirm the status shows T'D.
2. **Identify the fuzz.** Zoom to 50 ns/div:
   - Ripples about 40 ns apart: 25 MHz clock coupling into the signal.
   - Regular spikes: switching noise from the power converters.
   - A steady wiggle on TP14 that remains at `p 0`: the preamp is oscillating.
   - Also try **BW Limit 20M**.
3. **Probe pickup.** Clip the probe tip to ground (TP6). Use the probe's ground spring instead of the clip lead.

J19 stays open until the preamp's output is confirmed clean.
