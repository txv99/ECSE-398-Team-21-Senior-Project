#include "link.h"

static char rxLine[LINK_MAX_LINE + 1];
static size_t rxLength = 0;
static bool rxOverflow = false;  // Discard bytes until the next '\n'.

void link_begin() {
  Serial2.setRxBufferSize(1024);  // Headroom while the loop is busy with SPI writes.
  Serial2.begin(LINK_BAUD, SERIAL_8N1, LINK_RX_PIN, LINK_TX_PIN);  // RX first, then TX.
}

void link_send(const char *msg) {
  Serial2.print(msg);
  Serial2.print('\n');
}

bool link_poll(char *buf, size_t len) {
  while (Serial2.available() > 0) {
    char c = (char)Serial2.read();
    if (c == '\r') continue;
    if (c == '\n') {
      bool complete = !rxOverflow;
      size_t n = rxLength;
      rxLength = 0;
      rxOverflow = false;
      if (!complete) continue;  // Over-long line: drop it.
      if (len == 0) return true;
      if (n > len - 1) n = len - 1;
      memcpy(buf, rxLine, n);
      buf[n] = '\0';
      return true;  // Remaining bytes stay queued for the next call.
    }
    if (rxOverflow) continue;
    if (rxLength < LINK_MAX_LINE) {
      rxLine[rxLength++] = c;
    } else {
      rxOverflow = true;
    }
  }
  return false;
}
