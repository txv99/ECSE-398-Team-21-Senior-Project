#pragma once
#include <Arduino.h>
#include <SPI.h>

enum class Waveform : uint8_t { SINE = 0, TRIANGLE = 1, SQUARE = 2 };

const char* waveformName(Waveform w);

class DDS {
public:
    // spi must already be initialised by the caller (SPI.begin in main.cpp)
    DDS(uint8_t csPin, SPIClass& spi);

    void begin();                  // configure CS pin, send reset then idle
    void setFrequency(float hz);   // FREQREG = hz * 2^28 / MCLK
    void setWaveform(Waveform w);
    void setEnabled(bool on);      // SLEEP1+SLEEP12 when off
    bool isEnabled() const { return _enabled; }

    float    getFrequency() const { return _freq; }
    Waveform getWaveform()  const { return _waveform; }

private:
    uint8_t   _cs;
    SPIClass& _spi;
    float     _freq     = 1000.0f;
    Waveform  _waveform = Waveform::SINE;
    bool      _enabled  = true;
    uint16_t  _ctrl     = 0;      // shadow of the AD9833 control register

    void writeWord(uint16_t word);
    void pushCtrl();
    void pushFreq();
};
