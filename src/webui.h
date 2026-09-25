/**
 * @file webui.h
 * @brief Wi-Fi access point + HTTP status/control dashboard for the function
 *        generator.
 *
 * Hosts a SoftAP (no external router required) and a small HTTP server that
 * serves a self-contained status page. The dashboard can both report state
 * (`GET /state`) and command new frequency/waveform/gain/offset/enabled
 * values (`POST /set`). Physical pots/button and the web UI arbitrate for
 * control via a REMOTE/LOCAL handoff -- see Inputs::poll()'s `remoteMode`
 * parameter and main.cpp's loop() for how commands from here get applied.
 */
#pragma once
#include <Arduino.h>
#include "dds.h"

/**
 * @brief Plain-data snapshot of everything the web dashboard reports.
 *
 * Deliberately mirrors InputState's fields (plus `enabled`, which InputState
 * doesn't track) rather than reusing it directly, keeping the web-facing
 * representation decoupled from the input-handling one.
 */
struct GenState {
    float    freqHz;
    Waveform waveform;
    uint8_t  gain;
    uint8_t  offset;
    bool     enabled;
    bool     remote;   ///< true if the web UI is currently authoritative (see main.cpp's remoteMode).
};

/**
 * @brief One pending control command received from the web dashboard.
 *
 * Each `has*` flag indicates whether the corresponding field was present in
 * the triggering `/set` request -- a request need not (and typically won't)
 * set every parameter at once, so main.cpp only applies the fields actually
 * marked present, leaving the rest of the generator's state untouched.
 */
struct GenCommand {
    bool     hasFreq    = false;
    float    freq       = 0.0f;
    bool     hasWave    = false;
    Waveform wave       = Waveform::SINE;
    bool     hasGain    = false;
    uint8_t  gain       = 0;
    bool     hasOffset  = false;
    uint8_t  offset     = 0;
    bool     hasEnabled = false;
    bool     enabled    = false;
};

/**
 * @brief Owns the SoftAP and HTTP server that expose generator state over Wi-Fi.
 */
class WebUI {
public:
    /**
     * @brief Start the Wi-Fi SoftAP and HTTP server.
     * @param initialState State to report until the first update() call.
     *
     * Must be called once from setup(), after the rest of the hardware is
     * configured, since the AP SSID/password come from config.h and the
     * server immediately becomes reachable once this returns.
     */
    void begin(const GenState& initialState);

    /**
     * @brief Refresh the state mirrored to web clients.
     * @param s Latest generator state to report via the /state endpoint.
     *
     * Call whenever the generator's state actually changes (mirrors the same
     * "only on change" pattern used for the DDS/pots/OLED in main.cpp) --
     * keeps the local copy fresh for the next /state request without doing
     * any network I/O itself.
     */
    void update(const GenState& s);

    /**
     * @brief Service pending HTTP requests.
     *
     * Must be called every loop iteration (non-blocking) or the softAP's
     * HTTP server will never respond to clients.
     */
    void handle();

    /**
     * @brief Retrieve the most recent control command from the dashboard, if any.
     * @param cmd Out-param filled with the pending command's fields when
     *            this returns true; untouched otherwise.
     * @return true if a `/set` request arrived since the last call to
     *         pollCommand() (cleared immediately after being returned, so
     *         each command is only ever delivered once).
     *
     * Pull-based, mirroring Inputs::poll()'s shape -- call once per loop()
     * iteration from main.cpp, alongside inputs.poll().
     */
    bool pollCommand(GenCommand& cmd);

private:
    // NOTE: currently unused/write-only in the implementation -- the actual
    // state served by the HTTP handlers lives in a file-scope variable in
    // webui.cpp (the handlers are free functions registered with the
    // WebServer library and have no access to this instance). Kept here as
    // the intended home for that state; see webui.cpp for details.
    GenState _state = {};
};
