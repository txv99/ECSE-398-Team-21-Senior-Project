/*
  FuncGenControl -- 30-pin ESP32 DevKit V1, FuncGenPCB
  Board type: ESP32 Dev Module. Serial Monitor: 115200 baud, "Newline" line ending.

  Superset of FuncGenBringup. Every single-key command from Bench-Guide.md
  (1, 2, t, l, m, h, z, d, ?) behaves exactly the same, so the guide's test
  procedure can be run with this sketch. It adds typed commands for any
  frequency, wiper code, DAC voltage, a status readout and (later) the relay.

  UART2 link (link.h / link.cpp): a second ESP32 on GPIO17 (TX) / GPIO16 (RX),
  115200 8N1, can send the same commands to set the waveform remotely. See
  LINK-PROTOCOL.md. USB Serial stays the debug console only.

  Same hardware setup rules as the bring-up sketch:
    - Confirm GPIO assignments against J4/J5 with power off before uploading.
    - J17 open while the ESP32 is powered from its own USB.
    - Bench +12 V on the system side of open J3; J6 disconnected.
    - Start with J18 and J19 open and the BNC unloaded.
*/
#include <Arduino.h>
#include <SPI.h>
#include "link.h"

// ---------------- Pin map (ESP32 GPIO numbers, see Bench-Guide.md section 2) ----------------
constexpr int SCK_PIN = 18, MOSI_PIN = 23;
constexpr int DDS_SELECT = 27;  // AD9833 FSYNC via U13
constexpr int POT_SELECT = 25;  // MCP41010 CS via U7
constexpr int DAC_SELECT = 26;  // DAC80502 SYNC
constexpr int RELAY_PIN = 33;   // Gain relay driver, LOW = de-energized

// ---------------- Device constants ----------------
constexpr double MASTER_CLOCK_HZ = 25000000.0;  // Y1
// The AD9833 itself could reach MASTER_CLOCK_HZ / 2 (12.5 MHz), but the analog output stage
// is designed for no more than about 1 MHz, so every command source is limited to that.
constexpr double MAX_OUTPUT_HZ = 1000000.0;
constexpr double DAC_VREF = 2.5;                // DAC80502 internal reference, gain 1, no divider

constexpr uint8_t DAC_REG_SYNC = 0x02;
constexpr uint8_t DAC_REG_CONFIG = 0x03;
constexpr uint8_t DAC_REG_GAIN = 0x04;
constexpr uint8_t DAC_REG_TRIGGER = 0x05;
constexpr uint8_t DAC_REG_DAC_A = 0x08;

const SPISettings fallingEdge(500000, MSBFIRST, SPI_MODE2);  // AD9833 and DAC80502
const SPISettings risingEdge(500000, MSBFIRST, SPI_MODE0);   // MCP41010

// ---------------- Last values sent (the board is write-only, so we track them) ----------------
double currentHz = 1000.0;
bool currentTriangle = false;
uint8_t currentWiper = 128;
uint16_t currentDacCode = 0;
bool relayOn = false;
bool outputOn = true;  // false = AD9833 held in RESET (output parked at mid-scale DC)

// ---------------- Low-level SPI writes ----------------
void beginFrame(const SPISettings &settings, int selectPin) {
  SPI.beginTransaction(settings);
  delayMicroseconds(1);  // Let SCLK settle at the new idle level before the select edge.
  digitalWrite(selectPin, LOW);
}

void endFrame(int selectPin) {
  digitalWrite(selectPin, HIGH);
  SPI.endTransaction();
}

void writeDdsWord(uint16_t word) {
  beginFrame(fallingEdge, DDS_SELECT);
  SPI.transfer16(word);
  endFrame(DDS_SELECT);
}

void writeDac(uint8_t reg, uint16_t value) {
  beginFrame(fallingEdge, DAC_SELECT);
  SPI.transfer(reg);  // Bit 7 = 0 means write; low nibble is the register address.
  SPI.transfer16(value);
  endFrame(DAC_SELECT);
}

// ---------------- Peripheral functions ----------------
// AD9833 control word: B28, sine (0x2000) or triangle (0x2002), plus RESET (0x0100) while the
// output is off. RESET holds the phase accumulator, so VOUT sits at mid-scale DC (no AC).
uint16_t ddsControl(bool triangle) {
  return (triangle ? 0x2002 : 0x2000) | (outputOn ? 0x0000 : 0x0100);
}

void setOutput(bool on) {
  outputOn = on;
  writeDdsWord(ddsControl(currentTriangle));
}

// AD9833: tuning word = round(hz * 2^28 / 25 MHz). Resolution is about 0.093 Hz.
void setWave(double hz, bool triangle) {
  uint32_t tuning = (uint32_t)llround(hz * 268435456.0 / MASTER_CLOCK_HZ);
  writeDdsWord(0x2100);                              // B28 + RESET
  writeDdsWord(0x4000 | (tuning & 0x3FFF));          // FREQ0 low 14 bits
  writeDdsWord(0x4000 | ((tuning >> 14) & 0x3FFF));  // FREQ0 high 14 bits
  writeDdsWord(0xC000);                              // PHASE0 = 0
  writeDdsWord(ddsControl(triangle));                // Release reset (unless output off)
  currentHz = tuning * MASTER_CLOCK_HZ / 268435456.0;  // Frequency actually produced
  currentTriangle = triangle;
}

// MCP41010: command 0x11 = write pot 0. Code 0..255, ratio about code/256 of PA0.
void setWiper(uint8_t code) {
  beginFrame(risingEdge, POT_SELECT);
  SPI.transfer(0x11);
  SPI.transfer(code);
  endFrame(POT_SELECT);
  currentWiper = code;
}

// DAC80502 channel A: Vout = code * 2.5 V / 65536.
void setDacCode(uint16_t code) {
  writeDac(DAC_REG_DAC_A, code);
  currentDacCode = code;
}

void setDacVolts(double volts) {
  double code = round(volts * 65536.0 / DAC_VREF);
  if (code < 0) code = 0;
  if (code > 65535) code = 65535;
  setDacCode((uint16_t)code);
}

void setRelay(bool on) {
  digitalWrite(RELAY_PIN, on ? HIGH : LOW);
  relayOn = on;
}

void initDac() {
  writeDac(DAC_REG_TRIGGER, 0x000A);  // Soft reset (SOFT-RESET = 1010b).
  delay(5);
  writeDac(DAC_REG_CONFIG, 0);  // Internal reference on, both channels powered up.
  writeDac(DAC_REG_SYNC, 0);    // Outputs update immediately (no LDAC).
  writeDac(DAC_REG_GAIN, 0);    // Reference divider off, both buffers at gain 1.
  setDacCode(0);
}

// ---------------- UART2 link to the remote ESP32 ----------------
// Protocol (115200 8N1, one ASCII command per line, see ../LINK-PROTOCOL.md):
//   Remote -> FuncGen: the same typed commands as the USB console (f, sin, tri, p, v, c,
//                      relay, s, hb, and the Bench-Guide keys).
//   FuncGen -> remote: "ST,<hz>,<SIN|TRI>,<wiper>,<dac code>,<dac volts>,<relay 0|1>,<out 0|1>"
//                      after every accepted command or "s",
//                      "ERR <reason>" for a rejected one,
//                      "FG,<millis>,<counter>" once per second while the heartbeat is on.
constexpr uint32_t HEARTBEAT_MS = 1000;
bool heartbeatOn = true;  // Acceptance-test mode; "hb off" stops it.
uint32_t heartbeatCount = 0;
uint32_t lastHeartbeatMs = 0;

enum class Source { Usb, Link };
// Declared here so the Arduino builder doesn't emit its own prototypes above Source.
void reject(Source src, const char *usage);
void handleCommand(String line, Source src);

void sendLink(const char *msg, bool logToUsb = true) {
  link_send(msg);
  if (logToUsb) Serial.printf("TX: %s\n", msg);
}

void sendStatusLine() {
  char msg[96];
  snprintf(msg, sizeof msg, "ST,%.3f,%s,%u,%u,%.4f,%d,%d", currentHz, currentTriangle ? "TRI" : "SIN",
           currentWiper, currentDacCode, currentDacCode * DAC_VREF / 65536.0, relayOn ? 1 : 0,
           outputOn ? 1 : 0);
  sendLink(msg);
}

void serviceHeartbeat() {
  if (!heartbeatOn) return;
  uint32_t now = millis();
  if (now - lastHeartbeatMs < HEARTBEAT_MS) return;
  lastHeartbeatMs = now;
  char msg[40];
  snprintf(msg, sizeof msg, "FG,%lu,%lu", (unsigned long)now, (unsigned long)heartbeatCount++);
  sendLink(msg, false);  // Not echoed to USB: it would flood the console every second.
}

// ---------------- User interface ----------------
void showMenu() {
  Serial.println();
  Serial.println("=== FuncGenControl ===");
  Serial.println("Bench-Guide keys:");
  Serial.println("  1: 1 kHz sine | 2: 2 kHz sine | t: 1 kHz triangle");
  Serial.println("  l/m/h: wiper 64/128/192 (about 25/50/75 %) | z/d: DAC A 0 V / 1.25 V");
  Serial.println("Typed commands:");
  Serial.println("  f <hz>        set frequency, keep shape (0 to 1000000, e.g. f 440.5)");
  Serial.println("  sin | tri     change shape, keep frequency");
  Serial.println("  p <0-255>     set wiper code (amplitude)");
  Serial.println("  v <volts>     set DAC A voltage (0 to 2.4999, e.g. v 0.75)");
  Serial.println("  c <0-65535>   set DAC A raw code");
  Serial.println("  relay on|off  gain relay (keep OFF until the amplifier is characterized)");
  Serial.println("  out on|off    DDS output on, or held in reset (mid-scale DC, no AC)");
  Serial.println("  hb on|off     1 s FG heartbeat on the UART2 link");
  Serial.println("  s             show status");
  Serial.println("  ?             this menu");
  Serial.println("UART2 link (GPIO17 TX, GPIO16 RX, 115200 8N1): the remote ESP32 can send");
  Serial.println("  the same commands. Lines it sends print as 'RX:', replies as 'TX:'.");
}

void showStatus() {
  Serial.printf("DDS   : %.3f Hz %s, output %s\n", currentHz, currentTriangle ? "triangle" : "sine",
                outputOn ? "on" : "OFF (held in reset)");
  Serial.printf("Pot   : code %u (about %.1f %% of TP13 at TP15)\n", currentWiper,
                currentWiper * 100.0 / 256.0);
  Serial.printf("DAC A : code %u = %.4f V at TP19\n", currentDacCode,
                currentDacCode * DAC_VREF / 65536.0);
  Serial.printf("Relay : %s\n", relayOn ? "ENERGIZED (HIGH)" : "off (LOW)");
  Serial.printf("Link  : heartbeat %s\n", heartbeatOn ? "on" : "off");
}

// Parses a number after the command word. Returns false if missing or malformed.
bool parseNumber(const String &arg, double &out) {
  if (arg.length() == 0) return false;
  char *end = nullptr;
  out = strtod(arg.c_str(), &end);
  return end != arg.c_str() && *end == '\0';
}

// Reports a rejected command to whoever sent it.
void reject(Source src, const char *usage) {
  if (src == Source::Usb) {
    Serial.println(usage);
  } else {
    char msg[96];
    snprintf(msg, sizeof msg, "ERR %s", usage);
    sendLink(msg);
  }
}

void handleCommand(String line, Source src) {
  line.trim();
  if (line.length() == 0) return;

  // Split into a lower-case command word and an argument.
  int space = line.indexOf(' ');
  String cmd = (space < 0) ? line : line.substring(0, space);
  String arg = (space < 0) ? String("") : line.substring(space + 1);
  arg.trim();
  // Keep single-letter Bench-Guide keys case-sensitive ("l" vs "L" etc.); lower-case words only.
  if (cmd.length() > 1) cmd.toLowerCase();

  double n;
  if (cmd == "1") setWave(1000, false);
  else if (cmd == "2") setWave(2000, false);
  else if (cmd == "t") setWave(1000, true);
  else if (cmd == "l") setWiper(64);
  else if (cmd == "m") setWiper(128);
  else if (cmd == "h") setWiper(192);
  else if (cmd == "z") setDacCode(0);
  else if (cmd == "d") setDacCode(0x8000);
  else if (cmd == "sin") setWave(currentHz, false);
  else if (cmd == "tri") setWave(currentHz, true);
  else if (cmd == "f") {
    if (!parseNumber(arg, n) || n < 0 || n > MAX_OUTPUT_HZ) {
      reject(src, "Usage: f <hz>, 0 to 1000000");
      return;
    }
    setWave(n, currentTriangle);
  } else if (cmd == "p") {
    if (!parseNumber(arg, n) || n < 0 || n > 255 || n != floor(n)) {
      reject(src, "Usage: p <0-255>");
      return;
    }
    setWiper((uint8_t)n);
  } else if (cmd == "v") {
    if (!parseNumber(arg, n) || n < 0 || n >= DAC_VREF) {
      reject(src, "Usage: v <volts>, 0 to 2.4999");
      return;
    }
    setDacVolts(n);
  } else if (cmd == "c") {
    if (!parseNumber(arg, n) || n < 0 || n > 65535 || n != floor(n)) {
      reject(src, "Usage: c <0-65535>");
      return;
    }
    setDacCode((uint16_t)n);
  } else if (cmd == "relay") {
    arg.toLowerCase();
    if (arg == "on") {
      Serial.println("WARNING: relay energized. Keep signal small; watch TP16/TP18.");
      setRelay(true);
    } else if (arg == "off") {
      setRelay(false);
    } else {
      reject(src, "Usage: relay on | relay off");
      return;
    }
  } else if (cmd == "out") {
    arg.toLowerCase();
    if (arg == "on") setOutput(true);
    else if (arg == "off") setOutput(false);
    else {
      reject(src, "Usage: out on | out off");
      return;
    }
  } else if (cmd == "hb") {
    arg.toLowerCase();
    if (arg == "on") heartbeatOn = true;
    else if (arg == "off") heartbeatOn = false;
    else {
      reject(src, "Usage: hb on | hb off");
      return;
    }
  } else if (cmd == "s") {
    if (src == Source::Usb) showStatus();
    else sendStatusLine();
    return;
  } else {
    if (src == Source::Usb) showMenu();
    else reject(src, "unknown command");
    return;
  }

  if (src == Source::Usb) {
    // Writes are one-way; this confirms transmission only. Verify on the scope/meter.
    Serial.printf("Sent '%s'\n", line.c_str());
    showStatus();
  } else {
    sendStatusLine();  // Acknowledges the command with the new settings.
  }
}

// Lines from the remote are echoed to USB, then run as commands. Lines that look like our
// own reply types are only echoed, so two boards that echo each other cannot loop forever.
void handleLinkLine(const char *line) {
  Serial.printf("RX: %s\n", line);
  if (strncmp(line, "ST,", 3) == 0 || strncmp(line, "FG,", 3) == 0 ||
      strncmp(line, "ERR", 3) == 0 || strncmp(line, "OK", 2) == 0) {
    return;
  }
  handleCommand(String(line), Source::Link);
}

// Non-blocking USB line reader. A line ends at '\n', or after 50 ms with no new bytes, so
// Serial Monitor's "No line ending" setting still works as it did with readStringUntil().
constexpr uint32_t USB_IDLE_MS = 50;
String usbLine;
uint32_t usbLastByteMs = 0;

void serviceUsb() {
  while (Serial.available() > 0) {
    char c = (char)Serial.read();
    usbLastByteMs = millis();
    if (c == '\n') {
      handleCommand(usbLine, Source::Usb);
      usbLine = "";
    } else if (usbLine.length() < 128) {
      usbLine += c;
    }
  }
  if (usbLine.length() > 0 && millis() - usbLastByteMs >= USB_IDLE_MS) {
    handleCommand(usbLine, Source::Usb);
    usbLine = "";
  }
}

void setup() {
  Serial.begin(115200);
  link_begin();

  for (int pin : {DDS_SELECT, POT_SELECT, DAC_SELECT}) {
    pinMode(pin, OUTPUT);
    digitalWrite(pin, HIGH);  // All selects idle high.
  }
  pinMode(RELAY_PIN, OUTPUT);
  setRelay(false);

  SPI.begin(SCK_PIN, -1, MOSI_PIN, -1);
  delay(100);  // Let the peripherals finish power-on reset.

  initDac();
  setWiper(128);
  setWave(1000, false);

  showMenu();
  showStatus();
  sendStatusLine();  // Tells the remote the power-on settings.
  lastHeartbeatMs = millis();
}

void loop() {
  serviceUsb();

  char linkLine[LINK_MAX_LINE + 1];
  if (link_poll(linkLine, sizeof linkLine)) handleLinkLine(linkLine);

  serviceHeartbeat();
}
