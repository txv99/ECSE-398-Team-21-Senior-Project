/**
 * @file touchui.cpp
 * @brief Implementation of the touchscreen UI (see touchui.h).
 *
 * Display pins are set by the TFT_eSPI build_flags in platformio.ini.
 */
#include "touchui.h"
#include "config.h"
#include <TFT_eSPI.h>
#include <Preferences.h>
#include <math.h>

namespace {

TFT_eSPI tft;

// ── Layout (landscape, 480x320) ───────────────────────────────────────────────
constexpr int SCR_W = 480;
constexpr int SCOPE_Y = 22, SCOPE_H = 128;            // 2 DAC codes per pixel
constexpr int DIV_W = 48;                             // 10 time divisions
constexpr int BTN_Y = 155, BTN_H = 38, BTN_W = 116, BTN_PITCH = 121;
constexpr int ROW_Y = 199, ROW_H = 38, ROW_PITCH = 41;
constexpr int VAL_W = 150;                            // value box: tap to type
constexpr int MINUS_X = 156, STEP_W = 44, PLUS_X = SCR_W - STEP_W;
constexpr int SL_X = 206, SL_W = 224;
constexpr int KEY_Y = 76, KEY_W = 120, KEY_H = 61;
constexpr int STRIP_W = 16;                           // scope drawn in strips

// ── Colours (RGB565) ──────────────────────────────────────────────────────────
constexpr uint16_t C_BG = 0x0000, C_SCOPE = 0x0861, C_GRID = 0x2965,
                   C_PANEL = 0x2146, C_TEXT = 0xFFFF, C_MUTED = 0x9CF3,
                   C_TRACE = 0x3FE7, C_ACCENT = 0x3DFF, C_ON = 0x2D6A,
                   C_OFF = 0xB987, C_WARN = 0xFD20;

const char* const PARAM_NAME[]  = {"FREQUENCY", "AMPLITUDE (Vpp)", "DC LEVEL"};
const char* const KEYS[16] = {"7", "8", "9", "",      // "" = unit keys, see keyLabel
                              "4", "5", "6", "",
                              "1", "2", "3", "Clear",
                              ".", "0", "Del", "Cancel"};

bool inRect(int x, int y, int rx, int ry, int rw, int rh) {
    return x >= rx && x < rx + rw && y >= ry && y < ry + rh;
}

const char* keyLabel(int i, bool freq) {
    if (i == 3) return freq ? "Hz" : "V";
    if (i == 7) return freq ? "kHz" : "mV";
    return KEYS[i];
}

void button(int x, int y, int w, int h, const char* label, uint16_t fill, uint16_t fg) {
    tft.fillRoundRect(x, y, w, h, 5, fill);
    tft.setTextDatum(MC_DATUM);
    tft.setTextPadding(0);
    tft.setTextColor(fg, fill);
    tft.drawString(label, x + w / 2, y + h / 2 + 2, 4);
}

// Smallest 1-2-5 time/div that fits at least two cycles in 10 divisions.
double timePerDiv(float hz) {
    const double want = 0.2 / hz;
    const double decade = pow(10.0, floor(log10(want)));
    for (double m : {1.0, 2.0, 5.0})
        if (m * decade >= want * 0.9999) return m * decade;
    return 10.0 * decade;
}

float codeToVolts(int code) { return code * DAC_VREF / 255.0f; }
int   voltsToCode(float v)  { return constrain((int)lroundf(v * 255.0f / DAC_VREF), 0, 255); }

} // namespace

// ── Setup ─────────────────────────────────────────────────────────────────────

void TouchUI::begin(DacWave& dac) {
    _dac = &dac;
    pinMode(PIN_BOOT_BTN, INPUT_PULLUP);

    tft.init();
    tft.setRotation(TFT_ROTATION);
    tft.setSwapBytes(true);          // pushImage() is given native-endian RGB565

    Preferences prefs;
    uint16_t cal[5];
    prefs.begin("touch", true);
    // The rotation is stored too: calibration is only valid for the one it was made in.
    const bool ok = prefs.getUChar("rot", 255) == TFT_ROTATION &&
                    prefs.getBytes("cal", cal, sizeof(cal)) == sizeof(cal);
    prefs.end();

    if (ok) tft.setTouch(cal);
    else    calibrate();
    drawMain();
}

void TouchUI::calibrate() {
    uint16_t cal[5];
    tft.fillScreen(C_BG);
    tft.setTextDatum(MC_DATUM);
    tft.setTextPadding(0);
    tft.setTextColor(C_TEXT, C_BG);
    tft.drawString("Touch calibration", SCR_W / 2, 140, 4);
    tft.drawString("Press the tip of each corner arrow", SCR_W / 2, 175, 2);
    tft.calibrateTouch(cal, TFT_YELLOW, C_BG, 20);

    Preferences prefs;
    prefs.begin("touch", false);
    prefs.putBytes("cal", cal, sizeof(cal));
    prefs.putUChar("rot", TFT_ROTATION);
    prefs.end();
    Serial.println("[UI] touch calibration saved");
}

// ── Drawing ───────────────────────────────────────────────────────────────────

void TouchUI::formatValue(Param p, char* out, size_t n) const {
    const float hz = _dac->getFrequency();
    if (p == P_FREQ) {
        if (hz >= 1000.0f) snprintf(out, n, "%.3f kHz", hz / 1000.0f);
        else               snprintf(out, n, "%.1f Hz", hz);
    } else {
        snprintf(out, n, "%.2f V",
                 codeToVolts(p == P_AMPL ? _dac->getGain() : _dac->getOffset()));
    }
}

float TouchUI::sliderPos(Param p) const {
    if (p == P_FREQ)    // log scale
        return logf(_dac->getFrequency() / GEN_FREQ_MIN) / logf(GEN_FREQ_MAX / GEN_FREQ_MIN);
    return (p == P_AMPL ? _dac->getGain() : _dac->getOffset()) / 255.0f;
}

void TouchUI::drawMain() {
    tft.fillScreen(C_BG);
    drawScope();
    drawButtons();
    for (int p = 0; p < P_COUNT; p++) {
        const int y = ROW_Y + p * ROW_PITCH;
        button(MINUS_X, y, STEP_W, ROW_H, "-", C_PANEL, C_TEXT);
        button(PLUS_X,  y, STEP_W, ROW_H, "+", C_PANEL, C_TEXT);
        drawRow((Param)p);
    }
}

void TouchUI::drawScope() {
    const double tdiv = timePerDiv(_dac->getFrequency());
    const double samplesPerPx = tdiv / DIV_W * DAC_SAMPLE_RATE_HZ;

    // Header line
    char buf[48], t[16];
    if (tdiv >= 0.9995)         snprintf(t, sizeof(t), "%.0f s", tdiv);
    else if (tdiv >= 0.9995e-3) snprintf(t, sizeof(t), "%.0f ms", tdiv * 1e3);
    else                        snprintf(t, sizeof(t), "%.0f us", tdiv * 1e6);
    snprintf(buf, sizeof(buf), "%s/div   1 V/div", t);
    tft.setTextDatum(TL_DATUM);
    tft.setTextPadding(200);
    tft.setTextColor(C_MUTED, C_BG);
    tft.drawString(buf, 4, 3, 2);

    const bool en = _dac->isEnabled();
    const bool clip = en && _dac->isClipping();
    tft.setTextDatum(TR_DATUM);
    tft.setTextColor(clip ? C_WARN : C_MUTED, C_BG);
    tft.drawString(clip ? "CLIPPING" : (en ? "OUTPUT ON" : "OUTPUT OFF"), SCR_W - 4, 3, 2);
    tft.setTextPadding(0);

    // Grid rows for 1, 2 and 3 V (row 0 = code 255, row 127 = code 0)
    int gridRow[3];
    for (int v = 1; v <= 3; v++)
        gridRow[v - 1] = (255 - (int)lroundf(v * 255.0f / DAC_VREF)) / 2;

    // Strips are composed off-screen then pushed whole, so there is no flicker.
    static uint16_t strip[STRIP_W * SCOPE_H];
    const uint16_t trace = en ? C_TRACE : C_MUTED;
    int prev = (255 - _dac->sampleAt(0)) / 2;

    for (int x0 = 0; x0 < SCR_W; x0 += STRIP_W) {
        for (int i = 0; i < STRIP_W; i++) {
            const int x = x0 + i;
            const bool vgrid = (x % DIV_W) == 0;
            for (int r = 0; r < SCOPE_H; r++)
                strip[r * STRIP_W + i] = vgrid ? C_GRID : C_SCOPE;
            for (int r : gridRow) strip[r * STRIP_W + i] = C_GRID;

            const uint32_t n = (uint32_t)(x * samplesPerPx);
            const int row = (255 - _dac->sampleAt(n)) / 2;
            int lo = min(prev, row), hi = max(prev, row);   // join to last column
            if (hi < SCOPE_H - 1) hi++;                     // 2 px thick
            else if (lo > 0 && lo == hi) lo--;
            for (int r = lo; r <= hi; r++) strip[r * STRIP_W + i] = trace;
            prev = row;
        }
        tft.pushImage(x0, SCOPE_Y, STRIP_W, SCOPE_H, strip);
    }
}

void TouchUI::drawButtons() {
    static const char* const NAMES[] = {"Sine", "Triangle", "Square"};
    for (int i = 0; i < 3; i++) {
        const bool sel = (int)_dac->getWaveform() == i;
        button(i * BTN_PITCH, BTN_Y, BTN_W, BTN_H, NAMES[i],
               sel ? C_ACCENT : C_PANEL, sel ? C_BG : C_TEXT);
    }
    const bool on = _dac->isEnabled();
    _shownWave = (int)_dac->getWaveform();
    _shownOn = on;
    button(3 * BTN_PITCH, BTN_Y, BTN_W, BTN_H, on ? "ON" : "OFF", on ? C_ON : C_OFF, C_TEXT);
}

void TouchUI::drawRow(Param p) {
    const int y = ROW_Y + p * ROW_PITCH;
    char buf[20];
    formatValue(p, buf, sizeof(buf));
    tft.setTextDatum(TL_DATUM);
    tft.setTextColor(C_MUTED, C_BG);
    tft.setTextPadding(VAL_W);
    tft.drawString(PARAM_NAME[p], 4, y, 1);
    tft.setTextColor(C_TEXT, C_BG);
    tft.drawString(buf, 4, y + 12, 4);
    tft.setTextPadding(0);

    const int fill = constrain((int)lroundf(sliderPos(p) * SL_W), 0, SL_W);
    tft.fillRect(SL_X, y, fill, ROW_H, C_ACCENT);
    tft.fillRect(SL_X + fill, y, SL_W - fill, ROW_H, C_PANEL);
}

void TouchUI::sync() {
    if (_keypad) return;             // drawMain() catches up when the keypad closes
    if (_shownWave != (int)_dac->getWaveform() || _shownOn != _dac->isEnabled()) drawButtons();
    for (int p = 0; p < P_COUNT; p++) drawRow((Param)p);
    drawScope();
}

void TouchUI::refresh(Param p) {
    drawRow(p);
    drawScope();
}

void TouchUI::drawKeypad() {
    tft.fillScreen(C_BG);
    for (int i = 0; i < 16; i++) {
        const bool unit = (i == 3 || i == 7);
        button((i % 4) * KEY_W + 3, KEY_Y + (i / 4) * KEY_H + 3, KEY_W - 6, KEY_H - 6,
               keyLabel(i, _param == P_FREQ), unit ? C_ACCENT : C_PANEL, unit ? C_BG : C_TEXT);
    }
    drawEntry();
}

void TouchUI::drawEntry(bool rangeError) {
    char hint[48];
    if (_param == P_FREQ)
        snprintf(hint, sizeof(hint), "%s  (%.0f Hz - %.0f kHz)", PARAM_NAME[_param],
                 GEN_FREQ_MIN, GEN_FREQ_MAX / 1000.0f);
    else
        snprintf(hint, sizeof(hint), "%s  (0 - %.1f V)", PARAM_NAME[_param], DAC_VREF);
    tft.setTextDatum(TL_DATUM);
    tft.setTextPadding(SCR_W - 10);
    tft.setTextColor(rangeError ? C_WARN : C_MUTED, C_BG);
    tft.drawString(hint, 8, 6, 2);
    tft.setTextColor(C_TEXT, C_BG);
    tft.drawString(_entry[0] ? _entry : "_", 8, 36, 4);
    tft.setTextPadding(0);
}

// ── Input ─────────────────────────────────────────────────────────────────────

bool TouchUI::step(Param p, int dir, int mult) {
    if (p == P_FREQ) {
        // One step = 1% of the current decade; nudged so that stepping down
        // from exactly 1000 uses the finer step of the decade below.
        const float hz = _dac->getFrequency();
        const float s = powf(10.0f, floorf(log10f(hz * (dir < 0 ? 0.9999f : 1.0001f)))) / 100.0f;
        const float sMin = max(s, 0.1f);
        _dac->setFrequency(roundf(hz / sMin + dir * mult) * sMin);
        return _dac->getFrequency() != hz;
    }
    const int old = p == P_AMPL ? _dac->getGain() : _dac->getOffset();
    const int now = constrain(old + dir * mult, 0, 255);
    if (now == old) return false;
    if (p == P_AMPL) _dac->setGain(now); else _dac->setOffset(now);
    return true;
}

bool TouchUI::setFromSlider(int x) {
    const float f = constrain((float)(x - SL_X) / (SL_W - 1), 0.0f, 1.0f);
    if (_param == P_FREQ) {
        float hz = GEN_FREQ_MIN * powf(GEN_FREQ_MAX / GEN_FREQ_MIN, f);
        const float q = powf(10.0f, floorf(log10f(hz)) - 1.0f);  // 2 significant digits
        hz = constrain(roundf(hz / q) * q, GEN_FREQ_MIN, GEN_FREQ_MAX);
        if (hz == _dac->getFrequency()) return false;
        _dac->setFrequency(hz);
        return true;
    }
    const int code = (int)lroundf(f * 255.0f);
    if (_param == P_AMPL) {
        if (code == _dac->getGain()) return false;
        _dac->setGain(code);
    } else {
        if (code == _dac->getOffset()) return false;
        _dac->setOffset(code);
    }
    return true;
}

bool TouchUI::onPress(int x, int y) {
    for (int i = 0; i < 4; i++) {
        if (!inRect(x, y, i * BTN_PITCH, BTN_Y, BTN_W, BTN_H)) continue;
        if (i == 3) _dac->setEnabled(!_dac->isEnabled());
        else        _dac->setWaveform((Waveform)i);
        drawButtons();
        drawScope();
        return true;
    }
    for (int p = 0; p < P_COUNT; p++) {
        if (!inRect(x, y, 0, ROW_Y + p * ROW_PITCH, SCR_W, ROW_H)) continue;
        _param = (Param)p;
        if (x < VAL_W) {
            _entry[0] = '\0';
            _keypad = true;
            drawKeypad();
            return false;
        }
        bool changed = false;
        if (inRect(x, 0, MINUS_X, 0, STEP_W, 1) || x >= PLUS_X) {
            _grab = Grab::STEP;
            _stepDir = x >= PLUS_X ? 1 : -1;
            _repeats = 0;
            _nextRepeat = millis() + 400;
            changed = step(_param, _stepDir, 1);
        } else if (inRect(x, 0, SL_X, 0, SL_W, 1)) {
            _grab = Grab::SLIDER;
            _lastX = x;
            changed = setFromSlider(x);
        }
        if (changed) refresh(_param);
        return changed;
    }
    return false;
}

bool TouchUI::onHold(int x) {
    bool changed = false;
    if (_grab == Grab::SLIDER && abs(x - _lastX) >= 2) {   // ignore resistive jitter
        _lastX = x;
        changed = setFromSlider(x);
    } else if (_grab == Grab::STEP && (int32_t)(millis() - _nextRepeat) >= 0) {
        _nextRepeat = millis() + 80;
        changed = step(_param, _stepDir, ++_repeats > 15 ? 5 : 1);  // speeds up when held
    }
    if (changed) refresh(_param);
    return changed;
}

bool TouchUI::keypadPress(int x, int y) {
    if (y < KEY_Y) return false;
    const int i = constrain(x / KEY_W, 0, 3) + 4 * constrain((y - KEY_Y) / KEY_H, 0, 3);
    const size_t len = strlen(_entry);

    if (i == 15) {                                  // Cancel
        _keypad = false;
        drawMain();
        return false;
    }
    if (i == 3 || i == 7) {                         // unit key = accept
        if (!len || !strcmp(_entry, ".")) return false;
        float v = atof(_entry);
        if (i == 7) v = _param == P_FREQ ? v * 1000.0f : v / 1000.0f;
        const float lo = _param == P_FREQ ? GEN_FREQ_MIN : 0.0f;
        const float hi = _param == P_FREQ ? GEN_FREQ_MAX : DAC_VREF;
        if (v < lo || v > hi) {
            drawEntry(true);
            return false;
        }
        if (_param == P_FREQ)      _dac->setFrequency(v);
        else if (_param == P_AMPL) _dac->setGain(voltsToCode(v));
        else                       _dac->setOffset(voltsToCode(v));
        _keypad = false;
        drawMain();
        return true;
    }
    if (i == 11) {                                  // Clear
        _entry[0] = '\0';
    } else if (i == 14) {                           // Del
        if (len) _entry[len - 1] = '\0';
    } else if (len + 1 < sizeof(_entry) &&
               !(KEYS[i][0] == '.' && strchr(_entry, '.'))) {
        _entry[len] = KEYS[i][0];
        _entry[len + 1] = '\0';
    }
    drawEntry();
    return false;
}

bool TouchUI::handle() {
    const uint32_t now = millis();
    if (now - _lastPoll < 15) return false;
    _lastPoll = now;

    // Hold BOOT for 2 s to redo touch calibration.
    if (digitalRead(PIN_BOOT_BTN) == LOW) {
        if (!_bootPressedAt) _bootPressedAt = now | 1;
        else if (now - _bootPressedAt > 2000) {
            _bootPressedAt = 0;
            _keypad = false;
            calibrate();
            drawMain();
            while (digitalRead(PIN_BOOT_BTN) == LOW) delay(10);
            _hits = 0;
            _down = true;                // swallow the last calibration touch
            _grab = Grab::NONE;
        }
    } else {
        _bootPressedAt = 0;
    }

    uint16_t x, y;
    if (!tft.getTouch(&x, &y, TOUCH_PRESSURE)) {
        _hits = 0;
        if (_down && ++_misses >= 2) {   // two misses in a row = finger lifted
            _down = false;
            _grab = Grab::NONE;
        }
        return false;
    }
    _misses = 0;
    if (_down) return _keypad ? false : onHold(x);
    if (++_hits < 2) return false;       // need two good reads before acting
    _down = true;
    return _keypad ? keypadPress(x, y) : onPress(x, y);
}
