/**
 * @file funcgenlink.cpp
 * @brief Implementation of the FuncGenPCB UART link (see funcgenlink.h).
 */
#include "funcgenlink.h"
#include "config.h"
#include <math.h>

namespace {
constexpr uint32_t SEND_INTERVAL_MS  = 40;    // coalesce slider drags into <= 25 updates/s
constexpr uint32_t CONNECTED_MS      = 2500;  // silence longer than this = no link
constexpr uint32_t POLL_MS           = 1500;  // ask for status if the heartbeat is off
constexpr uint32_t RESYNC_SETTLE_MS  = 300;   // let replies to our own commands arrive first
}

void FuncGenLink::begin() {
    Serial2.setRxBufferSize(1024);
    Serial2.begin(LINK_BAUD, SERIAL_8N1, PIN_LINK_RX, PIN_LINK_TX);   // RX first, then TX
    Serial.printf("[LINK] UART2 to FuncGenPCB: TX=GPIO%d RX=GPIO%d %lu 8N1\n",
                  PIN_LINK_TX, PIN_LINK_RX, (unsigned long)LINK_BAUD);
    send("s");                    // ask for its current settings
    _lastPollMs = millis();
}

bool FuncGenLink::connected() const {
    return _lastRxMs != 0 && millis() - _lastRxMs < CONNECTED_MS;
}

void FuncGenLink::send(const char* line) {
    Serial2.print(line);
    Serial2.print('\n');
    Serial.printf("[LINK] -> %s\n", line);
}

// Non-blocking line assembler: true once a full '\n'-terminated line is in buf.
bool FuncGenLink::poll(char* buf, size_t len) {
    while (Serial2.available() > 0) {
        const char c = (char)Serial2.read();
        if (c == '\r') continue;
        if (c == '\n') {
            const bool complete = !_rxOverflow;
            size_t n = _rxLen;
            _rxLen = 0;
            _rxOverflow = false;
            if (!complete || len == 0) continue;     // over-long line: dropped
            if (n > len - 1) n = len - 1;
            memcpy(buf, _rx, n);
            buf[n] = '\0';
            return true;
        }
        if (_rxOverflow) continue;
        if (_rxLen < sizeof(_rx) - 1) _rx[_rxLen++] = c;
        else _rxOverflow = true;
    }
    return false;
}

// "ST,<hz>,<SIN|TRI>,<wiper>,<dac code>,<dac volts>,<relay>[,<out>]"
bool FuncGenLink::parseStatus(const char* line) {
    double hz, volts;
    char shape[4];
    unsigned wiper, code;
    int relay, out = 1;
    const int n = sscanf(line, "ST,%lf,%3[A-Z],%u,%u,%lf,%d,%d",
                         &hz, shape, &wiper, &code, &volts, &relay, &out);
    if (n < 6) return false;
    _pcb.valid = true;
    _pcb.hz = hz;
    _pcb.triangle = strcmp(shape, "TRI") == 0;
    _pcb.wiper = (uint8_t)wiper;
    _pcb.dacCode = (uint16_t)code;
    _pcb.dacVolts = (float)volts;
    _pcb.relay = relay != 0;
    _pcb.hasOutput = n >= 7;
    _pcb.output = out != 0;
    return true;
}

// Does the PCB's last report agree with what we last sent? Fields not sent yet
// are skipped. Frequency allows for the AD9833's ~0.093 Hz tuning step.
bool FuncGenLink::pcbMatchesSent() const {
    if (!isnan(_sent.hz) && fabs(_pcb.hz - _sent.hz) > 0.1) return false;
    if (_sent.wave >= 0 && _pcb.triangle != (_sent.wave == (int)Waveform::TRIANGLE)) return false;
    if (_sent.gain >= 0 && _pcb.wiper != _sent.gain) return false;
    if (_sent.offset >= 0 && _pcb.dacCode != (uint16_t)(_sent.offset * 257)) return false;
    if (_sent.relay >= 0 && _pcb.relay != (_sent.relay == 1)) return false;
    if (_sent.enabled >= 0 && _pcb.hasOutput && _pcb.output != (_sent.enabled == 1)) return false;
    return true;
}

void FuncGenLink::onLine(const char* line) {
    _lastRxMs = millis();
    if (_lastRxMs == 0) _lastRxMs = 1;            // 0 means "never heard"

    if (strncmp(line, "FG,", 3) == 0) return;    // heartbeat: link alive
    if (strncmp(line, "ERR", 3) == 0) {
        Serial.printf("[LINK] FuncGenPCB rejected a command: %s\n", line);
        return;
    }
    if (parseStatus(line)) {
        // Someone else changed it (its USB console) or it rebooted: send it all again.
        if (millis() - _lastTxMs > RESYNC_SETTLE_MS && !pcbMatchesSent()) {
            Serial.println("[LINK] FuncGenPCB settings differ from ours, resending");
            _sent = Sent();
        }
        return;
    }
    Serial.printf("[LINK] <- %s\n", line);       // anything else: just log it
}

void FuncGenLink::sendChanges(const DacWave& dac) {
    if (millis() - _lastTxMs < SEND_INTERVAL_MS) return;
    char buf[40];
    bool sentAny = false;

    const Waveform w = dac.getWaveform();
    if ((int)w != _sent.wave) {
        if (!pcbCanMake(w)) {
            // Square: the AD9833's square output is a full-rail logic signal the
            // analog chain isn't designed for. Arbitrary shapes: the AD9833 can't
            // make them. Either way the PCB keeps its last sine/triangle.
            if (!_squareWarned)
                Serial.println("[LINK] square/arbitrary shapes play locally only, not on the FuncGenPCB");
            _squareWarned = true;
        } else {
            send(w == Waveform::TRIANGLE ? "tri" : "sin");
            _sent.wave = (int)w;
            sentAny = true;
        }
    }
    const float hz = dac.getFrequency();
    if (isnan(_sent.hz) || hz != _sent.hz) {
        snprintf(buf, sizeof(buf), "f %.3f", hz);
        send(buf);
        _sent.hz = hz;
        sentAny = true;
    }
    if (dac.getGain() != _sent.gain) {
        snprintf(buf, sizeof(buf), "p %u", (unsigned)dac.getGain());
        send(buf);
        _sent.gain = dac.getGain();
        sentAny = true;
    }
    if (dac.getOffset() != _sent.offset) {
        snprintf(buf, sizeof(buf), "c %u", (unsigned)dac.getOffset() * 257u);
        send(buf);
        _sent.offset = dac.getOffset();
        sentAny = true;
    }
    if ((int)dac.isEnabled() != _sent.enabled) {
        send(dac.isEnabled() ? "out on" : "out off");
        _sent.enabled = dac.isEnabled();
        sentAny = true;
    }
    if ((int)_relay != _sent.relay) {
        send(_relay ? "relay on" : "relay off");
        _sent.relay = _relay;
        sentAny = true;
    }
    if (sentAny) _lastTxMs = millis();
}

bool FuncGenLink::handle(const DacWave& dac) {
    char line[sizeof(_rx)];
    while (poll(line, sizeof(line))) onLine(line);

    const bool now = connected();
    const bool changed = now != _wasConnected;
    if (changed) {
        Serial.println(now ? "[LINK] FuncGenPCB connected" : "[LINK] FuncGenPCB lost");
        if (now) _sent = Sent();                 // (re)connected: send everything
        _wasConnected = now;
    }

    // With its heartbeat off ("hb off") the PCB only talks when asked.
    if (millis() - _lastRxMs > POLL_MS && millis() - _lastPollMs > POLL_MS) {
        _lastPollMs = millis();
        Serial2.print("s\n");                     // not logged: would repeat every 1.5 s
    }

    sendChanges(dac);
    return changed;
}
