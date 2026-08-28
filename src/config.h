#pragma once

// ── SPI bus (VSPI hardware peripheral) ──────────────────────────────────────
#define PIN_SPI_SCK   18
#define PIN_SPI_MOSI  23
#define PIN_SPI_MISO  19   // AD9833/MCP41010 don't need MISO; wired but unused

// ── AD9833 chip-select ───────────────────────────────────────────────────────
#define PIN_DDS_CS     5

// ── MCP41010 chip-selects ────────────────────────────────────────────────────
#define PIN_GAIN_CS   17
#define PIN_OFFSET_CS 16

// ── SSD1306 OLED (I2C) ───────────────────────────────────────────────────────
#define PIN_I2C_SDA  21
#define PIN_I2C_SCL  22
#define OLED_ADDR    0x3C
#define OLED_WIDTH   128
#define OLED_HEIGHT   64

// ── ADC1 analog inputs (ADC2 unusable while WiFi is active) ──────────────────
#define PIN_POT_FREQ   32   // ADC1_CH4
#define PIN_POT_GAIN   33   // ADC1_CH5
#define PIN_POT_OFFSET 34   // ADC1_CH6

// ── Pushbutton (waveform select) ──────────────────────────────────────────────
#define PIN_BTN_WAVE   25

// ── AD9833 DDS parameters ─────────────────────────────────────────────────────
#define DDS_MCLK_HZ    25000000UL
#define DDS_FREQ_MIN       1.0f
#define DDS_FREQ_MAX   20000.0f

// ── WiFi AP credentials ───────────────────────────────────────────────────────
#define WIFI_AP_SSID  "FuncGen"
#define WIFI_AP_PASS  "12345678"
