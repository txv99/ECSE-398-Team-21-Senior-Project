# FuncGenPCB UART2 link: wiring and command protocol

A second ESP32 (the "remote") can set the generator's waveform over a serial link. On the FuncGenPCB side, `FuncGenControl` handles the link. There are two remotes:
- **The team's touchscreen board (E32R35T)**: the firmware in `src/` of the ECSE-398-Team-21-Senior-Project repo (`Nick` branch). See `FUNCGEN-LINK.md` at that repo's root. Its link pins are **GPIO21 (TX)** and **GPIO32 (RX)**, because its GPIO16/17 drive the RGB LED.
- **`FuncGenRemote`**: a bare DevKit sketch for bench testing. Its link pins are GPIO17 (TX) and GPIO16 (RX).

## Wiring

| Signal | FuncGenPCB ESP32 | DevKit label | FuncGenPCB socket | Connects to (remote ESP32) |
| --- | --- | --- | --- | --- |
| TX | GPIO17 | TX2 | J5 pin 7 | Remote **RX**: touchscreen GPIO32 (P4 pin 2), or GPIO16 on `FuncGenRemote` |
| RX | GPIO16 | RX2 | J5 pin 6 | Remote **TX**: touchscreen GPIO21 (P3 pin 4), or GPIO17 on `FuncGenRemote` |
| GND | GND | GND | already wired | Remote GND (**required**): touchscreen P4 pin 4 |

- Both ends use 3.3 V logic, so no level shifter is needed.
- These pads have no PCB traces. Wire them by hand.
- The pin mapping was inferred by matching the PCB netlist to the DOIT 30-pin layout. With power off, check that your DevKit's silkscreen shows **RX2 and TX2 at the 6th and 7th pins up from 3V3** on that header.
- Before you flash over the DevKit's USB while the FuncGenPCB is powered, **open J17**. Otherwise USB 5 V and +5V_SYS are tied together, unless the DevKit has a diode between USB 5 V and its 5 V pin.
- The link doesn't use GPIO 13, 14, 18, 23, 25, 26, 27, 32, 33, 34, 35, 36 or 39, which the board already uses. UART0 (GPIO1/3) stays the USB debug console.

## Serial settings

**115200 baud, 8 data bits, no parity, 1 stop bit (8N1)**, no flow control. Each message is one ASCII line ending in `\n`. A `\r` is ignored. Lines longer than 128 characters are dropped.

## Remote → FuncGen: commands

The remote sends the same commands you can type in the FuncGen's USB Serial Monitor:

| Command | Effect | Range |
| --- | --- | --- |
| `f <hz>` | Set frequency and keep the shape | 0 to 1000000 (decimals allowed, e.g. `f 440.5`); resolution is about 0.093 Hz. Capped at 1 MHz for the output stage. |
| `sin` / `tri` | Set the shape and keep the frequency | |
| `p <code>` | Amplitude (digipot wiper) | 0 to 255, about code/256 of full DDS amplitude |
| `v <volts>` | Offset DAC A voltage at TP19 | 0 to 2.4999 |
| `c <code>` | Offset DAC A raw code | 0 to 65535 |
| `relay on` / `relay off` | Gain relay | Keep it off until the amplifier is characterized |
| `out on` / `out off` | DDS output. `off` holds the AD9833 in RESET, so TP13 sits at its mid-scale DC level with no AC. Frequency, shape, amplitude and offset are kept. | Default on |
| `hb on` / `hb off` | 1 s `FG` heartbeat | Default on |
| `s` | Request status only | |
| `1 2 t l m h z d` | Bench-Guide presets | See Bench-Guide.md |

Commands are lower case. Multi-letter words are not case-sensitive.

## FuncGen → remote: replies

| Line | When |
| --- | --- |
| `ST,<hz>,<SIN\|TRI>,<wiper>,<dac code>,<dac volts>,<relay 0\|1>,<out 0\|1>` | After every accepted command, after `s`, and once at power-up |
| `ERR <reason>` | The command was rejected (out of range or unknown). Nothing was changed. |
| `FG,<millis>,<counter>` | Once per second while the heartbeat is on (acceptance test / link-alive check) |

Example exchange:

```
remote -> f 2500
FG     <- ST,2500.042,SIN,128,0,0.0000,0,1
remote -> p 300
FG     <- ERR Usage: p <0-255>
remote -> tri
FG     <- ST,2500.042,TRI,128,0,0.0000,0,1
FG     <- FG,15000,14
```

Parse `ST` fields by position and ignore any extra trailing fields, so new fields can be added later. `<out>` was added this way.

`<hz>` is the frequency the AD9833 actually produces, after rounding to its tuning word.

The FuncGen only *sends* SPI writes; the chips can't be read back. An `ST` line therefore confirms the command was received and sent to the chips, not that the analog output changed. Check the output with the scope.

The FuncGen never runs a received line that starts with `ST,`, `FG,`, `ERR` or `OK`. It only echoes it. This stops two boards that echo each other from looping forever.

## FuncGen USB console while linked

- Every line received from the remote is printed as `RX: <line>`.
- Every reply sent to the remote is printed as `TX: <line>`. Heartbeats are left out so they don't flood the console.
- Typed USB commands still work and print the human-readable status. They don't send anything on the link.

## Firmware API (FuncGenControl/link.h)

```cpp
void link_begin();                        // Serial2.begin(115200, SERIAL_8N1, 16, 17)
void link_send(const char *msg);          // sends msg + '\n'
bool link_poll(char *buf, size_t len);    // non-blocking; true when a full line is in buf
```

The main loop is non-blocking: it reads USB and the link one character at a time, and the heartbeat runs on a `millis()` timer. The only delays are in `setup()`.

## Acceptance test

1. Flash `FuncGenControl` to the FuncGenPCB ESP32 and `FuncGenRemote` to the other ESP32. Wire them as shown above.
2. Scope on J5 pin 7 (GPIO17), 1 V/div, 2 ms/div, trigger on the falling edge. Expect one burst per second. The line idles high at 3.3 V, and each bit lasts 8.68 µs.
3. In the remote's Serial Monitor, expect `FG> FG,<millis>,<counter>` once per second, plus an `ST` line after reset.
4. In the remote's Serial Monitor, type `f 10000`. The FuncGen console shows `RX: f 10000` and `TX: ST,...`. The remote prints the parsed status, and TP13 shows a 0.1 ms period.
5. Repeat Bench-Guide/NEXT-STEPS checks 3a–3h with USB commands to confirm that the DDS, pot, DAC and relay still work.
