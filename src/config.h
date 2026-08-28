/**
 * @file config.h
 * @brief Central hardware configuration for the ESP32 function generator.
 *
 * This is the single source of truth for pin assignments and hardware
 * constants. Every other module includes this file instead of hardcoding
 * GPIO numbers, so rewiring the board only ever requires editing this file.
 *
 * NOTE: none of the values below have been validated against an assembled
 * circuit yet — see readme.md "Known Limitations" before trusting them for
 * anything beyond firmware bring-up on a bare ESP32 + breakout boards.
 */
#pragma once

// ── SPI bus (VSPI hardware peripheral) ──────────────────────────────────────
// All three SPI devices (AD9833 DDS + two MCP41010 digital pots) share this
// single physical bus. They are distinguished purely by their own CS pin —
// SCK/MOSI/MISO are common to all of them.
#define PIN_SPI_SCK   18   // SPI clock, shared by all devices
#define PIN_SPI_MOSI  23   // SPI data out (ESP32 -> peripherals)
#define PIN_SPI_MISO  19   // AD9833/MCP41010 don't need MISO; wired but unused

// ── AD9833 chip-select ───────────────────────────────────────────────────────
// Active-low. Held HIGH (deselected) whenever this chip is not being written.
#define PIN_DDS_CS     5

// ── MCP41010 chip-selects ────────────────────────────────────────────────────
// Two separate digital potentiometer ICs, one per analog shaping function.
// Each needs its own CS pin since they sit on the same MOSI/SCK/MISO lines.
#define PIN_GAIN_CS   17   // Controls output amplitude/gain stage
#define PIN_OFFSET_CS 16   // Controls output DC offset stage

// ── SSD1306 OLED (I2C) ───────────────────────────────────────────────────────
// Standard 128x64 monochrome OLED used for local (no-Wi-Fi-required) status.
#define PIN_I2C_SDA  21
#define PIN_I2C_SCL  22
#define OLED_ADDR    0x3C   // Common default I2C address for SSD1306 boards
#define OLED_WIDTH   128
#define OLED_HEIGHT   64

// ── ADC1 analog inputs (ADC2 unusable while WiFi is active) ──────────────────
// The ESP32 disables ADC2 whenever the Wi-Fi radio is running, and this
// firmware always runs a SoftAP (see WebUI). All three pots are therefore
// deliberately wired to ADC1-capable pins so they keep working with Wi-Fi on.
#define PIN_POT_FREQ   32   // ADC1_CH4 - sets output frequency (log scale)
#define PIN_POT_GAIN   33   // ADC1_CH5 - sets output gain/amplitude
#define PIN_POT_OFFSET 34   // ADC1_CH6 - sets output DC offset

// ── Pushbutton (waveform select) ──────────────────────────────────────────────
// Wired to ground when pressed; firmware enables the internal pull-up so the
// pin reads HIGH when idle and LOW when pressed.
#define PIN_BTN_WAVE   25

// ── AD9833 DDS parameters ─────────────────────────────────────────────────────
// DDS_MCLK_HZ must match the crystal/oscillator actually populated on the
// AD9833 breakout board — it is the divisor in the frequency-register math
// (see DDS::pushFreq in dds.cpp). If the board uses a different master clock,
// this value MUST be updated or every commanded frequency will be wrong.
#define DDS_MCLK_HZ    25000000UL
#define DDS_FREQ_MIN       1.0f      // Lower bound of the frequency pot's range (Hz)
#define DDS_FREQ_MAX   20000.0f      // Upper bound of the frequency pot's range (Hz)

// ── WiFi AP credentials ───────────────────────────────────────────────────────
// The ESP32 hosts its own access point (rather than joining an existing
// network) so the web dashboard works anywhere, with no router required.
// WARNING: this password is a placeholder / development default — see
// readme.md for why it should not be trusted as real security.
#define WIFI_AP_SSID  "FuncGen"
#define WIFI_AP_PASS  "12345678"
