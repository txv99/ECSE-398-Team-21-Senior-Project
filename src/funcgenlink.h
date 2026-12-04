/**
 * @file funcgenlink.h
 * @brief UART link that makes the FuncGenPCB follow this board's settings.
 *
 * The FuncGenPCB ESP32 (FuncGenControl sketch) accepts one text command per
 * line at 115200 8N1 and answers every accepted command with an ST status line
 * (see FUNCGEN-LINK.md). This class treats DacWave as the source of truth:
 * every loop it compares DacWave's settings (plus the relay, which only exists
 * on the PCB) with what was last sent and sends only what changed. If the PCB
 * reboots or reports different settings, everything is sent again.
 *
 * Pins: TX = PIN_LINK_TX, RX = PIN_LINK_RX (config.h). Never blocks.
 */
#pragma once
#include <Arduino.h>
#include "dacwave.h"

class FuncGenLink {
public:
    /// What the FuncGenPCB last reported in an ST line.
    struct PcbStatus {
        bool     valid = false;
        double   hz = 0;
        bool     triangle = false;
        uint8_t  wiper = 0;      ///< amplitude pot code 0-255
        uint16_t dacCode = 0;    ///< offset DAC code 0-65535
        float    dacVolts = 0;   ///< offset DAC volts at TP19
        bool     relay = false;
        bool     output = true;  ///< false = DDS held in reset
        bool     hasOutput = false;  ///< ST included the <out> field
    };

    /// Start the UART. Call once from setup().
    void begin();

    /**
     * @brief Read replies and send any setting that changed. Call every loop().
     * @return true when connected() changed, so the UI can redraw its badge.
     */
    bool handle(const DacWave& dac);

    /// true if anything was heard from the FuncGenPCB in the last 2.5 s.
    bool connected() const;

    /// Gain relay on the FuncGenPCB. It has no equivalent on this board.
    void setRelay(bool on) { _relay = on; }
    bool relay() const { return _relay; }

    const PcbStatus& pcb() const { return _pcb; }

private:
    /// Last values sent (or -1 / NAN = not sent yet, send on the next pass).
    struct Sent {
        float hz = NAN;
        int wave = -1, gain = -1, offset = -1, enabled = -1, relay = -1;
    };

    Sent      _sent;
    PcbStatus _pcb;
    bool      _relay = false;
    bool      _wasConnected = false;
    bool      _squareWarned = false;
    uint32_t  _lastRxMs = 0;      ///< 0 = never heard
    uint32_t  _lastTxMs = 0;
    uint32_t  _lastPollMs = 0;

    char      _rx[129];
    size_t    _rxLen = 0;
    bool      _rxOverflow = false;

    void send(const char* line);
    bool poll(char* buf, size_t len);
    void onLine(const char* line);
    bool parseStatus(const char* line);
    bool pcbMatchesSent() const;
    void sendChanges(const DacWave& dac);
};
