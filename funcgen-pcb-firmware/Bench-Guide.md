# FuncGenPCB • ESP32 bench programming guide

Use the sketch in the FuncGenBringup folder with Arduino IDE. The ESP32 runs the firmware. On every reset it sends volatile settings to the AD9833 waveform generator (U12), MCP41010 amplitude pot (U6), and DAC80502 offset DAC (U9). The oscillator, logic buffers, amplifiers and regulators operate in hardware. The gain relay uses one digital output.

## 1. Set up the board

With power off, remove J3 and disconnect the PCB's USB-C input J6. For this procedure apply regulated, current-limited +12 V on the **system side of J3** (J3 pin 2, same net as TP3), with return to board GND. The word “upstream” can refer to either side of the PD switch, so identify the system node by continuity to TP3 first. Keep the converter links in the configuration in which you verified the rails. Power the ESP32 through its programming USB connector, with J17 open to separate USB-supplied VIN from the PCB's +5 V rail. Ground remains common through the module headers. Remove any external PD-programmer wiring from the earlier test.

Start with J18 and J19 open, no load on the BNC and the scope in high impedance. Use TP6 or another verified PCB ground for the probe ground. With the PCB and ESP32 powered, verify the PCB +5 V at TP10 and the ESP32 3V3 supply at J5 pin 1. Y1 uses the latter even though U12 uses +5 V. U7 and U13 translate the pot and DDS inputs to 5 V. U9 accepts the board's 3.3 V SPI signals directly and is strapped to SPI mode.

## 2. Verify the GPIO assignments

These mappings assume the common 30-pin DevKit V1 with EN at J4 pin 1, VIN at J4 pin 15 and 3V3 at J5 pin 1. Compare your module labels to the headers with power off. Use the module's GPIO numbers in code. If a label differs at a stated header position, update the sketch constants first.

| Signal | PCB header | ESP32 GPIO | Destination |
| --- | --- | --- | --- |
| SCLK | J5 pin 9 | 18 | All three peripherals |
| MOSI | J5 pin 15 | 23 | All three peripherals |
| DDS FSYNC | J4 pin 10 | 27 | U13 buffer to U12 pin 8 |
| Pot CS | J4 pin 8 | 25 | U7 buffer to U6 pin 1 |
| DAC SYNC | J4 pin 9 | 26 | U9 pin 7 |
| Gain relay | J4 pin 7 | 33 | Transistor driver; held LOW for this test |

Use the supplied sketch as a separate Arduino project. (The repo's old breadboard-era firmware used GPIO5, 17 and 16 as device selects, a button on GPIO25 and an analog input on GPIO33. All of these conflict with this board, and that firmware has since been replaced; see NEXT-STEPS.md, Step 5.)

## 3. Upload and verify one stage at a time

1. Extract the ZIP. Open FuncGenBringup/FuncGenBringup.ino in Arduino IDE. Select **ESP32 Dev Module**, the Elegoo's USB COM port and **Upload**. Only the bundled SPI library is required. Open Serial Monitor at **115200 baud** and send **?** for the menu. Sending a character triggers a register write; the serial confirmation only confirms transmission.
2. **DDS first, J18 open.** At startup the sketch requests a 1 kHz sine wave. Probe **TP13** (U12 VOUT, J18 pin 2), DC coupled, 10× probe. Start at 200 µs/div and 200 mV/div. The raw output should have a positive DC bias and a nominal swing of roughly 0.6 V peak-to-peak. Send **2**: the period should change from 1 ms to 0.5 ms. Send **t** for 1 kHz triangle, then **1** for the original sine. A frequency change verifies control as well as output.
3. **Digital pot.** Power down, fit J18, and power back up. Leave J19 open. Compare TP13 against **TP15** (wiper). Send lowercase **l**, **m**, **h** in sequence for codes 64, 128 and 192. The AC amplitude at TP15 should increase toward roughly 25%, 50% and 75% of TP13, respectively. Loading can change the exact ratios.
4. **Offset DAC.** Put a DC meter on **TP19** (U9 VOUTA) relative to TP6. Send **z** for near 0 V, **d** for approximately 1.250 V, then **z** again. The DAC uses its internal 2.5 V reference and unity output gain in this sketch. TP17 is the downstream bias amplifier output, so its voltage depends on that stage's transfer function.
5. The three peripheral tests are now complete. For subsequent amplifier bring-up, inspect **TP14** at the preamp link before fitting J19. Change links with power off. TP16 is the final amplifier output and TP18 is the BNC side of its series resistor. Keep the relay de-energized until you have characterized the gain and DC offset with a high-impedance scope.

## 4. How to change the firmware

- **AD9833:** setWave(hz, triangle) computes round(hz × 2^28 / 25,000,000), using Y1 as the master clock. The sketch sends five 16-bit words, MSB first in SPI mode 2. At 1 kHz they are 0x2100 (reset and enable 28-bit writes), 0x69F1 (low 14 bits), 0x4000 (high 14 bits), 0xC000 (zero phase) and 0x2000 (release reset, sine). Use 0x2002 for triangle. The routine restarts phase on each waveform change. The SPI clock is 500 kHz; Y1 independently clocks waveform generation at 25 MHz.
- **MCP41010:** setWiper(code) sends 0x11 and an unsigned 8-bit code under one low CS in SPI mode 0. Use codes 0 through 255. U6 PB0 is grounded and PA0 receives the DDS signal through J18.
- **DAC80502:** writeDac(reg, value) holds SYNC low for one command byte and 16 data bits in SPI mode 2, then raises SYNC. GAIN register 0x04 = 0 selects an undivided reference and unity output gain. With DAC A register 0x08, code = round(Vout × 65536 / 2.5), limited to 0…65535. Example: 0x08 0x80 0x00 for 1.25 V at TP19. Only channel A is routed.
- **Relay:** GPIO33 drives the relay transistor. LOW de-energizes it and HIGH energizes it. Keep the signal level small when characterizing which contact path sets the gain.

If TP13 stays flat, send **1** repeatedly to regenerate SPI traffic. Use the existing Rigol with a 10× probe to check Y1 pin 3 or U13 pin 11 for a continuous 25 MHz clock (start at 20 ns/div). At U12, look for active-low FSYNC on pin 8, SCLK on pin 7 and SDATA on pin 6. On the 500 kHz serial bus, start at 10 µs/div and trigger on the falling edge of FSYNC. If the chip-select pulses exist at J4 but disappear at U12, check U13 power and translation. For the pot, perform the equivalent check at U6 pins 1, 2 and 3. For the DAC, check U9 pins 7, 6 and 8 while sending d or z. These outputs use write-only transactions on this board; use the analog changes to confirm the writes.

## Device references

- [Analog Devices AD9833 programming example](https://www.analog.com/en/resources/app-notes/an-1070.html)
- [Analog Devices AD9833 datasheet](https://www.analog.com/media/en/technical-documentation/data-sheets/ad9833.pdf)
- [Microchip MCP41XXX/42XXX datasheet](https://ww1.microchip.com/downloads/en/devicedoc/11195c.pdf)
- [Texas Instruments DAC80502 datasheet](https://www.ti.com/lit/ds/symlink/dac80502.pdf)
