/*
  link.h -- UART2 line link to a second ESP32 (the remote controller).

  Pins:   TX = GPIO17 (DevKit "TX2", J5 pin 7)  -> other board's RX
          RX = GPIO16 (DevKit "RX2", J5 pin 6)  <- other board's TX
          GND shared. 3.3 V logic on both ends.
  Format: 115200 baud, 8N1, ASCII lines ending in '\n' ('\r' is ignored).

  Serial (UART0, USB) stays the debug console. Nothing in this module writes
  link traffic to it.
*/
#pragma once
#include <Arduino.h>

constexpr int LINK_RX_PIN = 16;
constexpr int LINK_TX_PIN = 17;
constexpr uint32_t LINK_BAUD = 115200;
constexpr size_t LINK_MAX_LINE = 128;  // Longest accepted line, not counting '\n'.

// Starts UART2 on GPIO16/17 at 115200 8N1. Call once from setup().
void link_begin();

// Sends msg followed by '\n'. Returns immediately unless the 256-byte
// TX FIFO/buffer is full.
void link_send(const char *msg);

// Non-blocking. Reads whatever bytes have arrived and returns true once a
// complete line has been received, copying it (without '\n' or '\r',
// NUL-terminated, truncated to len - 1) into buf. Lines longer than
// LINK_MAX_LINE are dropped whole.
bool link_poll(char *buf, size_t len);
