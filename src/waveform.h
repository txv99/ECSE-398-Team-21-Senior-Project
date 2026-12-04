/**
 * @file waveform.h
 * @brief The Waveform enum shared by every module that needs to name or
 *        select a generator shape (signal source, input handling, display,
 *        web UI).
 *
 * Pulled out on its own (rather than living inside the signal-source driver
 * header) because modules like Inputs/Display/WebUI need the type without
 * needing to know or care which hardware actually produces the signal.
 */
#pragma once
#include <Arduino.h>

/// The waveform shapes the generator can produce.
enum class Waveform : uint8_t { SINE = 0, TRIANGLE = 1, SQUARE = 2 };

/**
 * @brief Human-readable name for a waveform, used for logging and UI display.
 * @param w Waveform to name.
 * @return Static string ("SINE", "TRIANGLE", "SQUARE", or "UNKNOWN").
 */
const char* waveformName(Waveform w);
