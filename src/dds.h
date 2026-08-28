/**
 * @file dds.h
 * @brief Driver interface for the AD9833 direct digital synthesis (DDS) chip.
 *
 * The AD9833 is a low-power SPI-controlled waveform generator capable of
 * producing sine, triangle, and square waves at frequencies commanded via a
 * 28-bit frequency register. This class owns all SPI framing and register
 * bit-twiddling required to drive one AD9833 over a shared SPI bus.
 */
#pragma once
#include <Arduino.h>
#include <SPI.h>

/// The three waveform shapes the AD9833 can produce.
enum class Waveform : uint8_t { SINE = 0, TRIANGLE = 1, SQUARE = 2 };

/**
 * @brief Human-readable name for a waveform, used for logging and UI display.
 * @param w Waveform to name.
 * @return Static string ("SINE", "TRIANGLE", "SQUARE", or "UNKNOWN").
 */
const char* waveformName(Waveform w);

/**
 * @brief Thin driver around a single AD9833 DDS chip on a shared SPI bus.
 *
 * Usage: construct once with the chip's CS pin and a reference to an
 * already-configured SPIClass, call begin() once in setup(), then call
 * setFrequency()/setWaveform()/setEnabled() whenever the desired output
 * changes. The class tracks the chip's control register locally (_ctrl) so
 * each setter only needs to modify the relevant bits before re-sending the
 * whole register — the AD9833 has no readback, so this shadow copy is the
 * only source of truth for "what did we last tell the chip."
 */
class DDS {
public:
    /**
     * @param csPin Chip-select GPIO for this AD9833 (active low).
     * @param spi   SPI bus to use. Caller must have already called
     *              spi.begin(...) with the shared SCK/MOSI/MISO pins before
     *              any DDS method is used.
     */
    DDS(uint8_t csPin, SPIClass& spi);

    /**
     * @brief Bring the chip out of reset and load default frequency/waveform.
     *
     * Configures the CS pin as an output, then performs the AD9833 power-up
     * sequence: assert RESET + enable 28-bit frequency writes (B28), load the
     * initial frequency register, then clear RESET so the output goes live.
     * Must be called once before any other DDS method.
     */
    void begin();

    /**
     * @brief Set the output frequency.
     * @param hz Desired frequency in Hz. Clamped to [DDS_FREQ_MIN, DDS_FREQ_MAX]
     *           before being applied.
     *
     * Recomputes and writes the 28-bit AD9833 frequency register
     * (FREQREG = hz * 2^28 / MCLK). Safe to call repeatedly; only issues SPI
     * traffic, does not touch the control register.
     */
    void setFrequency(float hz);

    /**
     * @brief Select which waveform shape the AD9833 outputs.
     * @param w Desired waveform (SINE, TRIANGLE, or SQUARE).
     *
     * Updates the shadow control register's OPBITEN/DIV2/MODE bits and
     * re-sends it. Does not affect the currently-loaded frequency.
     */
    void setWaveform(Waveform w);

    /**
     * @brief Power the DDS output on or off without losing its configuration.
     * @param on true = output active, false = output disabled (SLEEP1+SLEEP12 set).
     *
     * Frequency and waveform registers are preserved while disabled; calling
     * setEnabled(true) resumes output at the same settings without needing to
     * reconfigure frequency/waveform.
     */
    void setEnabled(bool on);

    /// @return true if the DDS output is currently enabled (not sleeping).
    bool isEnabled() const { return _enabled; }

    /// @return The last frequency value passed to setFrequency(), in Hz.
    float    getFrequency() const { return _freq; }

    /// @return The last waveform passed to setWaveform().
    Waveform getWaveform()  const { return _waveform; }

private:
    uint8_t   _cs;              ///< Chip-select GPIO for this AD9833.
    SPIClass& _spi;              ///< Shared SPI bus reference (not owned).
    float     _freq     = 1000.0f;          ///< Cached last-commanded frequency (Hz).
    Waveform  _waveform = Waveform::SINE;   ///< Cached last-commanded waveform.
    bool      _enabled  = true;             ///< Cached enabled/sleeping state.
    uint16_t  _ctrl     = 0;      ///< Shadow of the AD9833 control register (16-bit).
                                   ///< The AD9833 is write-only, so this is the only
                                   ///< record of which control bits are currently set.

    /**
     * @brief Send one raw 16-bit word to the AD9833 over SPI.
     * @param word Word to transmit (already tagged with any register-select bits).
     *
     * Wraps the transfer in beginTransaction/endTransaction with the AD9833's
     * required SPI mode (Mode 2) so it can safely interleave with other
     * devices (the MCP41010 pots) sharing the same physical bus.
     */
    void writeWord(uint16_t word);

    /// Write the current shadow control register (_ctrl) to the chip.
    void pushCtrl();

    /**
     * @brief Compute and write the 28-bit frequency register for the current _freq.
     *
     * The AD9833's FREQ0 register is 28 bits wide but the SPI interface is
     * 16 bits, so the value is split into two 14-bit halves (LSBs then MSBs)
     * and written as two separate words, per datasheet requirement that B28
     * be set and LSBs be sent before MSBs.
     */
    void pushFreq();
};
