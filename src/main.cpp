/**
 * @file main.cpp
 * @brief Top-level wiring for the ESP32 function generator.
 *
 * The constants below are only the power-on settings; everything is then
 * adjustable on the touchscreen (TouchUI) and the Wi-Fi page (WebUI), which
 * stay in sync. Probe GPIO25 to see the actual analog output.
 */
#include <Arduino.h>
#include "config.h"
#include "dacwave.h"
#include "touchui.h"
#include "webui.h"

// ── Power-on settings ───────────────────────────────────────────────────────
// What the generator outputs until changed on the touchscreen. Clamped to
// [GEN_FREQ_MIN, GEN_FREQ_MAX] by DacWave::setFrequency(); gain/offset are
// raw 0-255 (128 = centered/no offset, 255 = full-scale gain).
static const float    FREQUENCY_HZ = 1000.0f;
static const Waveform WAVEFORM     = Waveform::SINE;
static const uint8_t  GAIN         = 255;
static const uint8_t  OFFSET       = 128;
static const bool     ENABLED      = true;

static DacWave dacwave;
static TouchUI touchui;
static WebUI   webui;


void setup() {
    Serial.begin(115200);
    delay(200);   // let the USB-serial bridge settle before the first println
    Serial.println("\n[MAIN] Function Generator booting...");

    // GPIO26 also feeds the board's speaker amp -- keep it shut down.
    digitalWrite(PIN_AUDIO_EN, HIGH);
    pinMode(PIN_AUDIO_EN, OUTPUT);

    dacwave.begin();
    dacwave.setFrequency(FREQUENCY_HZ);
    dacwave.setWaveform(WAVEFORM);
    dacwave.setGain(GAIN);
    dacwave.setOffset(OFFSET);
    dacwave.setEnabled(ENABLED);

    webui.begin(dacwave);
    touchui.begin(dacwave);   // last: blocks for touch calibration on first boot

    Serial.println("[MAIN] Ready.");
}

void loop() {
    // The DAC output runs entirely from its own background task; the loop
    // only services the touchscreen and the web dashboard.
    touchui.handle();
    if (webui.handle()) touchui.sync();   // changed from a browser
}
