/**
 * @file touchui.cpp
 * @brief Implementation of the touchscreen UI (see touchui.h).
 *
 * Display pins are set by the TFT_eSPI build_flags in platformio.ini.
 */
#include "touchui.h"
#include "config.h"
#include "appmode.h"
#include <TFT_eSPI.h>
#include <Preferences.h>
#include <math.h>

namespace {

TFT_eSPI tft;

// ── Layout (landscape, 480x320) ───────────────────────────────────────────────
constexpr int SCR_W = 480;
constexpr int SCOPE_Y = 22, SCOPE_H = 128;            // 2 DAC codes per pixel
constexpr int DIV_W = 48;                             // 10 time divisions
constexpr int BTN_Y = 155, BTN_H = 38, BTN_W = 92, BTN_PITCH = 97;   // 5 buttons
constexpr int BTN_ARB = 3, BTN_POWER = 4;
constexpr int ROW_Y = 199, ROW_H = 38, ROW_PITCH = 41;
constexpr int VAL_W = 150;                            // value box: tap to type
constexpr int MINUS_X = 156, STEP_W = 44, PLUS_X = SCR_W - STEP_W;
constexpr int SL_X = 206, SL_W = 224;
constexpr int KEY_Y = 76, KEY_W = 120, KEY_H = 61;
constexpr int STRIP_W = 16;                           // scope drawn in strips

// Header "Settings" button. Its touch area reaches 10 px into the scope (which
// isn't touch-sensitive) so it is easy to hit on the resistive panel.
constexpr int HDR_BTN_W = 74, HDR_BTN_H = 20, HDR_HIT_W = 110, HDR_HIT_H = SCOPE_Y + 10;

// Settings screen
constexpr int SET_ROW1_Y = 66, SET_ROW2_Y = 176, SET_BTN_H = 50;
constexpr int SET_BTN_W = 228, SET_X1 = 8, SET_X2 = 244;
constexpr int SET_DONE_Y = 256, SET_DONE_H = 56;

// Arbitrary-shape picker: 4 x 2 tiles with a thumbnail each, Back at the bottom
constexpr int ARB_COLS = 4, ARB_X = 4, ARB_Y = 56, ARB_W = 114, ARB_H = 100;
constexpr int ARB_PX = 119, ARB_PY = 106, ARB_BACK_Y = 270, ARB_BACK_H = 46;

// ── Colours (RGB565), set by applyTheme() ─────────────────────────────────────
struct Palette {
    uint16_t bg, scope, grid, panel, text, muted, trace, accent, on, off, warn;
};
constexpr Palette DARK  = {0x0000, 0x0861, 0x2965, 0x2146, 0xFFFF, 0x9CF3,
                           0x3FE7, 0x3DFF, 0x2D6A, 0xB987, 0xFD20};
constexpr Palette LIGHT = {0xFFFF, 0xF7BE, 0xC618, 0xDEFB, 0x0000, 0x52AA,
                           0x03E0, 0x041F, 0x3666, 0xF9A6, 0xD340};

uint16_t C_BG, C_SCOPE, C_GRID, C_PANEL, C_TEXT, C_MUTED, C_TRACE, C_ACCENT, C_ON, C_OFF, C_WARN;

void applyTheme() {
    const Palette& p = lightTheme() ? LIGHT : DARK;
    C_BG = p.bg;      C_SCOPE = p.scope; C_GRID = p.grid;     C_PANEL = p.panel;
    C_TEXT = p.text;  C_MUTED = p.muted; C_TRACE = p.trace;   C_ACCENT = p.accent;
    C_ON = p.on;      C_OFF = p.off;     C_WARN = p.warn;
}

const char* const PARAM_NAME_LOCAL[] = {"FREQUENCY", "AMPLITUDE (Vpp)", "DC LEVEL"};
const char* const PARAM_NAME_PCB[]   = {"FREQUENCY", "AMPLITUDE (% of DDS)", "OFFSET DAC (TP19)"};
const char* const KEYS[16] = {"7", "8", "9", "",      // "" = unit keys, see keyLabel
                              "4", "5", "6", "",
                              "1", "2", "3", "Clear",
                              ".", "0", "Del", "Cancel"};

bool inRect(int x, int y, int rx, int ry, int rw, int rh) {
    return x >= rx && x < rx + rw && y >= ry && y < ry + rh;
}

// param: 0 = frequency, 1 = amplitude, 2 = DC level (TouchUI::Param order).
const char* keyLabel(int i, int param) {
    if (pcbMode() && param == 1) {           // amplitude is typed in percent
        if (i == 3) return "%";
        if (i == 7) return "";
    }
    if (i == 3) return param == 0 ? "Hz" : "V";
    if (i == 7) return param == 0 ? "kHz" : "mV";
    return KEYS[i];
}

void button(int x, int y, int w, int h, const char* label, uint16_t fill, uint16_t fg,
            int font = 4) {
    tft.fillRoundRect(x, y, w, h, 5, fill);
    tft.setTextDatum(MC_DATUM);
    tft.setTextPadding(0);
    tft.setTextColor(fg, fill);
    tft.drawString(label, x + w / 2, y + h / 2 + (font == 4 ? 2 : 1), font);
}

// Highlighted when selected (used by the shape and settings buttons).
void choice(int x, int y, int w, int h, const char* label, bool selected) {
    button(x, y, w, h, label, selected ? C_ACCENT : C_PANEL, selected ? C_BG : C_TEXT);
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

// FuncGenPCB mode: amplitude = pot code as % of the DDS output (code / 256);
// DC = offset DAC volts, DAC code = setting * 257.
float codeToPct(int code)        { return code * 100.0f / 256.0f; }
int   pctToCode(float pct)       { return constrain((int)lroundf(pct * 256.0f / 100.0f), 0, 255); }
float offsetToPcbVolts(int code) { return code * 257 * PCB_DAC_VREF / 65536.0f; }
int   pcbVoltsToOffset(float v)  {
    return constrain((int)lroundf(v * 65536.0f / PCB_DAC_VREF / 257.0f), 0, 255);
}

} // namespace

// ── Setup ─────────────────────────────────────────────────────────────────────

void TouchUI::begin(DacWave& dac, FuncGenLink& link) {
    _dac = &dac;
    _link = &link;
    applyTheme();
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
    tft.calibrateTouch(cal, C_ACCENT, C_BG, 20);

    Preferences prefs;
    prefs.begin("touch", false);
    prefs.putBytes("cal", cal, sizeof(cal));
    prefs.putUChar("rot", TFT_ROTATION);
    prefs.end();
    Serial.println("[UI] touch calibration saved");
}

// ── Drawing ───────────────────────────────────────────────────────────────────

const char* TouchUI::paramName(Param p) const {
    return (pcbMode() ? PARAM_NAME_PCB : PARAM_NAME_LOCAL)[p];
}

void TouchUI::formatValue(Param p, char* out, size_t n) const {
    const float hz = _dac->getFrequency();
    if (p == P_FREQ) {
        if (hz >= 1e6f)         snprintf(out, n, "%.4f MHz", hz / 1e6f);
        else if (hz >= 1000.0f) snprintf(out, n, "%.3f kHz", hz / 1000.0f);
        else                    snprintf(out, n, "%.1f Hz", hz);
    } else if (pcbMode()) {
        if (p == P_AMPL) snprintf(out, n, "%.1f %%", codeToPct(_dac->getGain()));
        else             snprintf(out, n, "%.3f V", offsetToPcbVolts(_dac->getOffset()));
    } else {
        snprintf(out, n, "%.2f V",
                 codeToVolts(p == P_AMPL ? _dac->getGain() : _dac->getOffset()));
    }
}

float TouchUI::sliderPos(Param p) const {
    if (p == P_FREQ)    // log scale
        return logf(_dac->getFrequency() / GEN_FREQ_MIN) / logf(genFreqMax() / GEN_FREQ_MIN);
    return (p == P_AMPL ? _dac->getGain() : _dac->getOffset()) / 255.0f;
}

void TouchUI::drawMain() {
    _shownPcb = pcbMode();
    tft.fillScreen(C_BG);
    button(0, 0, HDR_BTN_W, HDR_BTN_H, "Settings", C_PANEL, C_TEXT, 2);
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
    const bool pcb = pcbMode();
    const double tdiv = timePerDiv(_dac->getFrequency());
    const double samplesPerPx = tdiv / DIV_W * DAC_SAMPLE_RATE_HZ;

    // Header line (right of the Settings button)
    char buf[48], t[16];
    if (tdiv >= 0.9995)         snprintf(t, sizeof(t), "%.0f s", tdiv);
    else if (tdiv >= 0.9995e-3) snprintf(t, sizeof(t), "%.0f ms", tdiv * 1e3);
    else if (tdiv >= 0.9995e-6) snprintf(t, sizeof(t), "%.0f us", tdiv * 1e6);
    else                        snprintf(t, sizeof(t), "%.0f ns", tdiv * 1e9);   // PCB mode, MHz
    snprintf(buf, sizeof(buf), pcb ? "%s/div  preview" : "%s/div  1 V/div", t);
    tft.setTextDatum(TL_DATUM);
    tft.setTextPadding(160);
    tft.setTextColor(C_MUTED, C_BG);
    tft.drawString(buf, HDR_BTN_W + 6, 3, 2);

    const bool en = _dac->isEnabled();
    const bool clip = !pcb && en && _dac->isClipping();   // PCB: no local clipping
    tft.setTextDatum(TR_DATUM);
    tft.setTextPadding(90);
    tft.setTextColor(clip ? C_WARN : C_MUTED, C_BG);
    tft.drawString(clip ? "CLIPPING" : (en ? "OUTPUT ON" : "OUTPUT OFF"), SCR_W - 4, 3, 2);
    tft.setTextPadding(0);
    drawLink();

    // Grid rows for 1, 2 and 3 V (row 0 = code 255, row 127 = code 0).
    // FuncGenPCB mode has no volt scale here, so it uses quarter-height rows.
    int gridRow[3];
    for (int v = 1; v <= 3; v++)
        gridRow[v - 1] = pcb ? v * SCOPE_H / 4
                             : (255 - (int)lroundf(v * 255.0f / DAC_VREF)) / 2;

    // Strips are composed off-screen then pushed whole, so there is no flicker.
    static uint16_t strip[STRIP_W * SCOPE_H];
    const uint16_t trace = en ? C_TRACE : C_MUTED;
    // Local mode draws exactly what the internal DAC outputs; PCB mode draws the
    // ideal shape, since the AD9833 isn't limited by this board's sample rate.
    const double cyclesPerPx = tdiv * _dac->getFrequency() / DIV_W;
    auto codeAt = [&](int x) -> uint8_t {
        if (pcb) {
            const double c = x * cyclesPerPx;
            return _dac->shapeAt(c - floor(c));
        }
        return _dac->sampleAt((uint32_t)(x * samplesPerPx));
    };
    int prev = (255 - codeAt(0)) / 2;

    for (int x0 = 0; x0 < SCR_W; x0 += STRIP_W) {
        for (int i = 0; i < STRIP_W; i++) {
            const int x = x0 + i;
            const bool vgrid = (x % DIV_W) == 0;
            for (int r = 0; r < SCOPE_H; r++)
                strip[r * STRIP_W + i] = vgrid ? C_GRID : C_SCOPE;
            for (int r : gridRow) strip[r * STRIP_W + i] = C_GRID;

            const int row = (255 - codeAt(x)) / 2;
            int lo = min(prev, row), hi = max(prev, row);   // join to last column
            if (hi < SCOPE_H - 1) hi++;                     // 2 px thick
            else if (lo > 0 && lo == hi) lo--;
            for (int r = lo; r <= hi; r++) strip[r * STRIP_W + i] = trace;
            prev = row;
        }
        tft.pushImage(x0, SCOPE_Y, STRIP_W, SCOPE_H, strip);
    }
}

// Link badge in the header: is the FuncGenPCB answering on the UART?
void TouchUI::drawLink() {
    const bool ok = _link->connected();
    tft.setTextDatum(TC_DATUM);
    tft.setTextPadding(110);
    tft.setTextColor(ok ? C_TRACE : C_WARN, C_BG);
    tft.drawString(ok ? "PCB LINKED" : "PCB NO LINK", 316, 3, 2);
    tft.setTextPadding(0);
}

void TouchUI::showLink() {
    if (!modal()) drawLink();
}

void TouchUI::drawButtons() {
    static const char* const NAMES[] = {"Sine", "Tri", "Square"};
    const Waveform w = _dac->getWaveform();
    for (int i = 0; i < 3; i++) {
        if (pcbMode() && i == 2) {             // no square on the PCB: gain relay instead
            const bool r = _link->relay();
            button(i * BTN_PITCH, BTN_Y, BTN_W, BTN_H, r ? "Relay ON" : "Relay off",
                   r ? C_WARN : C_PANEL, r ? C_BG : C_TEXT, 2);
            continue;
        }
        choice(i * BTN_PITCH, BTN_Y, BTN_W, BTN_H, NAMES[i], (int)w == i);
    }
    // Arb: shows the playing shape's name, or opens the picker
    if (isArb(w))
        button(BTN_ARB * BTN_PITCH, BTN_Y, BTN_W, BTN_H, waveformLabel(w), C_ACCENT, C_BG, 2);
    else
        button(BTN_ARB * BTN_PITCH, BTN_Y, BTN_W, BTN_H, "Arb", C_PANEL, C_TEXT);
    _shownRelay = _link->relay();
    const bool on = _dac->isEnabled();
    _shownWave = (int)w;
    _shownOn = on;
    button(BTN_POWER * BTN_PITCH, BTN_Y, BTN_W, BTN_H, on ? "ON" : "OFF", on ? C_ON : C_OFF, C_TEXT);
}

void TouchUI::drawRow(Param p) {
    const int y = ROW_Y + p * ROW_PITCH;
    char buf[20];
    formatValue(p, buf, sizeof(buf));
    tft.setTextDatum(TL_DATUM);
    tft.setTextColor(C_MUTED, C_BG);
    tft.setTextPadding(VAL_W);
    tft.drawString(paramName(p), 4, y, 1);
    tft.setTextColor(C_TEXT, C_BG);
    tft.drawString(buf, 4, y + 12, 4);
    tft.setTextPadding(0);

    const int fill = constrain((int)lroundf(sliderPos(p) * SL_W), 0, SL_W);
    tft.fillRect(SL_X, y, fill, ROW_H, C_ACCENT);
    tft.fillRect(SL_X + fill, y, SL_W - fill, ROW_H, C_PANEL);
}

void TouchUI::sync() {
    if (modal()) return;                // drawMain() catches up when they close
    if (_shownPcb != pcbMode()) {       // mode changed from the web page: new layout
        drawMain();
        return;
    }
    if (_shownWave != (int)_dac->getWaveform() || _shownOn != _dac->isEnabled() ||
        _shownRelay != _link->relay())
        drawButtons();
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
               keyLabel(i, _param), unit ? C_ACCENT : C_PANEL, unit ? C_BG : C_TEXT);
    }
    drawEntry();
}

void TouchUI::drawEntry(bool rangeError) {
    char hint[48];
    if (_param == P_FREQ)
        snprintf(hint, sizeof(hint), "%s  (%.0f Hz - %.0f kHz)", paramName(_param),
                 GEN_FREQ_MIN, genFreqMax() / 1000.0f);
    else if (pcbMode() && _param == P_AMPL)
        snprintf(hint, sizeof(hint), "%s  (0 - 100 %%)", paramName(_param));
    else
        snprintf(hint, sizeof(hint), "%s  (0 - %.1f V)", paramName(_param),
                 pcbMode() ? PCB_DAC_VREF : DAC_VREF);
    tft.setTextDatum(TL_DATUM);
    tft.setTextPadding(SCR_W - 10);
    tft.setTextColor(rangeError ? C_WARN : C_MUTED, C_BG);
    tft.drawString(hint, 8, 6, 2);
    tft.setTextColor(C_TEXT, C_BG);
    tft.drawString(_entry[0] ? _entry : "_", 8, 36, 4);
    tft.setTextPadding(0);
}

void TouchUI::drawSettings() {
    const bool pcb = pcbMode(), light = lightTheme();
    tft.fillScreen(C_BG);
    tft.setTextDatum(TL_DATUM);
    tft.setTextPadding(0);
    tft.setTextColor(C_TEXT, C_BG);
    tft.drawString("Settings", SET_X1, 10, 4);

    tft.setTextColor(C_MUTED, C_BG);
    tft.drawString("CONTROLS", SET_X1, SET_ROW1_Y - 18, 2);
    choice(SET_X1, SET_ROW1_Y, SET_BTN_W, SET_BTN_H, "FuncGenPCB", pcb);
    choice(SET_X2, SET_ROW1_Y, SET_BTN_W, SET_BTN_H, "Local + mirror", !pcb);
    tft.setTextDatum(TL_DATUM);
    tft.setTextColor(C_MUTED, C_BG);
    tft.drawString(pcb ? "Sets the FuncGenPCB over UART. This board's DAC is off."
                       : "This board's DAC (GPIO25) runs; changes go to the PCB too.",
                   SET_X1, SET_ROW1_Y + SET_BTN_H + 8, 2);

    tft.drawString("THEME", SET_X1, SET_ROW2_Y - 18, 2);
    choice(SET_X1, SET_ROW2_Y, SET_BTN_W, SET_BTN_H, "Dark", !light);
    choice(SET_X2, SET_ROW2_Y, SET_BTN_W, SET_BTN_H, "Light", light);

    button(SET_X1, SET_DONE_Y, SCR_W - 2 * SET_X1, SET_DONE_H, "Done", C_PANEL, C_TEXT);
}

void TouchUI::drawArbPicker() {
    tft.fillScreen(C_BG);
    tft.setTextDatum(TL_DATUM);
    tft.setTextPadding(0);
    tft.setTextColor(C_TEXT, C_BG);
    tft.drawString("Arbitrary waveforms", 8, 6, 4);
    tft.setTextColor(pcbMode() ? C_WARN : C_MUTED, C_BG);
    tft.drawString(pcbMode() ? "Switches to Local + mirror mode: the PCB can't play these"
                             : "Probe GPIO25 (P4 pin 3), GND P4 pin 4. Best at 100 Hz-2 kHz",
                   8, 34, 2);

    const Waveform cur = _dac->getWaveform();
    for (int k = 0; k < ARB_COUNT; k++) {
        const Waveform w = (Waveform)(FIRST_ARB + k);
        const int x = ARB_X + (k % ARB_COLS) * ARB_PX, y = ARB_Y + (k / ARB_COLS) * ARB_PY;
        const bool sel = w == cur;
        const uint16_t fill = sel ? C_ACCENT : C_PANEL, ink = sel ? C_BG : C_TEXT;
        tft.fillRoundRect(x, y, ARB_W, ARB_H, 5, fill);
        tft.setTextDatum(TC_DATUM);
        tft.setTextColor(ink, fill);
        tft.drawString(waveformLabel(w), x + ARB_W / 2, y + 4, 2);

        // Thumbnail: one period of the raw table
        const uint8_t* t = DacWave::table(w);
        const int tx = x + 6, ty = y + 26, tw = ARB_W - 12, th = ARB_H - 34;
        const uint16_t line = sel ? C_BG : C_TRACE;
        int px = tx, py = ty + (255 - t[0]) * (th - 1) / 255;
        for (int i = 1; i < tw; i++) {
            const int ny = ty + (255 - t[i * DAC_TABLE_SIZE / tw]) * (th - 1) / 255;
            tft.drawLine(px, py, tx + i, ny, line);
            px = tx + i;
            py = ny;
        }
    }
    button(ARB_X, ARB_BACK_Y, SCR_W - 2 * ARB_X, ARB_BACK_H, "Back", C_PANEL, C_TEXT);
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
        const float fmax = genFreqMax();
        float hz = GEN_FREQ_MIN * powf(fmax / GEN_FREQ_MIN, f);
        const float q = powf(10.0f, floorf(log10f(hz)) - 1.0f);  // 2 significant digits
        hz = constrain(roundf(hz / q) * q, GEN_FREQ_MIN, fmax);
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
    if (inRect(x, y, 0, 0, HDR_HIT_W, HDR_HIT_H)) {
        _settings = true;
        drawSettings();
        return false;
    }
    for (int i = 0; i < 5; i++) {
        if (!inRect(x, y, i * BTN_PITCH, BTN_Y, BTN_W, BTN_H)) continue;
        if (i == BTN_ARB) {
            _arbPicker = true;
            drawArbPicker();
            return false;
        }
        if (i == BTN_POWER)           _dac->setEnabled(!_dac->isEnabled());
        else if (pcbMode() && i == 2) _link->setRelay(!_link->relay());
        else                          _dac->setWaveform((Waveform)i);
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
        if (!*keyLabel(i, _param)) return false;    // blank key
        if (!len || !strcmp(_entry, ".")) return false;
        const bool pcb = pcbMode();
        float v = atof(_entry);
        if (i == 7) v = _param == P_FREQ ? v * 1000.0f : v / 1000.0f;
        float hi = _param == P_FREQ ? genFreqMax() : DAC_VREF;
        if (pcb && _param == P_AMPL)  hi = 100.0f;
        if (pcb && _param == P_LEVEL) hi = PCB_DAC_VREF;
        const float lo = _param == P_FREQ ? GEN_FREQ_MIN : 0.0f;
        if (v < lo || v > hi) {
            drawEntry(true);
            return false;
        }
        if (_param == P_FREQ)      _dac->setFrequency(v);
        else if (_param == P_AMPL) _dac->setGain(pcb ? pctToCode(v) : voltsToCode(v));
        else                       _dac->setOffset(pcb ? pcbVoltsToOffset(v) : voltsToCode(v));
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

bool TouchUI::arbPress(int x, int y) {
    if (inRect(x, y, 0, ARB_BACK_Y, SCR_W, ARB_BACK_H)) {
        _arbPicker = false;
        drawMain();
        return false;
    }
    for (int k = 0; k < ARB_COUNT; k++) {
        const int tx = ARB_X + (k % ARB_COLS) * ARB_PX, ty = ARB_Y + (k / ARB_COLS) * ARB_PY;
        if (!inRect(x, y, tx, ty, ARB_W, ARB_H)) continue;
        if (pcbMode()) applyPcbMode(*_dac, *_link, false);   // only this board's DAC can play it
        _dac->setWaveform((Waveform)(FIRST_ARB + k));
        _arbPicker = false;
        drawMain();
        return true;
    }
    return false;
}

bool TouchUI::settingsPress(int x, int y) {
    if (inRect(x, y, 0, SET_ROW1_Y, SCR_W, SET_BTN_H)) {          // control mode
        const bool pcb = x < SET_X2;
        if (pcb == pcbMode()) return false;
        applyPcbMode(*_dac, *_link, pcb);
        drawSettings();
        return true;
    }
    if (inRect(x, y, 0, SET_ROW2_Y, SCR_W, SET_BTN_H)) {          // theme
        const bool light = x >= SET_X2;
        if (light == lightTheme()) return false;
        setLightTheme(light);
        applyTheme();
        drawSettings();
        return false;
    }
    if (inRect(x, y, 0, SET_DONE_Y, SCR_W, SET_DONE_H)) {         // done
        _settings = false;
        drawMain();
    }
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
            _settings = false;
            _arbPicker = false;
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
    if (_down) return modal() ? false : onHold(x);
    if (++_hits < 2) return false;       // need two good reads before acting
    _down = true;
    if (_arbPicker) return arbPress(x, y);
    if (_settings) return settingsPress(x, y);
    return _keypad ? keypadPress(x, y) : onPress(x, y);
}
