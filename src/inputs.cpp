#include "inputs.h"
#include "config.h"

#define BTN_DEBOUNCE_MS 50

// Frequency mapping: pot 0-4095 → DDS_FREQ_MIN … DDS_FREQ_MAX (logarithmic)
static float mapFreqLog(uint16_t raw) {
    float t = raw / 4095.0f; // 0.0 … 1.0
    float logMin = log10f(DDS_FREQ_MIN);
    float logMax = log10f(DDS_FREQ_MAX);
    return powf(10.0f, logMin + t * (logMax - logMin));
}

Inputs::Inputs(uint8_t pinFreq, uint8_t pinGain, uint8_t pinOffset, uint8_t pinBtn)
    : _pinFreq(pinFreq), _pinGain(pinGain), _pinOffset(pinOffset), _pinBtn(pinBtn) {}

void Inputs::begin() {
    // ADC1 pins are input-only analogue; no pinMode needed.
    // Button pin needs pull-up so it reads HIGH when open.
    pinMode(_pinBtn, INPUT_PULLUP);

    // Warm up the rolling-average buffers with real readings.
    for (uint8_t i = 0; i < ADC_SAMPLES; i++) {
        _freqBuf[i]   = readAdc(_pinFreq);
        _gainBuf[i]   = readAdc(_pinGain);
        _offsetBuf[i] = readAdc(_pinOffset);
    }
    _bufIdx = 0;
}

bool Inputs::poll(InputState& state) {
    // ── Update rolling average ──────────────────────────────────────────────
    _freqBuf[_bufIdx]   = readAdc(_pinFreq);
    _gainBuf[_bufIdx]   = readAdc(_pinGain);
    _offsetBuf[_bufIdx] = readAdc(_pinOffset);
    _bufIdx = (_bufIdx + 1) % ADC_SAMPLES;

    float   newFreq   = mapFreqLog(rollingAvg(_freqBuf));
    uint8_t newGain   = (uint8_t)(rollingAvg(_gainBuf)   >> 4); // 12-bit → 8-bit
    uint8_t newOffset = (uint8_t)(rollingAvg(_offsetBuf) >> 4);

    // ── Button debounce ────────────────────────────────────────────────────
    bool btnNow = digitalRead(_pinBtn);
    if (btnNow == LOW && _btnLastState == HIGH) {
        uint32_t now = millis();
        if (now - _btnDebounce > BTN_DEBOUNCE_MS) {
            _btnDebounce = now;
            // Cycle through SINE → TRIANGLE → SQUARE → SINE
            _waveform = static_cast<Waveform>((static_cast<uint8_t>(_waveform) + 1) % 3);
        }
    }
    _btnLastState = btnNow;

    // ── Detect change (1 Hz hysteresis on frequency, 2 counts on pots) ────
    bool changed = (fabsf(newFreq - state.freqHz) > 1.0f)
                || (abs((int)newGain   - (int)state.gain)   > 1)
                || (abs((int)newOffset - (int)state.offset) > 1)
                || (_waveform != state.waveform);

    state.freqHz   = newFreq;
    state.gain     = newGain;
    state.offset   = newOffset;
    state.waveform = _waveform;
    state.changed  = changed;
    return changed;
}

uint16_t Inputs::rollingAvg(uint16_t* buf) {
    uint32_t sum = 0;
    for (uint8_t i = 0; i < ADC_SAMPLES; i++) sum += buf[i];
    return (uint16_t)(sum / ADC_SAMPLES);
}

uint16_t Inputs::readAdc(uint8_t pin) {
    return (uint16_t)analogRead(pin); // returns 0-4095 (12-bit)
}
