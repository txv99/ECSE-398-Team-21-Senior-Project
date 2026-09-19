/**
 * @file display.h
 * @brief Driver interface for the SSD1306 OLED local status readout.
 *
 * Gives a battery/network-independent way to see the generator's current
 * settings directly on the device, separate from the Wi-Fi web dashboard.
 */
#pragma once
#include <Arduino.h>
#include "dds.h"

/**
 * @brief Renders generator status (frequency, waveform, gain, offset,
 *        enabled state) to a 128x64 SSD1306 OLED over I2C.
 *
 * Stateless from the caller's perspective: every update() call is a full
 * redraw from the values passed in, there is no internal "dirty" tracking.
 */
class Display {
public:
    Display();

    /**
     * @brief Initialize the I2C bus and the SSD1306 controller.
     *
     * Must be called once before update(). Logs an error and returns without
     * throwing if the SSD1306 fails to acknowledge on I2C (e.g. wrong
     * address, no display connected) -- subsequent update() calls will then
     * silently draw to a display object that never initialized.
     */
    void begin();

    /**
     * @brief Redraw the whole screen with the given generator state.
     * @param freqHz  Current output frequency in Hz.
     * @param wave    Current waveform shape.
     * @param gain    Current gain wiper value (0-255).
     * @param offset  Current offset wiper value (0-255).
     * @param enabled Whether DDS output is currently enabled.
     *
     * Call whenever state changes; no throttling needed (called from main
     * loop only when Inputs::poll() reports an actual change), so this never
     * runs unnecessarily on every loop iteration.
     */
    void update(float freqHz, Waveform wave, uint8_t gain, uint8_t offset, bool enabled);

private:
    /**
     * @brief Draw a small icon representing the given waveform shape.
     * @param x,y Top-left corner of the icon.
     * @param w   Waveform to depict.
     *
     * NOTE: declared but not currently called from update() -- reserved for
     * a future layout that adds a graphical waveform icon alongside the text
     * status (see readme.md planned work).
     */
    void drawWaveIcon(int x, int y, Waveform w);
};
