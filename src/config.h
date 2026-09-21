/**
 * @file config.h
 * @brief Central hardware configuration for the ESP32 function generator.
 *
 * Single source of truth for the DAC pins/sample-rate constants and Wi-Fi AP
 * credentials. There is no other hardware in this build -- frequency,
 * waveform, gain, and offset are all just variables set in main.cpp, not
 * read from any physical control.
 */
#pragma once

// ── Internal DAC output ───────────────────────────────────────────────────────
// GPIO25 (DAC1) and GPIO26 (DAC2) are the ESP32's only two DAC-capable pins --
// fixed by the silicon, cannot be reassigned. DacWave (dacwave.cpp) drives
// both with the same generated signal via the I2S peripheral's built-in-DAC
// mode, so either pin (or both) can be used as the analog output.
#define PIN_DAC1  25   // DAC_CHANNEL_1 / I2S "right"
#define PIN_DAC2  26   // DAC_CHANNEL_2 / I2S "left"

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
#define GEN_FREQ_MIN       1.0f      // Lower bound of the allowed frequency range (Hz)
#define GEN_FREQ_MAX   20000.0f      // Upper bound of the allowed frequency range (Hz)

// ── WiFi AP credentials ───────────────────────────────────────────────────────
// The ESP32 hosts its own access point (rather than joining an existing
// network) so the web dashboard works anywhere, with no router required.
// WARNING: this password is a placeholder / development default — see
// readme.md for why it should not be trusted as real security.
#define WIFI_AP_SSID  "FuncGen"
#define WIFI_AP_PASS  "12345678"
