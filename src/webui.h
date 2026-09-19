/**
 * @file webui.h
 * @brief Wi-Fi access point + HTTP status dashboard for the function
 *        generator.
 *
 * Hosts a SoftAP (no external router required) and a small HTTP server that
 * serves a self-contained status page. As of this version the dashboard is
 * READ-ONLY: it mirrors the generator's current state for remote viewing but
 * has no endpoints to change frequency/waveform/gain/offset from the
 * browser -- all control still happens at the physical pots/button.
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

private:
    // NOTE: currently unused/write-only in the implementation -- the actual
    // state served by the HTTP handlers lives in a file-scope variable in
    // webui.cpp (the handlers are free functions registered with the
    // WebServer library and have no access to this instance). Kept here as
    // the intended home for that state; see webui.cpp for details.
    GenState _state = {};
};
