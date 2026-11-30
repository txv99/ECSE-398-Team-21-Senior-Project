/**
 * @file webui.h
 * @brief Wi-Fi access point + HTTP control page for the function generator.
 *
 * Hosts a SoftAP (no external router required) and a small HTTP server with a
 * self-contained page that shows and changes the generator's settings:
 *   GET  /       the page
 *   GET  /state  current settings as JSON
 *   POST /set    any of freq, wave, gain, offset, enabled; replies with /state
 */
#pragma once
#include <Arduino.h>
#include "dacwave.h"

/// Owns the SoftAP and HTTP server. Reads and changes the DacWave directly.
class WebUI {
public:
    /// Start the SoftAP and HTTP server. Call once, after DacWave::begin().
    void begin(DacWave& dac);

    /**
     * @brief Service pending HTTP requests. Call every loop iteration.
     * @return true if a browser changed a setting (so the display can redraw).
     */
    bool handle();
};
