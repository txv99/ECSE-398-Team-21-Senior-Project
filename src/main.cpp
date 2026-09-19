/**
 * @file main.cpp
 * @brief Top-level wiring for the ESP32 function generator.
 *
 * Owns the one canonical InputState and mediates between "what the physical
 * controls say" (Inputs) and "what the hardware drivers are told"
 * (DDS, AnalogCtrl), plus keeps the local display and web dashboard mirrors
 * in sync. No module here talks to another module's hardware directly --
 * every cross-module interaction happens through this file.
 */
#include <Arduino.h>
#include <SPI.h>
#include "config.h"
#include "dds.h"
#include "analogctrl.h"
#include "display.h"
#include "inputs.h"
#include "webui.h"

// All SPI devices share the default VSPI bus (SCK=18, MOSI=23, MISO=19).
// Each device uses its own CS pin; beginTransaction/endTransaction ensures
// no two devices overlap on the bus.
static SPIClass vspi(VSPI);

static DDS        dds(PIN_DDS_CS, vspi);
static AnalogCtrl pots(PIN_GAIN_CS, PIN_OFFSET_CS, vspi);
static Display    disp;
static Inputs     inputs(PIN_POT_FREQ, PIN_POT_GAIN, PIN_POT_OFFSET, PIN_BTN_WAVE);
static WebUI      webui;

// The single canonical record of "what the generator should currently be
// doing." Inputs::poll() updates this from the physical controls each loop;
// setup()/loop() then push any changes out to the DDS/pots/display/web UI.
static InputState ist = {
    .freqHz   = 1000.0f,
    .gain     = 128,
    .offset   = 128,
    .waveform = Waveform::SINE,
    .changed  = false,
};

void setup() {
    Serial.begin(115200);
    delay(200);   // let the USB-serial bridge settle before the first println
    Serial.println("\n[MAIN] Function Generator booting...");

    vspi.begin(PIN_SPI_SCK, PIN_SPI_MISO, PIN_SPI_MOSI);

    // Bring up the DDS first and load it with the InputState defaults above,
    // so the analog output is already correct before anything else
    // (display, web server) starts reporting state to a user.
    dds.begin();
    dds.setFrequency(ist.freqHz);
    dds.setWaveform(ist.waveform);

    pots.begin();
    pots.setGain(ist.gain);
    pots.setOffset(ist.offset);

    disp.begin();
    disp.update(ist.freqHz, ist.waveform, ist.gain, ist.offset, dds.isEnabled());

    // Must run after the pots/frequency defaults above are known-applied, so
    // the very first ADC reading isn't compared against stale zero-valued
    // buffers (see Inputs::begin()'s buffer pre-fill).
    inputs.begin();

    GenState gs = {ist.freqHz, ist.waveform, ist.gain, ist.offset, dds.isEnabled()};
    webui.begin(gs);

    Serial.println("[MAIN] Ready.");
}

void loop() {
    // Always service HTTP first so the dashboard stays responsive even if
    // nothing on the physical controls has changed this iteration.
    webui.handle();

    if (inputs.poll(ist)) {
        // inputs.poll() already applies its own hysteresis before reporting
        // `changed`, but each hardware driver is only re-written here if its
        // own currently-applied value actually differs from the new
        // InputState value -- this second check is what keeps, e.g., a
        // waveform-only button press from also re-writing the frequency
        // register on the same iteration.

        // ── Apply frequency ────────────────────────────────────────────
        if (fabsf(ist.freqHz - dds.getFrequency()) > 1.0f) {
            dds.setFrequency(ist.freqHz);
        }

        // ── Apply waveform ─────────────────────────────────────────────
        if (ist.waveform != dds.getWaveform()) {
            dds.setWaveform(ist.waveform);
        }

        // ── Apply gain ─────────────────────────────────────────────────
        if (abs((int)ist.gain - (int)pots.getGain()) > 1) {
            pots.setGain(ist.gain);
        }

        // ── Apply offset ───────────────────────────────────────────────
        if (abs((int)ist.offset - (int)pots.getOffset()) > 1) {
            pots.setOffset(ist.offset);
        }

        // ── Push to display and web UI ─────────────────────────────────
        // Both are refreshed unconditionally whenever anything changed,
        // rather than being split per-field like the hardware writes above,
        // since a full redraw/JSON response is cheap compared to the SPI
        // writes above.
        disp.update(ist.freqHz, ist.waveform, ist.gain, ist.offset, dds.isEnabled());

        GenState gs = {ist.freqHz, ist.waveform, ist.gain, ist.offset, dds.isEnabled()};
        webui.update(gs);
    }
}
