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
// doing." Inputs::poll() updates this from the physical controls each loop
// (unless REMOTE mode is suppressing it); setup()/loop() then push any
// changes out to the DDS/pots/display/web UI.
static InputState ist = {
    .freqHz   = 1000.0f,
    .gain     = 128,
    .offset   = 128,
    .waveform = Waveform::SINE,
    .changed  = false,
};

// Desired DDS enable/disable state. Lives outside InputState (which has no
// enabled field -- see webui.h's GenState) because it's driven only by the
// web UI/future physical control, never by Inputs::poll().
static bool desiredEnabled = true;

// True when the web dashboard is currently authoritative over ist/desiredEnabled
// (see WebUI::pollCommand()). Physical pots/button are locked out by
// Inputs::poll() while this is true, until one of them is deliberately
// moved/pressed, which reclaims LOCAL control -- see loop() below.
static bool remoteMode = false;

/**
 * @brief Diff the canonical state against what's currently loaded on the
 *        hardware, push only what changed, and refresh the display/web UI.
 *
 * Shared by both the physical-input path and the web-command path so the
 * "only write what changed" SPI discipline and display/web refresh logic
 * exist in exactly one place.
 */
static void applyState() {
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

    // ── Apply enable/disable ───────────────────────────────────────
    if (desiredEnabled != dds.isEnabled()) {
        dds.setEnabled(desiredEnabled);
    }

    // ── Push to display and web UI ─────────────────────────────────
    // Both are refreshed unconditionally whenever anything changed,
    // rather than being split per-field like the hardware writes above,
    // since a full redraw/JSON response is cheap compared to the SPI
    // writes above.
    disp.update(ist.freqHz, ist.waveform, ist.gain, ist.offset, dds.isEnabled());

    GenState gs = {ist.freqHz, ist.waveform, ist.gain, ist.offset, dds.isEnabled(), remoteMode};
    webui.update(gs);
}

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

    GenState gs = {ist.freqHz, ist.waveform, ist.gain, ist.offset, dds.isEnabled(), remoteMode};
    webui.begin(gs);

    Serial.println("[MAIN] Ready.");
}

void loop() {
    // Always service HTTP first so the dashboard stays responsive even if
    // nothing on the physical controls has changed this iteration.
    webui.handle();

    // ── Web-commanded changes ───────────────────────────────────────────
    // A /set request always wins immediately and switches the generator
    // into REMOTE mode, which makes inputs.poll() below ignore the physical
    // pots/button until one of them is deliberately moved/pressed.
    GenCommand cmd;
    if (webui.pollCommand(cmd)) {
        remoteMode = true;
        if (cmd.hasFreq)    ist.freqHz   = cmd.freq;
        if (cmd.hasWave)    ist.waveform = cmd.wave;
        if (cmd.hasGain)    ist.gain     = cmd.gain;
        if (cmd.hasOffset)  ist.offset   = cmd.offset;
        if (cmd.hasEnabled) desiredEnabled = cmd.enabled;
        applyState();
    }

    // ── Physical-input changes ──────────────────────────────────────────
    // While remoteMode is true, inputs.poll() ignores the pots/button and
    // returns false unless one of them was just moved/pressed past its
    // hysteresis threshold -- in which case it reports true and physical
    // input reclaims LOCAL control here.
    if (inputs.poll(ist, remoteMode)) {
        if (remoteMode) {
            remoteMode = false;
            Serial.println("[MAIN] Physical input reclaimed LOCAL control");
        }
        applyState();
    }
}
