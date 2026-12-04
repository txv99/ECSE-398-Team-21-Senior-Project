/**
 * @file appmode.cpp
 * @brief Implementation of the runtime mode/theme settings (see appmode.h).
 */
#include "appmode.h"
#include "config.h"
#include "dacwave.h"
#include "funcgenlink.h"
#include <Preferences.h>

namespace {
bool gPcbMode = FUNCGEN_PCB_MODE;
bool gLight = false;

void saveBool(const char* key, bool value) {
    Preferences prefs;
    prefs.begin("ui", false);
    prefs.putBool(key, value);
    prefs.end();
}
} // namespace

void appLoadSettings() {
    Preferences prefs;
    prefs.begin("ui", true);
    gPcbMode = prefs.getBool("pcb", FUNCGEN_PCB_MODE);
    gLight = prefs.getBool("light", false);
    prefs.end();
    Serial.printf("[MODE] %s, %s theme\n", gPcbMode ? "FuncGenPCB mode" : "local + mirror mode",
                  gLight ? "light" : "dark");
}

bool pcbMode() { return gPcbMode; }

float genFreqMax() { return gPcbMode ? GEN_FREQ_MAX_PCB : GEN_FREQ_MAX_LOCAL; }

void applyPcbMode(DacWave& dac, FuncGenLink& link, bool pcb) {
    if (pcb != gPcbMode) saveBool("pcb", pcb);
    gPcbMode = pcb;
    dac.setLocalOutput(!pcb);
    dac.setFrequency(dac.getFrequency());            // clamp to the new range
    if (pcb && dac.getWaveform() == Waveform::SQUARE) dac.setWaveform(Waveform::SINE);
    if (!pcb) link.setRelay(false);                  // no relay control in local mode
    Serial.printf("[MODE] %s\n", pcb ? "FuncGenPCB mode" : "local + mirror mode");
}

bool lightTheme() { return gLight; }

void setLightTheme(bool light) {
    if (light != gLight) saveBool("light", light);
    gLight = light;
}
