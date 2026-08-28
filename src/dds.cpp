#include "dds.h"
#include "config.h"

// AD9833 control register bit positions
#define AD_B28    (1 << 13)
#define AD_HLB    (1 << 12)
#define AD_RESET  (1 <<  8)
#define AD_SLEEP1 (1 <<  7)   // powers down MCLK input
#define AD_SLEEP12 (1 << 6)   // powers down internal DAC
#define AD_OPBITEN (1 << 5)   // 1 = square wave out
#define AD_DIV2   (1 <<  3)   // 1 = divide MSB by 2 (keeps freq correct for sq wave)
#define AD_MODE   (1 <<  1)   // 1 = triangle

// FREQ0 register address tag (bits 15:14 = 01)
#define AD_FREQ0  0x4000

// The AD9833 uses SPI Mode 2: CPOL=1, CPHA=0, MSB first, max 40 MHz
static const SPISettings kDdsSpiSettings(8000000, MSBFIRST, SPI_MODE2);

const char* waveformName(Waveform w) {
    switch (w) {
        case Waveform::SINE:     return "SINE";
        case Waveform::TRIANGLE: return "TRIANGLE";
        case Waveform::SQUARE:   return "SQUARE";
    }
    return "UNKNOWN";
}

DDS::DDS(uint8_t csPin, SPIClass& spi) : _cs(csPin), _spi(spi) {}

void DDS::begin() {
    pinMode(_cs, OUTPUT);
    digitalWrite(_cs, HIGH);

    // Assert RESET, enable B28 for 28-bit frequency writes
    _ctrl = AD_B28 | AD_RESET;
    pushCtrl();
    delayMicroseconds(10);

    // Load initial frequency (1 kHz) and waveform (SINE)
    pushFreq();

    // Clear RESET bit — output becomes active
    _ctrl &= ~AD_RESET;
    pushCtrl();
}

void DDS::setFrequency(float hz) {
    hz = constrain(hz, DDS_FREQ_MIN, DDS_FREQ_MAX);
    _freq = hz;
    pushFreq();

    Serial.printf("[DDS] freq=%.2f Hz  FREQREG=%lu\n",
                  _freq,
                  (uint32_t)roundf(_freq * (float)(1UL << 28) / (float)DDS_MCLK_HZ));
}

void DDS::setWaveform(Waveform w) {
    _waveform = w;

    // Clear waveform-related bits
    _ctrl &= ~(AD_OPBITEN | AD_DIV2 | AD_MODE);

    switch (w) {
        case Waveform::SINE:
            // OPBITEN=0, MODE=0
            break;
        case Waveform::TRIANGLE:
            _ctrl |= AD_MODE;          // OPBITEN=0, MODE=1
            break;
        case Waveform::SQUARE:
            // OPBITEN=1, DIV2=1 → square at exact frequency register value
            // (MSB of phase accumulator runs at 2×f_out; DIV2 halves it back)
            _ctrl |= AD_OPBITEN | AD_DIV2;
            break;
    }
    pushCtrl();
    Serial.printf("[DDS] waveform=%s\n", waveformName(_waveform));
}

void DDS::setEnabled(bool on) {
    _enabled = on;
    if (on) {
        _ctrl &= ~(AD_SLEEP1 | AD_SLEEP12);
    } else {
        _ctrl |= AD_SLEEP1 | AD_SLEEP12;
    }
    pushCtrl();
}

// ── Private helpers ──────────────────────────────────────────────────────────

void DDS::writeWord(uint16_t word) {
    _spi.beginTransaction(kDdsSpiSettings);
    digitalWrite(_cs, LOW);
    _spi.transfer16(word);
    digitalWrite(_cs, HIGH);
    _spi.endTransaction();
}

void DDS::pushCtrl() {
    writeWord(_ctrl);
}

void DDS::pushFreq() {
    // FREQREG = f_out × 2^28 / MCLK  (28-bit result)
    uint32_t freqWord = (uint32_t)roundf(_freq * (float)(1UL << 28) / (float)DDS_MCLK_HZ);
    freqWord &= 0x0FFFFFFF; // clamp to 28 bits

    uint16_t lsb = AD_FREQ0 | (uint16_t)(freqWord & 0x3FFF);        // lower 14 bits
    uint16_t msb = AD_FREQ0 | (uint16_t)((freqWord >> 14) & 0x3FFF); // upper 14 bits

    // B28=1 must be set in ctrl before writing; write LSBs first, then MSBs
    writeWord(lsb);
    writeWord(msb);
}
