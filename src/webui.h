/**
 * @file webui.h
 * @brief Wi-Fi access point + HTTP control page for the function generator.
 *
 * Hosts a SoftAP (no external router required) and a small HTTP server with a
 * self-contained page that shows and changes the generator's settings:
 *   GET  /       the page
 *   GET  /state  current settings as JSON
 *   POST /set    any of freq, wave, gain, offset, enabled, relay, mode; replies with /state
 *   GET  /tables the arbitrary demo shapes: [{"name","label","data":[256 codes]}]
 *
 * /state also reports "mode" ("pcb" or "local"), "link" (FuncGenPCB answering)
 * and "relay" (FuncGenPCB gain relay). In "pcb" mode the page shows amplitude
 * as % of the DDS output and DC as the offset DAC voltage, and only SINE/TRIANGLE
 * are accepted (send mode=local with an arbitrary shape to switch modes first).
 */
#pragma once
#include <Arduino.h>
#include "dacwave.h"
#include "funcgenlink.h"

/// Owns the SoftAP and HTTP server. Reads and changes the DacWave directly.
class WebUI {
public:
    /// Start the SoftAP and HTTP server. Call once, after DacWave::begin().
    void begin(DacWave& dac, FuncGenLink& link);

    /**
     * @brief Service pending HTTP requests. Call every loop iteration.
     * @return true if a browser changed a setting (so the display can redraw).
     */
    bool handle();
};
