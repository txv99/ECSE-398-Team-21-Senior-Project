#pragma once
#include <Arduino.h>
#include "dds.h"

class Display {
public:
    Display();
    void begin();

    // Call whenever state changes; no throttling needed (called from main loop on change).
    void update(float freqHz, Waveform wave, uint8_t gain, uint8_t offset, bool enabled);

private:
    void drawWaveIcon(int x, int y, Waveform w);
};
