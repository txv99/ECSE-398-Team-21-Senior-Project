# Controlling the FuncGenPCB from this touchscreen board

This board's touchscreen and Wi-Fi page can set the FuncGenPCB's waveform over a 3-wire UART link. The FuncGenPCB's ESP32 must run the `FuncGenControl` sketch in [funcgen-pcb-firmware/](funcgen-pcb-firmware/). The command protocol is in [funcgen-pcb-firmware/LINK-PROTOCOL.md](funcgen-pcb-firmware/LINK-PROTOCOL.md).

## Wiring

GPIO16 and GPIO17 (the usual UART2 pins) drive this board's RGB LED and aren't on any header, so the link uses two header pins instead. Pin numbers below come from the E32R35T schematic. Check pin 1 on your board before wiring.

| Signal | This board (E32R35T) | FuncGenPCB ESP32 DevKit |
| --- | --- | --- |
| TX → RX | **GPIO23**, SPI header **P3 pin 1** (SPI_MOSI) | **GPIO16** (RX2, J5 pin 6) |
| RX ← TX | **GPIO32**, I2C header **P4 pin 2** (IIC_SDA, 10 kΩ pull-up on board) | **GPIO17** (TX2, J5 pin 7) |
| GND | I2C header **P4 pin 4** | GND |

- Use 3.3 V logic on both ends, with no level shifter.
- Don't connect the P4 3.3 V pin (pin 1) to the other board.
- Don't plug an SPI or I2C module into P3 or P4 while the link is wired.
- Leave the SD card slot unused while the link is wired: TX shares GPIO23 with the card's MOSI. The firmware never uses the card, and its chip select (GPIO5) stays high, so an inserted card is ignored.
- Link settings: 115200 baud, 8N1, ASCII lines ending in `\n`. Pins and baud rate are in `src/config.h` (`PIN_LINK_TX`, `PIN_LINK_RX`, `LINK_BAUD`).

## The two control modes

To switch modes, tap **Settings** at the top left of the touchscreen, then under **Controls** choose **FuncGenPCB** or **Local + mirror**. The change applies at once and is saved, so the board boots in the same mode. `FUNCGEN_PCB_MODE` in `src/config.h` only sets the mode for the very first boot. It defaults to FuncGenPCB.

| | FuncGenPCB mode | Local + mirror mode |
| --- | --- | --- |
| Signal source | FuncGenPCB only. This board's DAC pins (GPIO25/26) are switched off. | This board's DAC **and** the FuncGenPCB |
| Frequency | 1 Hz – 1 MHz (the PCB's output stage limit) | 1 Hz – 20 kHz |
| Shape buttons | Sine, Tri, **Relay** (FuncGenPCB gain relay), Arb, ON/OFF | Sine, Tri, Square, Arb, ON/OFF. Square and Arb shapes are not sent to the PCB. |
| Amplitude | % of the DDS output (pot code / 256) | 0–3.3 V of this board's DAC |
| DC level | Offset DAC voltage at TP19, 0–2.5 V | 0–3.3 V of this board's DAC |
| Waveform view | Ideal shape × amplitude preview (no volt scale; the offset is a separate DC path) | What this board's DAC outputs |

When you switch modes, the current settings are adapted:
- The frequency is clamped to the new range.
- Square becomes sine when you enter FuncGenPCB mode.
- The relay turns off when you leave FuncGenPCB mode, because local mode has no relay button.
- Amplitude and DC level keep their 0–255 setting, so their displayed units change.

The web page follows the mode the touchscreen is in.

## Arbitrary demo waveforms

The FuncGenPCB's AD9833 can only make sine, triangle and square. To show something more interesting on a scope, the screen board's own 8-bit DAC can play eight built-in arbitrary shapes. It reads each one from a 256-point lookup table at 256 kS/s:

| Shape | What you see on the scope |
| --- | --- |
| Sawtooth | Linear ramp with a sharp reset |
| Heartbeat | ECG-style P wave, QRS spike and T wave |
| Sinc pulse | sin(x)/x: a main lobe with ringing side lobes |
| AM | 16-cycle carrier inside an 80 % sine envelope |
| Damped ring | A struck-bell sine decaying over 10 cycles |
| Staircase | Eight equal steps, so you can see the DAC settle |
| Fourier sq. | A square built from its first 5 odd harmonics (Gibbs ripple) |
| Chirp | A sweep from 1 to 13 cycles per period |

- **Touchscreen:** tap **Arb** to open a picker with a thumbnail of each shape. While one is playing, the Arb button shows its name. Tap Sine, Tri or Square to leave it.
- **Web page:** use the **Arbitrary** dropdown below the shape buttons.
- **In FuncGenPCB mode,** picking a shape switches to Local + mirror mode first, because only this board can play it. The picker and the page both say this before you choose. The FuncGenPCB keeps its last sine or triangle.
- **Scope:** probe **GPIO25 = I2C header P4 pin 3**, with ground on **P4 pin 4**. This is the same header as the link's RX and GND, and both work at once. Start at 1 kHz with **Amplitude 3.30 V** and **DC level 1.66 V**, at 0.5 V/div and 200 µs/div.
- **Frequency:** 100 Hz to 2 kHz looks best. The table always has 256 points per period, but the DAC samples at a fixed 256 kS/s, so higher frequencies get fewer samples per period. At 20 kHz that is only 12.8, which visibly smears AM, Chirp and Fourier sq. The output is unfiltered, so expect small steps at 8 bits.

To add a shape, add an entry to `Waveform` in `src/waveform.h`, give it a name and label in `src/waveform.cpp`, and add a case to `arbValue()` in `src/dacwave.cpp` that returns one period for t in [0, 1). The table is scaled to fill 0–255 automatically. The touchscreen picker has room for 8 tiles.

## Light and dark theme

- **Touchscreen:** under **Settings → Theme**, choose **Dark** or **Light**. The choice is saved on the board.
- **Web page:** the **Light mode / Dark mode** button at the top right switches the theme. Each browser remembers its own choice. Until you choose, the page follows the device's system setting.

## How settings map to FuncGenPCB commands

`src/funcgenlink.cpp` compares the current settings with what it last sent and sends only what changed. During slider drags it sends at most 25 updates per second.

| Setting on this board | Command sent |
| --- | --- |
| Frequency | `f <hz>` |
| Sine / Triangle | `sin` / `tri` |
| Amplitude (0–255) | `p <code>`: the digipot wiper, the same 0–255 value |
| DC level (0–255) | `c <code × 257>`: the offset DAC code, 0–65535 |
| ON / OFF | `out on` / `out off`. Off holds the AD9833 in reset: no AC, mid-scale DC. |
| Relay button | `relay on` / `relay off` |

The FuncGenPCB answers each command with an `ST,...` status line and sends `FG,...` once per second. The header badge (**PCB LINKED** / **PCB NO LINK**) and the web page show whether anything arrived in the last 2.5 s. The link recovers on its own:
- After it reconnects, everything is sent again.
- If the PCB reports settings that differ from this board's (it rebooted, or someone typed on its USB console), everything is sent again.
- If the PCB's heartbeat is off, this board asks for status every 1.5 s.

The serial monitor logs each command as `[LINK] -> ...`. Rejected commands appear as `[LINK] FuncGenPCB rejected a command: ERR ...`.

## What the numbers mean (and don't)

The FuncGenPCB's amplifier gain and DC-offset transfer haven't been characterized yet, so:
- Amplitude is a percentage of the AD9833's ≈0.6 V p-p output at the pot (TP15), not volts at the BNC.
- DC level is the offset DAC voltage at TP19. TP17 measured 2 × TP19. The offset at the BNC depends on the final amplifier.
- Keep the relay off until the amplifier has been characterized.

## Quick test

1. Flash `FuncGenControl` to the FuncGenPCB ESP32 and this firmware to the screen board, then wire them as shown above.
2. Power both. Within about 2 s the header shows **PCB LINKED** and the serial monitor shows `[LINK] FuncGenPCB connected`, followed by the commands it sent.
3. Tap **Triangle** and type a frequency of 10 kHz. TP13 on the FuncGenPCB shows a 10 kHz triangle. The FuncGenPCB's own USB console logs `RX: tri`, `RX: f 10000.000` and the `TX: ST,...` replies.
4. Unplug the RX wire. After about 2.5 s the badge changes to **PCB NO LINK**. Reconnect it and the settings are sent again.
