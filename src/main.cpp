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

static InputState ist = {
    .freqHz   = 1000.0f,
    .gain     = 128,
    .offset   = 128,
    .waveform = Waveform::SINE,
    .changed  = false,
};

void setup() {
    Serial.begin(115200);
    delay(200);
    Serial.println("\n[MAIN] Function Generator booting...");

    vspi.begin(PIN_SPI_SCK, PIN_SPI_MISO, PIN_SPI_MOSI);

    dds.begin();
    dds.setFrequency(ist.freqHz);
    dds.setWaveform(ist.waveform);

    pots.begin();
    pots.setGain(ist.gain);
    pots.setOffset(ist.offset);

    disp.begin();
    disp.update(ist.freqHz, ist.waveform, ist.gain, ist.offset, dds.isEnabled());

    inputs.begin();

    GenState gs = {ist.freqHz, ist.waveform, ist.gain, ist.offset, dds.isEnabled()};
    webui.begin(gs);

    Serial.println("[MAIN] Ready.");
}

void loop() {
    webui.handle();

    if (inputs.poll(ist)) {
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
        disp.update(ist.freqHz, ist.waveform, ist.gain, ist.offset, dds.isEnabled());

        GenState gs = {ist.freqHz, ist.waveform, ist.gain, ist.offset, dds.isEnabled()};
        webui.update(gs);
    }
}
