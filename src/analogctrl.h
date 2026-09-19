/**
 * @file analogctrl.h
 * @brief Driver interface for the two MCP41010 digital potentiometers used
 *        to shape the DDS output's gain and DC offset.
 *
 * The AD9833 alone only produces a fixed-amplitude waveform centered at a
 * fixed DC level; the two MCP41010 digital pots sit in the downstream analog
 * conditioning circuit (not implemented in this repository yet) to make
 * amplitude and offset adjustable under firmware control.
 */
#pragma once
#include <Arduino.h>
#include <SPI.h>

/**
 * @brief Controls a pair of MCP41010 single-channel digital potentiometers
 *        (one for gain, one for offset) over a shared SPI bus.
 *
 * Each MCP41010 is a 256-position (8-bit), 10 kOhm digital pot with its own
 * chip-select line. This class only tracks the two wiper values it has sent;
 * it does not know (and cannot know, since the chip has no readback) what
 * voltage that wiper position actually corresponds to in the finished analog
 * circuit -- that mapping depends on the surrounding hardware and must be
 * calibrated once the circuit is built (see readme.md).
 */
class AnalogCtrl {
public:
    /**
     * @param gainCs   Chip-select GPIO for the gain-stage MCP41010.
     * @param offsetCs Chip-select GPIO for the offset-stage MCP41010.
     * @param spi      SPI bus to use; caller must have already called
     *                 spi.begin(...) before any AnalogCtrl method is used.
     */
    AnalogCtrl(uint8_t gainCs, uint8_t offsetCs, SPIClass& spi);

    /**
     * @brief Configure both CS pins and push the default (midpoint) wiper
     *        value to each pot. Must be called once before setGain/setOffset.
     */
    void begin();

    /**
     * @brief Set the gain-stage potentiometer's wiper position.
     * @param wiper 0 (minimum) ... 255 (maximum, ~10 kOhm end-to-end).
     */
    void setGain(uint8_t wiper);

    /**
     * @brief Set the offset-stage potentiometer's wiper position.
     * @param wiper 0 (minimum) ... 255 (maximum, ~10 kOhm end-to-end).
     *              128 is the design-intent midpoint (nominally 0 V added
     *              offset assuming a symmetrical reference circuit -- verify
     *              once hardware exists).
     */
    void setOffset(uint8_t wiper);

    /// @return The last wiper value passed to setGain().
    uint8_t getGain()   const { return _gain; }

    /// @return The last wiper value passed to setOffset().
    uint8_t getOffset() const { return _offset; }

private:
    uint8_t   _gainCs;    ///< Chip-select GPIO for the gain pot.
    uint8_t   _offsetCs;  ///< Chip-select GPIO for the offset pot.
    SPIClass& _spi;       ///< Shared SPI bus reference (not owned).
    uint8_t   _gain   = 128;  ///< Cached last-commanded gain wiper value.
    uint8_t   _offset = 128;  ///< Cached last-commanded offset wiper value.

    /**
     * @brief Send an MCP41010 "write wiper" command over SPI.
     * @param cs    Chip-select pin of the target pot (gain or offset).
     * @param value Wiper value to write (0-255).
     */
    void writePot(uint8_t cs, uint8_t value);
};
