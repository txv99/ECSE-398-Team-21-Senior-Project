/**
 * @file main.cpp
 * @brief Top-level wiring for the ESP32 function generator.
 *
 * The constants below are only the power-on settings; everything is then
 * adjustable on the touchscreen (TouchUI) and the Wi-Fi page (WebUI), which
 * stay in sync. FuncGenLink copies every setting to the FuncGenPCB over UART.
 * The control mode (FuncGenPCB, or local + mirror) is switched on the
 * touchscreen's Settings screen (appmode.h). In local + mirror mode GPIO25
 * also carries this board's own DAC output; in FuncGenPCB mode only the PCB
 * produces a signal.
 */
#include <Arduino.h>
#include "config.h"
#include "dacwave.h"
#include "touchui.h"
#include "webui.h"
#include "funcgenlink.h"
#include "appmode.h"

// ── Power-on settings ───────────────────────────────────────────────────────
// What the generator outputs until changed on the touchscreen. Clamped to
// [GEN_FREQ_MIN, genFreqMax()] by DacWave::setFrequency(); gain/offset are
// raw 0-255 (128 = centered/no offset, 255 = full-scale gain).
// In FuncGenPCB mode GAIN is the amplitude pot code and OFFSET * 257 is the
// offset DAC code; those defaults match the FuncGenControl sketch's power-on state.
static const float    FREQUENCY_HZ = 1000.0f;
static const Waveform WAVEFORM     = Waveform::SINE;
static const uint8_t  GAIN_LOCAL   = 255, GAIN_PCB   = 128;   // PCB: pot about 50 %
static const uint8_t  OFFSET_LOCAL = 128, OFFSET_PCB = 0;     // PCB: offset DAC 0 V
static const bool     ENABLED      = true;

static DacWave dacwave;
static TouchUI touchui;
static WebUI   webui;
static FuncGenLink pcbLink;


void setup() {
    Serial.begin(115200);
    delay(200);   // let the USB-serial bridge settle before the first println
    Serial.println("\n[MAIN] Function Generator booting...");

    // GPIO26 also feeds the board's speaker amp -- keep it shut down.
    digitalWrite(PIN_AUDIO_EN, HIGH);
    pinMode(PIN_AUDIO_EN, OUTPUT);

    appLoadSettings();                       // saved control mode + theme
    dacwave.setLocalOutput(!pcbMode());      // FuncGenPCB mode: GPIO25/26 stay off
    dacwave.begin();
    dacwave.setFrequency(FREQUENCY_HZ);
    dacwave.setWaveform(WAVEFORM);
    dacwave.setGain(pcbMode() ? GAIN_PCB : GAIN_LOCAL);
    dacwave.setOffset(pcbMode() ? OFFSET_PCB : OFFSET_LOCAL);
    dacwave.setEnabled(ENABLED);

    pcbLink.begin();
    webui.begin(dacwave, pcbLink);
    touchui.begin(dacwave, pcbLink);   // last: blocks for touch calibration on first boot

    Serial.println("[MAIN] Ready.");
}

void loop() {
    // The DAC output runs entirely from its own background task; the loop
    // services the touchscreen, the web dashboard and the FuncGenPCB link.
    touchui.handle();
    if (webui.handle()) touchui.sync();   // changed from a browser
    if (pcbLink.handle(dacwave)) touchui.showLink();   // PCB connected / lost
}
