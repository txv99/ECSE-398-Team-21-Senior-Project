/**
 * @file waveform.h
 * @brief The Waveform enum shared by every module that needs to name or
 *        select a generator shape (signal source, input handling, display,
 *        web UI).
 *
 * Pulled out on its own (rather than living inside the signal-source driver
 * header) because modules like Inputs/Display/WebUI need the type without
 * needing to know or care which hardware actually produces the signal.
 *
 * SINE and TRIANGLE can also be made by the FuncGenPCB's AD9833. Everything
 * from FIRST_ARB on is an arbitrary (lookup-table) demo shape that only this
 * board's DAC (GPIO25) can play, in local + mirror mode.
 */
#pragma once
#include <Arduino.h>

/// The waveform shapes the generator can produce.
enum class Waveform : uint8_t {
    SINE = 0, TRIANGLE = 1, SQUARE = 2,
    // Arbitrary demo shapes (built in dacwave.cpp)
    SAWTOOTH, ECG, SINC, AM, DAMPED, STAIRS, FOURIER, CHIRP,
    COUNT
};

constexpr int WAVE_COUNT = (int)Waveform::COUNT;
constexpr int FIRST_ARB  = (int)Waveform::SAWTOOTH;
constexpr int ARB_COUNT  = WAVE_COUNT - FIRST_ARB;

/// true for shapes the FuncGenPCB's AD9833 can produce (sine, triangle).
inline bool pcbCanMake(Waveform w) { return w == Waveform::SINE || w == Waveform::TRIANGLE; }

/// true for the arbitrary lookup-table demo shapes.
inline bool isArb(Waveform w) { return (int)w >= FIRST_ARB && (int)w < WAVE_COUNT; }

/**
 * @brief Machine name for a waveform, used in logs and the web API.
 * @return Static string ("SINE", "TRIANGLE", "SQUARE", "SAWTOOTH", ..., or "UNKNOWN").
 */
const char* waveformName(Waveform w);

/// Short human-readable label for buttons and menus ("Sine", "Heartbeat", ...).
const char* waveformLabel(Waveform w);
