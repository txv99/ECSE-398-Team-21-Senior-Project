/**
 * @file dds.cpp
 * @brief Implementation of the AD9833 DDS driver (see dds.h for the public API).
 *
 * Register reference (AD9833 datasheet, "Control Register" section):
 *   D15 D14  = 00 -> writing to the control register (this is the default,
 *              i.e. any word where bits 15:14 are not the FREQ0/FREQ1/PHASE0/
 *              PHASE1 tag is interpreted as a control-register write).
 *   D13 (B28)   = 1 -> the next two writes to a FREQx register are the LSBs
 *                 then MSBs of one combined 28-bit word (rather than two
 *                 independent 14-bit writes).
 *   D12 (HLB)   = only meaningful when B28=0; unused here since B28 is always 1.
 *   D8  (RESET) = 1 -> holds the DDS core in reset (output forced to midscale).
 *   D7  (SLEEP1)  = 1 -> disables the internal MCLK buffer (stops the DDS core).
 *   D6  (SLEEP12) = 1 -> powers down the on-board DAC.
 *   D5  (OPBITEN) = 1 -> routes the MSB of the DAC/phase accumulator to the
 *                 SIGN BIT OUT pin instead of the analog sine/triangle output,
 *                 which is how the chip produces a square wave.
 *   D3  (DIV2)    = only meaningful when OPBITEN=1; selects whether the SIGN
 *                 BIT OUT toggles at the DAC's full internal rate or at half
 *                 that rate. Set here so the square wave's fundamental
 *                 frequency matches the programmed FREQ register exactly.
 *   D1  (MODE)    = 1 -> triangle wave instead of sine (ignored when OPBITEN=1).
 */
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

// FREQ0 register address tag (bits 15:14 = 01) — selects the FREQ0 register
// as the destination for the 14-bit payload in the low bits of the word.
// The AD9833 also has a FREQ1/PHASE0/PHASE1 register set that this driver
// never uses; only FREQ0 is written.
#define AD_FREQ0  0x4000

// The AD9833 uses SPI Mode 2: CPOL=1, CPHA=0, MSB first, max 40 MHz.
// 8 MHz is used here for margin/signal-integrity headroom on breadboard wiring.
static const SPISettings kDdsSpiSettings(8000000, MSBFIRST, SPI_MODE2);

/// @see dds.h waveformName()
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
    digitalWrite(_cs, HIGH);   // deselected (active-low CS) until first transfer

    // Assert RESET, enable B28 for 28-bit frequency writes.
    // B28 must be set before any FREQ0 write, and RESET is held during
    // configuration so the analog output doesn't glitch while we set up.
    _ctrl = AD_B28 | AD_RESET;
    pushCtrl();
    delayMicroseconds(10);   // datasheet-recommended settle time after reset assert

    // Load initial frequency (1 kHz) and waveform (SINE, since _waveform's
    // default member value hasn't been touched yet and _ctrl's waveform bits
    // are already all clear from the assignment above).
    pushFreq();

    // Clear RESET bit — output becomes active with the frequency/waveform
    // just loaded above.
    _ctrl &= ~AD_RESET;
    pushCtrl();
}

void DDS::setFrequency(float hz) {
    // Guard against the pot/UI commanding a frequency outside the range the
    // rest of the system (log mapping, display formatting) was designed for.
    hz = constrain(hz, DDS_FREQ_MIN, DDS_FREQ_MAX);
    _freq = hz;
    pushFreq();

    Serial.printf("[DDS] freq=%.2f Hz  FREQREG=%lu\n",
                  _freq,
                  (uint32_t)roundf(_freq * (float)(1UL << 28) / (float)DDS_MCLK_HZ));
}

void DDS::setWaveform(Waveform w) {
    _waveform = w;

    // Clear waveform-related bits before setting the ones for the new mode —
    // each case below only ever needs to *set* bits, never explicitly clear
    // a subset, because we start from a known-clear baseline every call.
    _ctrl &= ~(AD_OPBITEN | AD_DIV2 | AD_MODE);

    switch (w) {
        case Waveform::SINE:
            // OPBITEN=0, MODE=0 is the AD9833's power-on default sine mode;
            // nothing further to set.
            break;
        case Waveform::TRIANGLE:
            _ctrl |= AD_MODE;          // OPBITEN=0, MODE=1
            break;
        case Waveform::SQUARE:
            // OPBITEN=1, DIV2=1 -> square at exact frequency register value
            // (MSB of phase accumulator runs at 2x f_out; DIV2 halves it back)
            _ctrl |= AD_OPBITEN | AD_DIV2;
            break;
    }
    pushCtrl();
    Serial.printf("[DDS] waveform=%s\n", waveformName(_waveform));
}

void DDS::setEnabled(bool on) {
    _enabled = on;
    if (on) {
        // Clearing SLEEP1/SLEEP12 resumes output using whatever frequency/
        // waveform bits are already latched in _ctrl — no need to re-send
        // frequency or waveform separately.
        _ctrl &= ~(AD_SLEEP1 | AD_SLEEP12);
    } else {
        _ctrl |= AD_SLEEP1 | AD_SLEEP12;
    }
    pushCtrl();
}

// ── Private helpers ──────────────────────────────────────────────────────────

void DDS::writeWord(uint16_t word) {
    // beginTransaction/endTransaction claims the shared SPI bus for the
    // duration of this one 16-bit transfer, which is what allows the AD9833
    // and the two MCP41010 pots (different SPI mode/clock) to coexist safely
    // on the same physical SCK/MOSI/MISO lines.
    _spi.beginTransaction(kDdsSpiSettings);
    digitalWrite(_cs, LOW);         // select this chip
    _spi.transfer16(word);          // MSB-first 16-bit word, per AD9833 protocol
    digitalWrite(_cs, HIGH);        // deselect
    _spi.endTransaction();
}

void DDS::pushCtrl() {
    writeWord(_ctrl);
}

void DDS::pushFreq() {
    // FREQREG = f_out x 2^28 / MCLK  (28-bit result), per AD9833 datasheet.
    // This is the core DDS math: the chip's internal 28-bit phase accumulator
    // increments by FREQREG every MCLK cycle, and wraps at 2^28, so the
    // output frequency is FREQREG * MCLK / 2^28 -- solving for FREQREG gives
    // the formula below.
    uint32_t freqWord = (uint32_t)roundf(_freq * (float)(1UL << 28) / (float)DDS_MCLK_HZ);
    freqWord &= 0x0FFFFFFF; // clamp to 28 bits (defensive; roundf should already fit)

    // Split the 28-bit value into two 14-bit halves and tag each with the
    // FREQ0 register-select bits, since the SPI interface can only move
    // 16 bits per transfer.
    uint16_t lsb = AD_FREQ0 | (uint16_t)(freqWord & 0x3FFF);        // lower 14 bits
    uint16_t msb = AD_FREQ0 | (uint16_t)((freqWord >> 14) & 0x3FFF); // upper 14 bits

    // B28=1 must already be set in _ctrl (done once in begin()) before this
    // pair of writes; per datasheet, LSBs must be written before MSBs when
    // B28 mode is active.
    writeWord(lsb);
    writeWord(msb);
}
