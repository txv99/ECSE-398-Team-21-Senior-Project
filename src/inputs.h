/**
 * @file inputs.h
 * @brief Reads and conditions the physical user-interface hardware: three
 *        potentiometers (frequency, gain, offset) and one waveform-select
 *        pushbutton.
 */
#pragma once
#include <Arduino.h>
#include "dds.h"

/// Number of samples averaged together per pot to smooth ADC noise/jitter.
#define ADC_SAMPLES 8

/**
 * @brief Snapshot of the generator's desired settings as derived from the
 *        physical controls.
 *
 * `main.cpp` keeps one persistent InputState and passes it into
 * Inputs::poll() each loop; poll() updates it in place and reports via
 * `changed` whether anything crossed its hysteresis threshold since the
 * last call, so main.cpp knows the values are worth re-applying to the
 * hardware drivers.
 */
struct InputState {
    float    freqHz;       // mapped from pot reading
    uint8_t  gain;         // 0-255
    uint8_t  offset;       // 0-255
    Waveform waveform;     // cycled by button
    bool     changed;      // true if any value changed since last poll
};

/**
 * @brief Debounced, noise-filtered reader for the generator's physical
 *        controls.
 *
 * Each analog pot is read through an N-sample rolling average
 * (see ADC_SAMPLES) to smooth out the ESP32 ADC's inherent read-to-read
 * jitter, and the button is debounced in time. poll() only reports a change
 * once the smoothed reading has moved past a small hysteresis band, so a pot
 * sitting still (but noisy) does not cause spurious hardware writes every
 * loop iteration.
 */
class Inputs {
public:
    /**
     * @param pinFreq   ADC pin for the frequency potentiometer.
     * @param pinGain   ADC pin for the gain potentiometer.
     * @param pinOffset ADC pin for the offset potentiometer.
     * @param pinBtn    Digital pin for the waveform-select pushbutton.
     */
    Inputs(uint8_t pinFreq, uint8_t pinGain, uint8_t pinOffset, uint8_t pinBtn);

    /**
     * @brief Configure the button's pull-up and pre-fill the rolling-average
     *        buffers with real ADC readings.
     *
     * Pre-filling the buffers (rather than leaving them zero-initialized)
     * avoids a startup glitch where the very first poll() would otherwise
     * average real readings against a buffer full of zeros, producing an
     * artificially low result. Must be called once before poll().
     */
    void begin();

    /**
     * @brief Sample all inputs once and update the rolling averages/state.
     * @param state In/out generator state. On entry, compared against the
     *              freshly-sampled values to detect change; on exit, updated
     *              to the latest smoothed readings with `changed` set
     *              accordingly -- unless `remoteMode` suppresses the write
     *              (see below).
     * @param remoteMode When true, the web UI is currently authoritative
     *                    (see WebUI::pollCommand()/main.cpp): physical pots
     *                    and the waveform button are ignored -- and `state`
     *                    left untouched -- unless one of them is physically
     *                    moved/pressed past its hysteresis threshold, which
     *                    immediately reclaims control (see
     *                    physicalActivity()). When false, behaves exactly as
     *                    before remote control existed.
     * @return true if any value changed enough to warrant re-applying it to
     *         the hardware (same as the `changed` field written into state).
     *
     * Call each loop iteration. Cheap enough to call unconditionally: it
     * only performs 3 ADC reads + 1 digital read + integer math, no SPI/I2C
     * traffic of its own.
     */
    bool poll(InputState& state, bool remoteMode);

    /**
     * @brief Whether the most recent poll() call detected direct physical
     *        activity (a pot moved past hysteresis, or the button was
     *        pressed), as opposed to reporting `changed` for other reasons.
     *
     * Used by main.cpp to tell "physical input just reclaimed control from
     * REMOTE mode" apart from an ordinary LOCAL-mode change.
     */
    bool physicalActivity() const { return _physicalActivity; }

private:
    uint8_t _pinFreq, _pinGain, _pinOffset, _pinBtn;

    // Rolling-average buffers for the three pots. Each is a circular buffer
    // of the last ADC_SAMPLES raw readings; rollingAvg() sums and divides
    // the whole buffer, and _bufIdx tracks the next slot to overwrite.
    uint16_t _freqBuf[ADC_SAMPLES]   = {};
    uint16_t _gainBuf[ADC_SAMPLES]   = {};
    uint16_t _offsetBuf[ADC_SAMPLES] = {};
    uint8_t  _bufIdx = 0;

    Waveform _waveform     = Waveform::SINE;  ///< Latched by button presses; not read from a pot.
    bool     _btnLastState = HIGH;             ///< Previous raw button reading, for edge detection.
    uint32_t _btnDebounce  = 0;                ///< millis() timestamp of the last accepted press.
    bool     _physicalActivity = false;        ///< Set by the most recent poll(); see physicalActivity().

    // The pot-mapped values this class itself last wrote into an InputState.
    // Movement is measured against these, NOT against the caller's `state`
    // directly -- `state` can be set to an arbitrary value by the web UI
    // (see main.cpp/webui.h), and comparing a fresh pot reading against a
    // web-set target that happens to differ from the pot's physical position
    // would misreport "the user turned the knob" with the knob untouched.
    // Defaults match InputState's own boot defaults in main.cpp.
    float   _lastFreq   = 1000.0f;
    uint8_t _lastGain   = 128;
    uint8_t _lastOffset = 128;

    /**
     * @brief Average all ADC_SAMPLES entries of a rolling buffer.
     * @param buf Pointer to one of the three sample buffers.
     * @return The arithmetic mean of the buffer's contents (still 12-bit range).
     */
    uint16_t rollingAvg(uint16_t* buf);

    /**
     * @brief Read one ADC pin.
     * @param pin GPIO to sample.
     * @return Raw 12-bit ADC reading (0-4095).
     */
    uint16_t readAdc(uint8_t pin);
};
