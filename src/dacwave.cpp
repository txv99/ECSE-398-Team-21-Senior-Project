/**
 * @file dacwave.cpp
 * @brief Implementation of the internal-DAC software DDS (see dacwave.h).
 *
 * DDS math: a 32-bit phase accumulator increments by `_phaseInc` every
 * sample; the top 8 bits of the accumulator index a 256-entry lookup table.
 *   phaseInc = round(freq * 2^32 / DAC_SAMPLE_RATE_HZ)
 *   tableIndex = phase >> 24
 * This gives exact frequency resolution of DAC_SAMPLE_RATE_HZ / 2^32 Hz
 * (a small fraction of a Hz at the sample rates used here) and, as with any
 * fixed-table DDS, fewer effective samples per cycle (more harmonic
 * distortion) as the requested frequency approaches DAC_SAMPLE_RATE_HZ / 2.
 *
 * Gain/offset are applied per-sample after the table lookup (see genTask):
 * the raw table value is scaled around its 128 mid-point by gain/255, then
 * shifted by offset-128, then clamped back to the DAC's 0-255 range.
 */
#include "dacwave.h"
#include "config.h"
#include "appmode.h"
#include <driver/i2s.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <math.h>

namespace {

// One lookup table per Waveform value, built once in begin() and read-only
// for the lifetime of the program after that -- safe to share with the
// generator task without any locking.
uint8_t g_tables[WAVE_COUNT][DAC_TABLE_SIZE];

float gauss(float t, float mu, float sigma) {
    const float d = (t - mu) / sigma;
    return expf(-0.5f * d * d);
}

// One period of each arbitrary demo shape, t in [0, 1). Any scale: the table
// is normalized to the full 0-255 DAC range afterwards.
float arbValue(Waveform w, float t) {
    const float TWO_PI_T = 2.0f * PI * t;
    switch (w) {
        case Waveform::SAWTOOTH:    // linear ramp, then a sharp reset
            return t;
        case Waveform::ECG:         // P wave, QRS complex, T wave on a flat baseline
            return 0.15f * gauss(t, 0.18f, 0.025f) - 0.12f * gauss(t, 0.37f, 0.008f) +
                   1.00f * gauss(t, 0.40f, 0.010f) - 0.25f * gauss(t, 0.43f, 0.010f) +
                   0.30f * gauss(t, 0.65f, 0.045f);
        case Waveform::SINC: {      // sin(x)/x, +-3 lobes each side
            const float x = (t - 0.5f) * 12.0f * PI;
            return fabsf(x) < 1e-6f ? 1.0f : sinf(x) / x;
        }
        case Waveform::AM:          // 16-cycle carrier, 80 % sine envelope
            return (1.0f + 0.8f * sinf(TWO_PI_T)) * sinf(16.0f * TWO_PI_T);
        case Waveform::DAMPED:      // struck-bell ring-down: 10 cycles decaying
            return expf(-5.0f * t) * sinf(10.0f * TWO_PI_T);
        case Waveform::STAIRS:      // 8-step staircase
            return floorf(t * 8.0f) / 7.0f;
        case Waveform::FOURIER: {   // square from its first 5 odd harmonics (Gibbs ripple)
            float v = 0;
            for (int k = 1; k <= 9; k += 2) v += sinf(k * TWO_PI_T) / k;
            return v;
        }
        case Waveform::CHIRP:       // 1 -> 13 cycles/period sweep, whole cycles so it loops cleanly
            return sinf(TWO_PI_T * (1.0f + 6.0f * t));
        default:
            return 0;
    }
}

void buildTables() {
    for (int i = 0; i < DAC_TABLE_SIZE; i++) {
        float phase = (float)i / (float)DAC_TABLE_SIZE; // 0.0 .. 1.0 through one cycle

        // SINE: centered at 128, full 8-bit swing.
        g_tables[(int)Waveform::SINE][i] =
            (uint8_t)lroundf(127.5f + 127.5f * sinf(2.0f * PI * phase));

        // TRIANGLE: linear ramp 0->255 over the first half, 255->0 over the second.
        g_tables[(int)Waveform::TRIANGLE][i] =
            (uint8_t)(phase < 0.5f
                ? lroundf(510.0f * phase)
                : lroundf(510.0f * (1.0f - phase)));

        // SQUARE: high for the first half of the cycle, low for the second --
        // matches the AD9833 driver's 50% duty square wave.
        g_tables[(int)Waveform::SQUARE][i] = (phase < 0.5f) ? 255 : 0;
    }

    // Arbitrary shapes: compute, then stretch min..max to 0..255 so each one
    // uses the DAC's full swing (gain/offset then apply as for the others).
    for (int w = FIRST_ARB; w < WAVE_COUNT; w++) {
        static float v[DAC_TABLE_SIZE];
        float lo = 1e9f, hi = -1e9f;
        for (int i = 0; i < DAC_TABLE_SIZE; i++) {
            v[i] = arbValue((Waveform)w, (float)i / DAC_TABLE_SIZE);
            lo = min(lo, v[i]);
            hi = max(hi, v[i]);
        }
        for (int i = 0; i < DAC_TABLE_SIZE; i++)
            g_tables[w][i] = (uint8_t)lroundf((v[i] - lo) * 255.0f / (hi - lo));
    }
}

// Gain then offset, unclamped. Shared by the output task and sampleAt().
inline int scaleSample(uint8_t code, uint8_t gain, int offset) {
    return 128 + ((int)code - 128) * gain / 255 + offset;
}

} // namespace

void DacWave::genTask(void* param) {
    DacWave* self = static_cast<DacWave*>(param);

    // Stereo (L+R), 16-bit-per-channel buffer: I2S built-in DAC mode always
    // moves 16-bit stereo frames, using only the top 8 bits of each 16-bit
    // sample as the actual DAC value. Both channels are filled with the same
    // sample since GPIO25/GPIO26 are meant to carry the same signal.
    static int16_t buf[DAC_BUF_SAMPLES * 2];
    uint32_t phase = 0;

    for (;;) {
        const uint32_t inc    = self->_phaseInc.load(std::memory_order_relaxed);
        const uint8_t  wf     = self->_waveformIdx.load(std::memory_order_relaxed);
        const uint8_t  gain   = self->_gain.load(std::memory_order_relaxed);
        const int      offset = (int)self->_offset.load(std::memory_order_relaxed) - 128;
        const bool     en     = self->_enabled.load(std::memory_order_relaxed);
        const uint8_t* table  = g_tables[wf];

        for (int i = 0; i < DAC_BUF_SAMPLES; i++) {
            int scaled = scaleSample(table[phase >> 24], gain, offset);
            uint8_t sample = en ? (uint8_t)constrain(scaled, 0, 255) : 128; // 128 = mid-scale (muted)
            int16_t s16 = (int16_t)((uint16_t)sample << 8);
            buf[2 * i]     = s16; // left  -> GPIO26
            buf[2 * i + 1] = s16; // right -> GPIO25
            phase += inc;
        }

        // Blocks until the DMA engine has room for another buffer's worth of
        // samples -- this is what paces the task at DAC_SAMPLE_RATE_HZ
        // without it needing its own timer.
        size_t written = 0;
        i2s_write(I2S_NUM_0, buf, sizeof(buf), &written, portMAX_DELAY);
    }
}

void DacWave::begin() {
    buildTables();

    i2s_config_t cfg = {};
    cfg.mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX | I2S_MODE_DAC_BUILT_IN);
    cfg.sample_rate = DAC_SAMPLE_RATE_HZ;
    cfg.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
    cfg.channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT;
    cfg.communication_format = I2S_COMM_FORMAT_STAND_MSB;
    cfg.intr_alloc_flags = ESP_INTR_FLAG_LEVEL1;
    cfg.dma_buf_count = 4;
    cfg.dma_buf_len = DAC_BUF_SAMPLES;
    cfg.use_apll = false;

    i2s_driver_install(I2S_NUM_0, &cfg, 0, nullptr);
    i2s_set_pin(I2S_NUM_0, nullptr);              // required even in built-in DAC mode
    _started = true;
    setLocalOutput(_localOut);                     // GPIO25 (right) + GPIO26 (left), or off

    setFrequency(_freqHz);
    setWaveform(_cachedWaveform);
    setGain(_gain.load(std::memory_order_relaxed));
    setOffset(_offset.load(std::memory_order_relaxed));

    // Pinned to core 1 (Arduino's loop() runs on core 1 too by default, but
    // this task blocks almost entirely inside i2s_write() waiting on DMA, so
    // it yields readily rather than starving loop()/webui).
    xTaskCreatePinnedToCore(genTask, "dacwave_gen", 4096, this, 5, nullptr, 1);

    Serial.printf("[DAC] I2S built-in DAC live on GPIO%d/GPIO%d @ %lu Hz sample rate\n",
                  PIN_DAC1, PIN_DAC2, (unsigned long)DAC_SAMPLE_RATE_HZ);
}

void DacWave::setLocalOutput(bool on) {
    _localOut = on;
    if (!_started) return;                         // begin() applies it
    i2s_set_dac_mode(on ? I2S_DAC_CHANNEL_BOTH_EN : I2S_DAC_CHANNEL_DISABLE);
    Serial.printf("[DAC] GPIO25/26 output %s\n", on ? "on" : "off (FuncGenPCB mode)");
}

void DacWave::setFrequency(float hz) {
    hz = constrain(hz, GEN_FREQ_MIN, genFreqMax());
    _freqHz = hz;

    // Double + 64-bit so MHz settings (FuncGenPCB mode) don't overflow; the
    // increment wraps modulo 2^32 exactly like the phase accumulator does.
    uint32_t inc = (uint32_t)(uint64_t)llround((double)hz * 4294967296.0 / DAC_SAMPLE_RATE_HZ);
    _phaseInc.store(inc, std::memory_order_relaxed);

    Serial.printf("[DAC] freq=%.2f Hz  phaseInc=%lu\n", _freqHz, (unsigned long)inc);
}

void DacWave::setWaveform(Waveform w) {
    _cachedWaveform = w;
    _waveformIdx.store((uint8_t)w, std::memory_order_relaxed);
    Serial.printf("[DAC] waveform=%s\n", waveformName(w));
}

void DacWave::setGain(uint8_t gain) {
    _gain.store(gain, std::memory_order_relaxed);
    Serial.printf("[DAC] gain=%u\n", gain);
}

void DacWave::setOffset(uint8_t offset) {
    _offset.store(offset, std::memory_order_relaxed);
    Serial.printf("[DAC] offset=%u\n", offset);
}

uint8_t DacWave::sampleAt(uint32_t n) const {
    if (!isEnabled()) return 128;
    const uint32_t phase = n * _phaseInc.load(std::memory_order_relaxed); // wraps by design
    const int v = scaleSample(g_tables[(int)getWaveform()][phase >> 24], getGain(),
                              (int)getOffset() - 128);
    return (uint8_t)constrain(v, 0, 255);
}

uint8_t DacWave::shapeAt(double cyclePhase) const {
    if (!isEnabled()) return 128;
    const int idx = (int)(cyclePhase * DAC_TABLE_SIZE) & (DAC_TABLE_SIZE - 1);
    const int v = scaleSample(g_tables[(int)getWaveform()][idx], getGain(), 0);
    return (uint8_t)constrain(v, 0, 255);
}

const uint8_t* DacWave::table(Waveform w) {
    return g_tables[(int)w < WAVE_COUNT ? (int)w : 0];
}

bool DacWave::isClipping() const {
    for (uint8_t code : g_tables[(int)getWaveform()]) {
        const int v = scaleSample(code, getGain(), (int)getOffset() - 128);
        if (v < 0 || v > 255) return true;
    }
    return false;
}

void DacWave::setEnabled(bool on) {
    _enabled.store(on, std::memory_order_relaxed);
}
