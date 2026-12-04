/*
  FuncGenRemote -- runs on the SECOND ESP32 (the controller), not on the FuncGenPCB.
  Board type: ESP32 Dev Module. Serial Monitor: 115200 baud, "Newline" line ending.

  Wiring (cross TX/RX, share GND, 3.3 V on both ends):
      this board GPIO17 (TX2) -> FuncGenPCB GPIO16 (RX2, J5 pin 6)
      this board GPIO16 (RX2) <- FuncGenPCB GPIO17 (TX2, J5 pin 7)
      this board GND          -- FuncGenPCB GND

  What it does:
    - Anything typed in this board's Serial Monitor is forwarded to the FuncGen
      (e.g. "f 5000", "tri", "p 200", "v 1.0", "s", "hb off").
    - Every line from the FuncGen is printed, and ST status lines are parsed into
      fgState so your own code can read the generator's current settings.
    - fg_setFrequency() etc. show how your own code (buttons, a display, a web
      page...) can set the waveform without typing.
  Protocol: see LINK-PROTOCOL.md in the project folder.

  Set DEMO_SWEEP to true to step through a few settings every 3 s on its own.
*/
#include <Arduino.h>

constexpr int LINK_RX_PIN = 16, LINK_TX_PIN = 17;
constexpr uint32_t LINK_BAUD = 115200;
constexpr size_t LINK_MAX_LINE = 128;
constexpr bool DEMO_SWEEP = false;

// ---------------- Link (same API as the FuncGen side) ----------------
void link_send(const char *msg) {
  Serial2.print(msg);
  Serial2.print('\n');
}

bool link_poll(char *buf, size_t len) {
  static char line[LINK_MAX_LINE + 1];
  static size_t length = 0;
  static bool overflow = false;
  while (Serial2.available() > 0) {
    char c = (char)Serial2.read();
    if (c == '\r') continue;
    if (c == '\n') {
      bool complete = !overflow;
      size_t n = length;
      length = 0;
      overflow = false;
      if (!complete || len == 0) continue;
      if (n > len - 1) n = len - 1;
      memcpy(buf, line, n);
      buf[n] = '\0';
      return true;
    }
    if (overflow) continue;
    if (length < LINK_MAX_LINE) line[length++] = c;
    else overflow = true;
  }
  return false;
}

// ---------------- FuncGen control API ----------------
struct FuncGenState {
  bool valid = false;  // True once an ST line has been received.
  double hz = 0;
  bool triangle = false;
  uint8_t wiper = 0;     // Amplitude, 0..255
  uint16_t dacCode = 0;  // Offset DAC code
  double dacVolts = 0;   // Offset DAC voltage at TP19
  bool relay = false;
  bool output = true;    // false = DDS held in reset ("out off")
  uint32_t lastUpdateMs = 0;
};
FuncGenState fgState;
bool parseStatus(const char *line, FuncGenState &st);  // Keeps the Arduino builder's prototype below the struct.
uint32_t lastFgHeartbeatMs = 0;  // millis() of the last FG heartbeat seen.

void fg_command(const char *fmt, double value) {
  char msg[48];
  snprintf(msg, sizeof msg, fmt, value);
  link_send(msg);
}
void fg_setFrequency(double hz) { fg_command("f %.3f", hz); }          // 0 to 12.5 MHz
void fg_setTriangle(bool tri) { link_send(tri ? "tri" : "sin"); }
void fg_setAmplitude(uint8_t code) { fg_command("p %.0f", code); }     // Wiper 0..255
void fg_setOffsetVolts(double v) { fg_command("v %.4f", v); }          // DAC A 0..2.4999 V
void fg_setOutput(bool on) { link_send(on ? "out on" : "out off"); }
void fg_requestStatus() { link_send("s"); }

// "ST,<hz>,<SIN|TRI>,<wiper>,<dac code>,<dac volts>,<relay>,<out>"
bool parseStatus(const char *line, FuncGenState &st) {
  double hz, volts;
  char shape[4];
  unsigned wiper, code;
  int relay, out = 1;
  int fields = sscanf(line, "ST,%lf,%3[A-Z],%u,%u,%lf,%d,%d", &hz, shape, &wiper, &code, &volts,
                      &relay, &out);
  if (fields < 6) return false;  // <out> was added later; older firmware sends 6 fields.
  st.valid = true;
  st.hz = hz;
  st.triangle = strcmp(shape, "TRI") == 0;
  st.wiper = (uint8_t)wiper;
  st.dacCode = (uint16_t)code;
  st.dacVolts = volts;
  st.relay = relay != 0;
  st.output = out != 0;
  st.lastUpdateMs = millis();
  return true;
}

void handleFuncGenLine(const char *line) {
  Serial.printf("FG> %s\n", line);
  if (strncmp(line, "FG,", 3) == 0) {
    lastFgHeartbeatMs = millis();
  } else if (parseStatus(line, fgState)) {
    Serial.printf("    now %.3f Hz %s, amplitude %u, offset %.4f V, relay %s, output %s\n",
                  fgState.hz, fgState.triangle ? "triangle" : "sine", fgState.wiper,
                  fgState.dacVolts, fgState.relay ? "ON" : "off", fgState.output ? "on" : "OFF");
  }
  // "ERR ..." lines are just printed.
}

// ---------------- USB console -> link bridge (non-blocking) ----------------
String usbLine;

void serviceUsb() {
  while (Serial.available() > 0) {
    char c = (char)Serial.read();
    if (c == '\n' || c == '\r') {
      usbLine.trim();
      if (usbLine.length() > 0) {
        Serial.printf("-> %s\n", usbLine.c_str());
        link_send(usbLine.c_str());
      }
      usbLine = "";
    } else if (usbLine.length() < LINK_MAX_LINE) {
      usbLine += c;
    }
  }
}

// ---------------- Optional demo ----------------
void serviceDemo() {
  static uint32_t lastStepMs = 0;
  static int step = 0;
  if (!DEMO_SWEEP || millis() - lastStepMs < 3000) return;
  lastStepMs = millis();
  switch (step++ % 4) {
    case 0: fg_setTriangle(false); fg_setFrequency(1000); fg_setAmplitude(128); break;
    case 1: fg_setFrequency(10000); break;
    case 2: fg_setTriangle(true); fg_setAmplitude(200); break;
    case 3: fg_setOffsetVolts(1.25); break;
  }
}

void setup() {
  Serial.begin(115200);
  Serial2.setRxBufferSize(1024);
  Serial2.begin(LINK_BAUD, SERIAL_8N1, LINK_RX_PIN, LINK_TX_PIN);  // RX first, then TX.
  Serial.println();
  Serial.println("=== FuncGenRemote ===");
  Serial.println("Type FuncGen commands (f <hz>, sin, tri, p <0-255>, v <volts>, s, hb on|off).");
  fg_requestStatus();
}

void loop() {
  serviceUsb();
  char line[LINK_MAX_LINE + 1];
  if (link_poll(line, sizeof line)) handleFuncGenLine(line);
  serviceDemo();
}
