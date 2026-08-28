#pragma once
#include <Arduino.h>
#include "dds.h"

struct GenState {
    float    freqHz;
    Waveform waveform;
    uint8_t  gain;
    uint8_t  offset;
    bool     enabled;
};

class WebUI {
public:
    void begin(const GenState& initialState);
    void update(const GenState& s);  // keep local copy fresh for /state endpoint
    void handle();                   // call every loop iteration

private:
    GenState _state = {};
};
