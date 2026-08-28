#pragma once
#include <Arduino.h>
#include <SPI.h>

class AnalogCtrl {
public:
    // spi must already be initialised by the caller.
    // gainCs and offsetCs are the two separate CS pins for the MCP41010s.
    AnalogCtrl(uint8_t gainCs, uint8_t offsetCs, SPIClass& spi);

    void begin();

    // wiper: 0 (minimum) … 255 (maximum, ~10 kΩ end-to-end)
    void setGain(uint8_t wiper);
    void setOffset(uint8_t wiper);

    uint8_t getGain()   const { return _gain; }
    uint8_t getOffset() const { return _offset; }

private:
    uint8_t   _gainCs;
    uint8_t   _offsetCs;
    SPIClass& _spi;
    uint8_t   _gain   = 128;
    uint8_t   _offset = 128;

    void writePot(uint8_t cs, uint8_t value);
};
