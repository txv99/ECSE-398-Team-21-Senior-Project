#include "analogctrl.h"

// MCP41010 command byte: bits[7:6]=00 (write), bits[5:4]=01 (wiper 0), bits[3:0]=0001
#define MCP_CMD_WRITE 0x11

// MCP41010 uses SPI Mode 0: CPOL=0, CPHA=0, MSB first, max 10 MHz
static const SPISettings kPotSpiSettings(5000000, MSBFIRST, SPI_MODE0);

AnalogCtrl::AnalogCtrl(uint8_t gainCs, uint8_t offsetCs, SPIClass& spi)
    : _gainCs(gainCs), _offsetCs(offsetCs), _spi(spi) {}

void AnalogCtrl::begin() {
    pinMode(_gainCs,   OUTPUT);
    pinMode(_offsetCs, OUTPUT);
    digitalWrite(_gainCs,   HIGH);
    digitalWrite(_offsetCs, HIGH);

    writePot(_gainCs,   _gain);
    writePot(_offsetCs, _offset);
}

void AnalogCtrl::setGain(uint8_t wiper) {
    _gain = wiper;
    writePot(_gainCs, wiper);
    // Gain pot wiper voltage (Vw) ≈ wiper/255 × Vcc (unloaded).
    // Actual output amplitude depends on surrounding circuit.
    Serial.printf("[GAIN] wiper=%u  (%.1f%% of full scale)\n",
                  wiper, wiper / 255.0f * 100.0f);
}

void AnalogCtrl::setOffset(uint8_t wiper) {
    _offset = wiper;
    writePot(_offsetCs, wiper);
    // Offset pot: 128 = midpoint (0 V offset if Vref symmetrical).
    // Probe the offset summing junction to verify; sign depends on your schematic.
    Serial.printf("[OFFSET] wiper=%u  (%.1f%% of full scale)\n",
                  wiper, wiper / 255.0f * 100.0f);
}

void AnalogCtrl::writePot(uint8_t cs, uint8_t value) {
    _spi.beginTransaction(kPotSpiSettings);
    digitalWrite(cs, LOW);
    _spi.transfer(MCP_CMD_WRITE);
    _spi.transfer(value);
    digitalWrite(cs, HIGH);
    _spi.endTransaction();
}
