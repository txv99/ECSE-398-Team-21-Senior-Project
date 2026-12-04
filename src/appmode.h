/**
 * @file appmode.h
 * @brief Runtime UI settings: control mode and touchscreen theme.
 *
 * Both are changed on the touchscreen's Settings screen and saved in NVS
 * (Preferences namespace "ui"), so they survive power cycles. The first boot
 * uses FUNCGEN_PCB_MODE from config.h and the dark theme.
 *
 * Control modes:
 *   FuncGenPCB mode: the touchscreen and web page set the FuncGenPCB over the
 *     UART link using its ranges (up to 1 MHz, sine/triangle, relay). This
 *     board's DAC pins (GPIO25/26) are switched off.
 *   Local + mirror mode: this board's own DAC generator runs (1 Hz - 20 kHz,
 *     square too) and every change is also copied to the FuncGenPCB.
 */
#pragma once
#include <Arduino.h>

class DacWave;
class FuncGenLink;

/// Load the saved mode and theme. Call once at the start of setup().
void appLoadSettings();

/// true = FuncGenPCB mode, false = local + mirror mode.
bool pcbMode();

/// Highest frequency allowed in the current mode (Hz).
float genFreqMax();

/**
 * @brief Switch control mode, adapt the current settings to it, and save.
 *
 * Turns this board's DAC pins on or off, clamps the frequency to the new
 * range, replaces SQUARE / arbitrary shapes with SINE in FuncGenPCB mode, and turns the
 * FuncGenPCB relay off when leaving FuncGenPCB mode (the local UI has no
 * relay control).
 */
void applyPcbMode(DacWave& dac, FuncGenLink& link, bool pcb);

/// Touchscreen theme. (The web page keeps its own choice in the browser.)
bool lightTheme();
void setLightTheme(bool light);
