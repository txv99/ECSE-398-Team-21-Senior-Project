#pragma once
#include <Arduino.h>
#include "dds.h"

// ADC rolling-average window
#define ADC_SAMPLES 8

struct InputState {
    float    freqHz;       // mapped from pot reading
    uint8_t  gain;         // 0-255
    uint8_t  offset;       // 0-255
    Waveform waveform;     // cycled by button
    bool     changed;      // true if any value changed since last poll
};

class Inputs {
public:
    Inputs(uint8_t pinFreq, uint8_t pinGain, uint8_t pinOffset, uint8_t pinBtn);
    void begin();

    // Call each loop iteration; returns true if any value changed.
    bool poll(InputState& state);

private:
    uint8_t _pinFreq, _pinGain, _pinOffset, _pinBtn;

    // Rolling-average buffers for the three pots
    uint16_t _freqBuf[ADC_SAMPLES]   = {};
    uint16_t _gainBuf[ADC_SAMPLES]   = {};
    uint16_t _offsetBuf[ADC_SAMPLES] = {};
    uint8_t  _bufIdx = 0;

    Waveform _waveform     = Waveform::SINE;
    bool     _btnLastState = HIGH;
    uint32_t _btnDebounce  = 0;

    uint16_t rollingAvg(uint16_t* buf);
    uint16_t readAdc(uint8_t pin);
};
