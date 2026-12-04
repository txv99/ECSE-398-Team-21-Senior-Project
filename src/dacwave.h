/**
 * @file dacwave.h
 * @brief Driver interface for waveform generation on the ESP32's built-in
 *        8-bit DACs (GPIO25/DAC1, GPIO26/DAC2).
 *
 * The internal DAC is a bare 8-bit voltage output with no synthesis logic of
 * its own -- this class does the DDS itself: a software phase accumulator
 * drives a lookup table into a FreeRTOS task that streams samples to both DAC
 * pins via the I2S peripheral's "built-in DAC" mode. I2S is used (rather than
 * a hardware-timer ISR calling dacWrite()) so the actual sample clock comes
 * from dedicated DMA hardware and isn't subject to jitter from whatever else
 * the CPU is doing (Wi-Fi, the web server, etc). Gain and offset are applied
 * digitally, per sample, inside that same task -- there is no external
 * gain/offset hardware in this build.
 */
#pragma once
#include <Arduino.h>
#include <atomic>
#include "waveform.h"

/**
 * @brief Software DDS driving the ESP32's internal DACs over I2S.
 *
 * Usage: construct once, call begin() from setup() (after which GPIO25 and
 * GPIO26 both continuously output the current waveform -- there is no
 * separate "start" step), then call setFrequency()/setWaveform()/
 * setEnabled() whenever the desired output changes.
 *
 * GPIO25 and GPIO26 are fixed by the silicon (the only two pins wired to the
 * SoC's DAC channels) and always carry the same signal; there is no way to
 * select just one via the built-in-DAC I2S mode this class uses.
 */
class DacWave {
public:
    DacWave() = default;

    /**
     * @brief Build the waveform lookup tables, bring up the I2S peripheral in
     *        built-in-DAC mode, and start the background sample-generator task.
     *
     * Must be called once before any other DacWave method. After this
     * returns, GPIO25/GPIO26 are already live at the default 1 kHz sine
     * (unless setLocalOutput(false) was called first).
     */
    void begin();

    /**
     * @brief Connect (true) or disconnect (false) the DAC from GPIO25/26.
     *
     * FuncGenPCB mode turns it off: the settings and the generator task keep
     * running (for the previews), but the pins stop driving a signal. May be
     * called before or after begin().
     */
    void setLocalOutput(bool on);
    bool localOutput() const { return _localOut; }

    /**
     * @brief Set the output frequency.
     * @param hz Desired frequency in Hz. Clamped to [GEN_FREQ_MIN, genFreqMax()].
     *
     * Recomputes the 32-bit phase-accumulator increment for the new
     * frequency (freq * 2^32 / DAC_SAMPLE_RATE_HZ) and publishes it to the
     * generator task. Safe to call from the main loop while the task is
     * running -- the increment is stored atomically.
     */
    void setFrequency(float hz);

    /**
     * @brief Select which waveform shape the DAC outputs.
     * @param w Desired waveform (SINE, TRIANGLE, SQUARE or an arbitrary demo shape).
     *
     * Switches which precomputed lookup table the generator task reads from
     * on its next sample block. Does not affect the currently-set frequency.
     */
    void setWaveform(Waveform w);

    /**
     * @brief Set the output amplitude, applied digitally to every sample.
     * @param gain 0 (flat line) ... 255 (full-scale, the table's native swing).
     *
     * Scales each table sample around its 128 (mid-scale) center by
     * gain/255 before it's written to the DAC: out = 128 + (raw-128)*gain/255.
     */
    void setGain(uint8_t gain);

    /**
     * @brief Set the output DC offset, applied digitally to every sample.
     * @param offset 0 ... 255; 128 is the neutral/centered default.
     *
     * Added after gain scaling: out = gain-scaled-sample + (offset-128),
     * then clamped to the DAC's 0-255 range.
     */
    void setOffset(uint8_t offset);

    /// @return The last value passed to setGain() (default 255, full-scale).
    uint8_t getGain() const { return _gain.load(std::memory_order_relaxed); }

    /// @return The last value passed to setOffset() (default 128, centered).
    uint8_t getOffset() const { return _offset.load(std::memory_order_relaxed); }

    /**
     * @brief Enable or mute the output.
     * @param on true = output active, false = output forced to mid-scale
     *           (128, i.e. 0 V-equivalent DC), same as the AD9833 driver's
     *           SLEEP behavior from the caller's point of view.
     *
     * The generator task keeps running either way (I2S needs a continuous
     * sample stream); disabling just swaps in a constant mid-scale sample.
     */
    void setEnabled(bool on);

    /// @return true if the output is currently enabled (not muted).
    bool isEnabled() const { return _enabled.load(std::memory_order_relaxed); }

    /// @return The last frequency value passed to setFrequency(), in Hz.
    float getFrequency() const { return _freqHz; }

    /// @return The last waveform passed to setWaveform().
    Waveform getWaveform() const {
        return static_cast<Waveform>(_waveformIdx.load(std::memory_order_relaxed));
    }

    /**
     * @brief The DAC code (0-255) the generator produces at sample index @p n.
     *
     * Uses the same per-sample math as the output task (assuming phase 0 at
     * n = 0), so a display can draw exactly what is being sent to the DAC.
     */
    uint8_t sampleAt(uint32_t n) const;

    /**
     * @brief Ideal shape (0-255, gain applied around mid-scale) at @p cyclePhase in [0, 1).
     *
     * Unlike sampleAt() this ignores the DAC sample rate, so it can preview
     * frequencies far above what the internal DAC can produce (FuncGenPCB mode).
     * Offset is not applied: on the FuncGenPCB it is a separate DC path (offset
     * DAC), not a shift of these codes, so it can't clip the shape.
     */
    uint8_t shapeAt(double cyclePhase) const;

    /// Raw 256-entry lookup table (0-255, no gain/offset) for @p w; valid after begin().
    static const uint8_t* table(Waveform w);

    /// @return true if gain + offset push any part of the cycle past 0-255.
    bool isClipping() const;

private:
    float _freqHz = 1000.0f;             ///< Cached last-commanded frequency (Hz), main-loop-only.
    Waveform _cachedWaveform = Waveform::SINE; ///< Cached last-commanded waveform, main-loop-only.
    bool _localOut = true;               ///< DAC connected to GPIO25/26 (see setLocalOutput()).
    bool _started = false;               ///< begin() has installed the I2S driver.

    // Shared with the generator task (running on the other core) -- these
    // three are the only state the task reads, so they're the only state
    // that needs to be atomic. Everything else above is written only by the
    // main loop and read only by the main loop (via the getters).
    std::atomic<uint32_t> _phaseInc{0};    ///< Phase-accumulator increment per sample.
    std::atomic<uint8_t>  _waveformIdx{0}; ///< Current Waveform, as its enum value.
    std::atomic<uint8_t>  _gain{255};      ///< Digital amplitude scale, 0-255 (see setGain()).
    std::atomic<uint8_t>  _offset{128};    ///< Digital DC offset, 0-255 (see setOffset()).
    std::atomic<bool>     _enabled{true};

    /// @brief FreeRTOS task entry point; see dacwave.cpp for the sample loop.
    static void genTask(void* param);
};
