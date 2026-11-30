/**
 * @file touchui.h
 * @brief On-device UI for the 3.5" 480x320 ST7796 + XPT2046 touchscreen.
 *
 * Draws the waveform being generated plus touch controls for shape, output
 * on/off, frequency, amplitude and DC level. The trace is computed by the same
 * code that feeds the DAC (DacWave::sampleAt), so it shows gain, offset,
 * clipping and sample-rate steps -- but it is NOT a measurement of the pin.
 */
#pragma once
#include <Arduino.h>
#include "dacwave.h"

class TouchUI {
public:
    /**
     * @brief Bring up the display and draw the main screen.
     *
     * On the very first boot this blocks in the four-corner touch calibration
     * (result saved to NVS), so call it after the DAC is already running.
     */
    void begin(DacWave& dac);

    /**
     * @brief Poll touch and redraw whatever changed. Call every loop().
     * @return true if a generator setting was changed by the user.
     */
    bool handle();

    /// Redraw after the settings were changed elsewhere (the web page).
    void sync();

private:
    enum Param : uint8_t { P_FREQ, P_AMPL, P_LEVEL, P_COUNT };
    enum class Grab : uint8_t { NONE, SLIDER, STEP };

    DacWave* _dac = nullptr;

    bool     _keypad = false;        ///< true while the numeric keypad is open
    Param    _param = P_FREQ;        ///< parameter being dragged / stepped / typed
    Grab     _grab = Grab::NONE;     ///< what the current touch is holding
    int      _stepDir = 0;           ///< -1 or +1 while a step button is held
    uint32_t _nextRepeat = 0;
    uint16_t _repeats = 0;
    int      _lastX = 0;

    uint8_t  _hits = 0, _misses = 0; ///< touch debounce counters
    bool     _down = false;
    uint32_t _lastPoll = 0;
    uint32_t _bootPressedAt = 0;

    int      _shownWave = -1;        ///< what drawButtons() last drew
    bool     _shownOn = false;

    char     _entry[10] = "";        ///< keypad text

    void calibrate();
    void drawMain();
    void drawScope();
    void drawButtons();
    void drawRow(Param p);
    void drawKeypad();
    void drawEntry(bool rangeError = false);

    bool onPress(int x, int y);
    bool onHold(int x);
    bool keypadPress(int x, int y);
    bool step(Param p, int dir, int mult);
    bool setFromSlider(int x);
    void refresh(Param p);
    float sliderPos(Param p) const;  ///< 0..1
    void  formatValue(Param p, char* out, size_t n) const;
};
