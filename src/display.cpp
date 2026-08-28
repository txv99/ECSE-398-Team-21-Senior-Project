#include "display.h"
#include "config.h"
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

static Adafruit_SSD1306 oled(OLED_WIDTH, OLED_HEIGHT, &Wire, -1);

Display::Display() {}

void Display::begin() {
    Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
    if (!oled.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR)) {
        Serial.println("[DISPLAY] SSD1306 init failed");
        return;
    }
    oled.clearDisplay();
    oled.setTextColor(SSD1306_WHITE);
    oled.display();
}

void Display::update(float freqHz, Waveform wave, uint8_t gain, uint8_t offset, bool enabled) {
    oled.clearDisplay();

    // ── Row 0: status & waveform ──────────────────────────────────────────
    oled.setTextSize(1);
    oled.setCursor(0, 0);
    oled.print(enabled ? "ON " : "OFF");
    oled.print("  ");
    oled.print(waveformName(wave));

    // ── Row 1: frequency ─────────────────────────────────────────────────
    oled.setCursor(0, 16);
    oled.setTextSize(2);
    if (freqHz >= 1000.0f) {
        oled.printf("%.3f kHz", freqHz / 1000.0f);
    } else {
        oled.printf("%.1f Hz", freqHz);
    }

    // ── Row 2: gain and offset bars ───────────────────────────────────────
    oled.setTextSize(1);
    oled.setCursor(0, 40);
    oled.printf("Gain  %3u ", gain);
    // mini bar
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
