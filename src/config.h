/**
 * @file config.h
 * @brief Central hardware configuration for the ESP32 function generator.
 *
 * Single source of truth for the DAC pins/sample-rate constants, touchscreen
 * board pins and Wi-Fi AP credentials. The LCD/touch SPI pins are the one
 * exception: TFT_eSPI needs them as build_flags, so they live in platformio.ini.
 */
#pragma once

// ── What this board controls (first-boot default) ───────────────────────────
// The mode is switched at runtime on the touchscreen (Settings) and saved in
// NVS; this only picks the mode used before anything has been saved.
// 1 = FuncGenPCB mode: the touchscreen and web page set the FuncGenPCB (AD9833
//     DDS, digipot amplitude, offset DAC, gain relay) over the UART link below,
//     using its real ranges. This board's own DAC output stays off.
// 0 = Local + mirror mode: the original standalone generator on GPIO25/26, with
//     every change also copied to the FuncGenPCB (square stays local only).
#ifndef FUNCGEN_PCB_MODE
#define FUNCGEN_PCB_MODE 1
#endif

// ── UART link to the FuncGenPCB ESP32 (115200 8N1, see FUNCGEN-LINK.md) ───────
// GPIO16/17 (the usual UART2 pins) drive this board's RGB LED and are not on a
// header, so the link uses two header pins instead:
//   TX = GPIO23: SPI header P3 pin 1 (SPI_MOSI, shared with the unused SD slot,
//                10k pull-up; the SD card ignores it because its CS, GPIO5, stays high)
//   RX = GPIO32: I2C header P4 pin 2 (IIC_SDA, 10k pull-up R34 to 3.3 V)
//   GND:         I2C header P4 pin 4
#define PIN_LINK_TX  23
#define PIN_LINK_RX  32
#define LINK_BAUD    115200UL

// FuncGenPCB offset DAC (DAC80502 channel A): internal 2.5 V reference, gain 1.
// The 0-255 "offset" setting maps to DAC code offset * 257 (0 .. 65535).
#define PCB_DAC_VREF 2.5f

// ── Internal DAC output ───────────────────────────────────────────────────────
// GPIO25 (DAC1) and GPIO26 (DAC2) are the ESP32's only two DAC-capable pins --
// fixed by the silicon, cannot be reassigned. DacWave (dacwave.cpp) drives
// both with the same generated signal via the I2S peripheral's built-in-DAC
// mode, so either pin (or both) can be used as the analog output.
#define PIN_DAC1  25   // DAC_CHANNEL_1 / I2S "right"
#define PIN_DAC2  26   // DAC_CHANNEL_2 / I2S "left"

#define DAC_VREF 3.3f   // Nominal full-scale output (V), used to show codes as volts

// I2S sample clock driving the DAC. Also the hard ceiling on output quality:
// DAC_SAMPLE_RATE_HZ / GEN_FREQ_MAX is the worst-case samples-per-cycle at
// the top of the frequency range (256000 / 20000 = 12.8 here) -- fewer
// samples per cycle means more harmonic distortion, but the fundamental
// frequency itself stays exact (see DacWave::setFrequency's phase-accumulator
// math). Raise this if the board can drive the DAC faster and cleaner;
// lower it (or lower GEN_FREQ_MAX) if output looks noisy near the top of range.
#define DAC_SAMPLE_RATE_HZ 256000UL
#define DAC_TABLE_SIZE     256   // samples per waveform cycle (== 2^8, matches the
                                  // 8 MSBs of the 32-bit phase accumulator used as
                                  // the table index)
#define DAC_BUF_SAMPLES    256   // samples per DMA buffer fill in DacWave's generator task

// ── Generator frequency range ─────────────────────────────────────────────────
// The upper bound depends on the mode: genFreqMax() in appmode.h picks one.
// FuncGenPCB mode stops at 1 MHz: the AD9833 could go to 12.5 MHz, but the
// board's analog output stage is designed for no more than about 1 MHz.
#define GEN_FREQ_MIN             1.0f   // Lower bound of the allowed frequency range (Hz)
#define GEN_FREQ_MAX_LOCAL   20000.0f   // This board's DAC (see DAC_SAMPLE_RATE_HZ)
#define GEN_FREQ_MAX_PCB   1000000.0f   // FuncGenPCB (output stage limit)

// ── 3.5" ESP32-32E touchscreen board ──────────────────────────────────────────
#define PIN_AUDIO_EN   4     // Speaker amp on GPIO26: HIGH = shut down
#define PIN_BOOT_BTN   0     // Hold 2 s while running to recalibrate touch
#define TFT_ROTATION   1     // Landscape; use 3 to flip 180 degrees
#define TOUCH_PRESSURE 350   // Raise if phantom touches, lower if presses are missed

// ── WiFi AP credentials ───────────────────────────────────────────────────────
// The ESP32 hosts its own access point (rather than joining an existing
// network) so the web dashboard works anywhere, with no router required.
// WARNING: this password is a placeholder / development default — see
// readme.md for why it should not be trusted as real security.
#define WIFI_AP_SSID  "FuncGen"
#define WIFI_AP_PASS  "12345678"
