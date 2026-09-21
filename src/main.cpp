/**
 * @file main.cpp
 * @brief Top-level wiring for the ESP32 function generator.
 *
 * No physical controls: frequency/waveform/gain/offset are set once below as
 * plain variables and pushed to the DAC at boot. The only way to observe the
 * result remotely is the Wi-Fi status page (WebUI) -- the DAC's own analog
 * output still requires a scope/multimeter on GPIO25/26 to see directly.
 */
#include <Arduino.h>
#include "config.h"
#include "dacwave.h"
#include "webui.h"

// ── Generator settings ──────────────────────────────────────────────────────
// Edit these to change what the generator outputs. Clamped to
// [GEN_FREQ_MIN, GEN_FREQ_MAX] by DacWave::setFrequency(); gain/offset are
// raw 0-255 (128 = centered/no offset, 255 = full-scale gain).
static const float    FREQUENCY_HZ = 1000.0f;
static const Waveform WAVEFORM     = Waveform::SINE;
static const uint8_t  GAIN         = 255;
static const uint8_t  OFFSET       = 128;
static const bool     ENABLED      = true;

static DacWave dacwave;
static WebUI   webui;

void setup() {
    Serial.begin(115200);
    delay(200);   // let the USB-serial bridge settle before the first println
    Serial.println("\n[MAIN] Function Generator booting...");

    dacwave.begin();
    dacwave.setFrequency(FREQUENCY_HZ);
    dacwave.setWaveform(WAVEFORM);
    dacwave.setGain(GAIN);
    dacwave.setOffset(OFFSET);
    dacwave.setEnabled(ENABLED);

    GenState gs = {dacwave.getFrequency(), dacwave.getWaveform(),
                   dacwave.getGain(), dacwave.getOffset(), dacwave.isEnabled()};
    webui.begin(gs);

    Serial.println("[MAIN] Ready.");
}

void loop() {
    // Services the web dashboard; the DAC output itself runs entirely from
    // its own background task and needs no attention here.
    webui.handle();
}
