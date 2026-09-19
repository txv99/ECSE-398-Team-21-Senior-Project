/**
 * @file analogctrl.cpp
 * @brief Implementation of the MCP41010 digital-potentiometer driver
 *        (see analogctrl.h for the public API).
 *
 * MCP41010 command byte format (datasheet "Serial Commands"):
 *   bits[7:6] = command   (00 = write data, 01 = shutdown, ...) -> 00 here
 *   bits[5:4] = potentiometer select (01 = wiper 0; this part only has one
 *               wiper, so this is fixed)
 *   bits[3:0] = don't care / reserved -> left as 0001 to match the value
 *               used during bring-up testing of this driver
 * The command byte is followed by a second byte: the 8-bit wiper value.
 */
#include "analogctrl.h"

// MCP41010 command byte: bits[7:6]=00 (write), bits[5:4]=01 (wiper 0), bits[3:0]=0001
#define MCP_CMD_WRITE 0x11

// MCP41010 uses SPI Mode 0: CPOL=0, CPHA=0, MSB first, max 10 MHz.
// 5 MHz is used here for margin/signal-integrity headroom on breadboard wiring.
static const SPISettings kPotSpiSettings(5000000, MSBFIRST, SPI_MODE0);

AnalogCtrl::AnalogCtrl(uint8_t gainCs, uint8_t offsetCs, SPIClass& spi)
    : _gainCs(gainCs), _offsetCs(offsetCs), _spi(spi) {}

void AnalogCtrl::begin() {
    pinMode(_gainCs,   OUTPUT);
    pinMode(_offsetCs, OUTPUT);
    digitalWrite(_gainCs,   HIGH);   // deselected (active-low CS) until first transfer
    digitalWrite(_offsetCs, HIGH);

    // Push the default (member-initialized) wiper values so both pots start
    // in a known state that matches what this object reports via
    // getGain()/getOffset() before any explicit setGain/setOffset call.
    writePot(_gainCs,   _gain);
    writePot(_offsetCs, _offset);
}

void AnalogCtrl::setGain(uint8_t wiper) {
    _gain = wiper;
    writePot(_gainCs, wiper);
    // Gain pot wiper voltage (Vw) ~= wiper/255 x Vcc (unloaded).
    // Actual output amplitude depends on surrounding circuit -- this log
    // line reports the pot's own percentage, not a calibrated amplitude,
    // until the analog stage is built and characterized.
    Serial.printf("[GAIN] wiper=%u  (%.1f%% of full scale)\n",
                  wiper, wiper / 255.0f * 100.0f);
}

void AnalogCtrl::setOffset(uint8_t wiper) {
    _offset = wiper;
    writePot(_offsetCs, wiper);
    // Offset pot: 128 = midpoint (0 V offset if Vref symmetrical).
    // Probe the offset summing junction to verify; sign depends on your
    // schematic once the analog conditioning circuit is designed/built.
    Serial.printf("[OFFSET] wiper=%u  (%.1f%% of full scale)\n",
                  wiper, wiper / 255.0f * 100.0f);
}

void AnalogCtrl::writePot(uint8_t cs, uint8_t value) {
    // Same beginTransaction/endTransaction pattern as DDS::writeWord — this
    // is what lets the AD9833 (SPI Mode 2, 8 MHz) and these pots (SPI Mode 0,
    // 5 MHz) safely share one physical bus despite different SPI settings.
    _spi.beginTransaction(kPotSpiSettings);
    digitalWrite(cs, LOW);               // select the target pot (gain or offset)
    _spi.transfer(MCP_CMD_WRITE);        // command byte: write to wiper 0
    _spi.transfer(value);                // data byte: new wiper position
    digitalWrite(cs, HIGH);              // deselect
    _spi.endTransaction();
}
