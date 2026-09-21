#include "waveform.h"

/// @see waveform.h waveformName()
const char* waveformName(Waveform w) {
    switch (w) {
        case Waveform::SINE:     return "SINE";
        case Waveform::TRIANGLE: return "TRIANGLE";
        case Waveform::SQUARE:   return "SQUARE";
    }
    return "UNKNOWN";
}
