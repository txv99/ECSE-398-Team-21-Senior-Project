/*
  FuncGenBringup -- 30-pin ESP32 DevKit V1, FuncGenPCB
  Board type: ESP32 Dev Module. Serial Monitor: 115200 baud.
  With power off, confirm GPIO assignments against J4/J5 before uploading.
  During USB upload open J17 (onboard +5 V to ESP32 VIN).
  Bench +12 V goes to the system side of open J3; disconnect J6.
  Start with J18 and J19 open and BNC unloaded. Probe TP13 for the DDS.
  Close J18 with power off to feed the pot. Probe TP15 for attenuation.
  TP19 is DAC A. J19 can stay open for all tests in this sketch.
*/
#include <Arduino.h>
#include <SPI.h>

constexpr int SCK_PIN = 18, MOSI_PIN = 23;
constexpr int DDS_SELECT = 27, POT_SELECT = 25, DAC_SELECT = 26;
constexpr int RELAY_PIN = 33;
constexpr uint32_t MASTER_CLOCK_HZ = 25000000;
const SPISettings fallingEdge(500000, MSBFIRST, SPI_MODE2);
const SPISettings risingEdge(500000, MSBFIRST, SPI_MODE0);

void writeDdsWord(uint16_t word) {
  SPI.beginTransaction(fallingEdge);
  digitalWrite(DDS_SELECT, LOW);
  SPI.transfer16(word);
  digitalWrite(DDS_SELECT, HIGH);
  SPI.endTransaction();
}

void setWave(uint32_t hz, bool triangle) {
  uint32_t tuning = ((uint64_t(hz) << 28) + MASTER_CLOCK_HZ / 2) / MASTER_CLOCK_HZ;
  writeDdsWord(0x2100);  // Reset phase accumulator and enable 28-bit frequency writes.
  writeDdsWord(0x4000 | (tuning & 0x3FFF));
  writeDdsWord(0x4000 | ((tuning >> 14) & 0x3FFF));
  writeDdsWord(0xC000);  // Phase register 0 = zero.
  writeDdsWord(triangle ? 0x2002 : 0x2000);
}

void setWiper(uint8_t code) {
  SPI.beginTransaction(risingEdge);
  digitalWrite(POT_SELECT, LOW);
  SPI.transfer(0x11);  // Write pot 0.
  SPI.transfer(code);
  digitalWrite(POT_SELECT, HIGH);
  SPI.endTransaction();
}

void writeDac(uint8_t reg, uint16_t value) {
  SPI.beginTransaction(fallingEdge);
  digitalWrite(DAC_SELECT, LOW);
  SPI.transfer(reg);
  SPI.transfer16(value);
  digitalWrite(DAC_SELECT, HIGH);
  SPI.endTransaction();
}

void showMenu() {
  Serial.println("1: 1 kHz sine | 2: 2 kHz sine | t: 1 kHz triangle");
  Serial.println("l/m/h: wiper 25/50/75 percent | z/d: DAC A 0/1.25 V | ?: help");
}

void setup() {
  Serial.begin(115200);
  for (int pin : {DDS_SELECT, POT_SELECT, DAC_SELECT}) {
    pinMode(pin, OUTPUT);
    digitalWrite(pin, HIGH);
  }
  pinMode(RELAY_PIN, OUTPUT);
  digitalWrite(RELAY_PIN, LOW);
  SPI.begin(SCK_PIN, -1, MOSI_PIN, -1);
  delay(100);
  writeDac(0x03, 0);  // Enable reference and DAC channels.
  writeDac(0x02, 0);  // Immediate register updates.
  writeDac(0x04, 0);  // Reference divider off; both output buffers at unity gain.
  writeDac(0x08, 0);  // DAC A = zero scale.
  setWiper(128);
  setWave(1000, false);
  showMenu();
}

void loop() {
  if (!Serial.available()) return;
  char command = Serial.read();
  switch (command) {
    case '1': setWave(1000, false); break;
    case '2': setWave(2000, false); break;
    case 't': setWave(1000, true); break;
    case 'l': setWiper(64); break;
    case 'm': setWiper(128); break;
    case 'h': setWiper(192); break;
    case 'z': writeDac(0x08, 0); break;
    case 'd': writeDac(0x08, 0x8000); break;
    case '\r':
    case '\n': return;
    default: showMenu(); return;
  }
  Serial.printf("Sent command %c\n", command);
}
