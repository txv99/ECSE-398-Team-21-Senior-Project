/**
 * @file display.cpp
 * @brief Implementation of the SSD1306 status-screen renderer
 *        (see display.h for the public API).
 *
 * Screen layout (128x64):
 *   Row 0 (y=0,  small text): ON/OFF state + waveform name
 *   Row 1 (y=16, large text): frequency, auto-formatted Hz/kHz
 *   Row 2 (y=40, small text): gain wiper value + bar graph
 *   Row 3 (y=54, small text): offset wiper value + bar graph
 */
#include "display.h"
#include "config.h"
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// -1 for the reset pin argument means "no dedicated reset pin" -- this
// SSD1306 board ties its reset line to the ESP32's own reset, which is the
// standard wiring for these breakout boards.
static Adafruit_SSD1306 oled(OLED_WIDTH, OLED_HEIGHT, &Wire, -1);

Display::Display() {}

void Display::begin() {
    Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
    if (!oled.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR)) {
        // No hardware watchdog/retry here -- if the OLED isn't present or at
        // a different address, this just logs and the generator keeps
        // running headless (the web dashboard is unaffected).
        Serial.println("[DISPLAY] SSD1306 init failed");
        return;
    }
    oled.clearDisplay();
    oled.setTextColor(SSD1306_WHITE);
    oled.display();
}

void Display::update(float freqHz, Waveform wave, uint8_t gain, uint8_t offset, bool enabled) {
    // Full-screen redraw every call: simplest correct approach for a display
    // that only updates when Inputs::poll() reports a real change (i.e. a
    // few times per second at most), so partial-redraw complexity isn't
    // needed here.
    oled.clearDisplay();

    // ── Row 0: status & waveform ──────────────────────────────────────────
    oled.setTextSize(1);
    oled.setCursor(0, 0);
    oled.print(enabled ? "ON " : "OFF");
    oled.print("  ");
    oled.print(waveformName(wave));

    // ── Row 1: frequency ─────────────────────────────────────────────────
    // Switch units at 1 kHz so the reading stays readable at both the low
    // end (e.g. "5.0 Hz") and high end (e.g. "20.000 kHz") of the DDS range.
    oled.setCursor(0, 16);
    oled.setTextSize(2);
    if (freqHz >= 1000.0f) {
        oled.printf("%.3f kHz", freqHz / 1000.0f);
    } else {
        oled.printf("%.1f Hz", freqHz);
    }

    // ── Row 2: gain and offset bars ───────────────────────────────────────
    // Bars are drawn as an outline (drawRect, full 50px width) with a filled
    // portion (fillRect, scaled 0-50px) on top, giving a simple progress-bar
    // visualization of each 0-255 wiper value.
    oled.setTextSize(1);
    oled.setCursor(0, 40);
    oled.printf("Gain  %3u ", gain);
    int gw = (int)(gain / 255.0f * 50);
    oled.fillRect(60, 40, gw, 6, SSD1306_WHITE);
    oled.drawRect(60, 40, 50, 6, SSD1306_WHITE);

    oled.setCursor(0, 54);
    oled.printf("Offs  %3u ", offset);
    int ow = (int)(offset / 255.0f * 50);
    oled.fillRect(60, 54, ow, 6, SSD1306_WHITE);
    oled.drawRect(60, 54, 50, 6, SSD1306_WHITE);

    oled.display();
}
