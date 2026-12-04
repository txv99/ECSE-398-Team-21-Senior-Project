#include "waveform.h"

namespace {
const char* const NAMES[WAVE_COUNT] = {
    "SINE", "TRIANGLE", "SQUARE",
    "SAWTOOTH", "ECG", "SINC", "AM", "DAMPED", "STAIRS", "FOURIER", "CHIRP"};
const char* const LABELS[WAVE_COUNT] = {
    "Sine", "Triangle", "Square",
    "Sawtooth", "Heartbeat", "Sinc pulse", "AM", "Damped ring", "Staircase",
    "Fourier sq.", "Chirp"};
}

/// @see waveform.h waveformName()
const char* waveformName(Waveform w) {
    return (int)w < WAVE_COUNT ? NAMES[(int)w] : "UNKNOWN";
}

/// @see waveform.h waveformLabel()
const char* waveformLabel(Waveform w) {
    return (int)w < WAVE_COUNT ? LABELS[(int)w] : "?";
}
