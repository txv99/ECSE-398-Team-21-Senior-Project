/**
 * @file webui.cpp
 * @brief Implementation of the Wi-Fi status dashboard (see webui.h for the
 *        public API).
 *
 * The entire web page (HTML/CSS/JS) is stored as one PROGMEM string and
 * served verbatim from flash -- there is no SPIFFS/LittleFS filesystem
 * involved, which keeps deployment to "flash the firmware" with no separate
 * file-upload step.
 */
#include "webui.h"
#include "config.h"
#include <WiFi.h>
#include <WebServer.h>

static WebServer server(80);
static GenState  gState;   ///< Process-wide mirror of the last state passed to WebUI::update().

// Pending command from the last unconsumed POST /set request. Single
// producer (handleSet(), on the same task as loop() via server.handleClient())
// and single consumer (WebUI::pollCommand(), called from main.cpp's loop()),
// so no locking is needed -- this mirrors the gState pattern above.
static GenCommand gPendingCmd;
static bool       gHasPendingCmd = false;

// ── HTML page (stored in flash) ──────────────────────────────────────────────
// PROGMEM keeps this out of RAM (it's only ever read via send_P, never
// modified), which matters because the whole page/script is embedded as one
// string literal here rather than loaded from a filesystem.
static const char PAGE_HTML[] PROGMEM = R"rawhtml(
<!DOCTYPE html>
<html>
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0">
<title>Function Generator</title>
<style>
  body { background:#111; color:#0f0; font-family:monospace; margin:20px; max-width:520px; }
  h2   { color:#0ff; }
  #info { font-size:1.2em; margin:12px 0; }
  #mode { font-size:0.7em; padding:2px 8px; border-radius:999px; border:1px solid #0f0; margin-left:8px; }
  #mode.remote { color:#111; background:#0f0; }
  canvas { border:1px solid #0f0; display:block; margin:10px 0; width:100%; height:120px; }
  .row { display:flex; justify-content:space-between; margin:4px 0; font-size:0.9em; }
  .btnrow { display:flex; gap:8px; margin:10px 0; }
  button { flex:1; background:#222; color:#0f0; border:1px solid #0f0; border-radius:6px; padding:8px; font-family:monospace; cursor:pointer; }
  button.active { background:#0f0; color:#111; font-weight:bold; }
  .ctrl { margin:14px 0; }
  input[type=range] { width:100%; accent-color:#0f0; }
  input[type=number] { width:100px; background:#111; color:#0f0; border:1px solid #0f0; font-family:monospace; padding:4px; }
</style>
</head>
<body>
<h2>ESP32 Function Generator <span id="mode">LOCAL</span></h2>
<div id="info">Loading...</div>
<canvas id="wave" width="480" height="120"></canvas>

<div class="btnrow" id="waveBtns">
  <button onclick="setWave('SINE')">Sine</button>
  <button onclick="setWave('TRIANGLE')">Triangle</button>
  <button onclick="setWave('SQUARE')">Square</button>
</div>

<div class="ctrl">
  <div class="row"><span>Frequency (Hz)</span>
    <input type="number" id="freqNum" min="1" max="20000" step="1" onchange="setFreq(this.value)"></div>
  <input type="range" id="freqSlider" min="1" max="20000" step="1"
         oninput="freqSliderMoved(this.value)" onchange="setFreq(this.value)">
</div>

<div class="ctrl">
  <div class="row"><span>Gain</span><span id="gainVal">128</span></div>
  <input type="range" id="gainSlider" min="0" max="255" step="1"
         oninput="gainSliderMoved(this.value)" onchange="setGain(this.value)">
</div>

<div class="ctrl">
  <div class="row"><span>Offset</span><span id="offsetVal">128</span></div>
  <input type="range" id="offsetSlider" min="0" max="255" step="1"
         oninput="offsetSliderMoved(this.value)" onchange="setOffset(this.value)">
</div>

<div class="btnrow">
  <button id="enableBtn" onclick="toggleEnabled()">ON / OFF</button>
</div>

<script>
// Client-side only: draws an illustrative waveform shape based on the
// reported type. This is NOT a real-time trace of the analog output --
// there is no data acquisition/feedback path from the circuit into the
// ESP32, so this is purely a schematic preview for the viewer's benefit.
const canvas = document.getElementById('wave');
const ctx    = canvas.getContext('2d');
const info   = document.getElementById('info');
const modeEl = document.getElementById('mode');

// Tracks which sliders the user is actively dragging, so the 200ms /state
// poll doesn't yank the handle out from under their pointer mid-drag.
const dragging = new Set();
['freqSlider','gainSlider','offsetSlider'].forEach(id => {
  const el = document.getElementById(id);
  el.addEventListener('pointerdown', () => dragging.add(id));
  el.addEventListener('pointerup',   () => dragging.delete(id));
});

let lastEnabled = true;

function drawWave(type) {
  const W = canvas.width, H = canvas.height, MID = H / 2;
  ctx.clearRect(0, 0, W, H);
  ctx.strokeStyle = '#0f0';
  ctx.lineWidth   = 2;
  ctx.beginPath();
  const cycles = 3;
  for (let x = 0; x < W; x++) {
    const t = (x / W) * cycles * 2 * Math.PI;
    let y;
    if (type === 'SINE')     y = MID - Math.sin(t) * (MID - 8);
    else if (type === 'TRIANGLE') y = MID - (2/Math.PI)*Math.asin(Math.sin(t)) * (MID - 8);
    else {  // SQUARE
      y = Math.sin(t) >= 0 ? 8 : H - 8;
    }
    x === 0 ? ctx.moveTo(x, y) : ctx.lineTo(x, y);
  }
  ctx.stroke();
}

// Fire-and-forget POST to /set. Errors are swallowed -- the next /state
// poll will simply show whatever the device actually did (or didn't) apply.
function sendSet(params) {
  fetch('/set?' + new URLSearchParams(params), { method: 'POST' }).catch(() => {});
}

function setWave(type) {
  document.querySelectorAll('#waveBtns button').forEach(b => {
    b.classList.toggle('active', b.textContent.toUpperCase() === type);
  });
  sendSet({ wave: type });
}

// Throttles a rapidly-firing slider (drag) to one /set call per ~150ms,
// always sending the latest value (trailing edge) so a fast drag doesn't
// flood the SPI bus with intermediate wiper/frequency writes.
function throttle(fn, ms) {
  let timer = null, pendingArg = null;
  return (arg) => {
    pendingArg = arg;
    if (timer) return;
    timer = setTimeout(() => { fn(pendingArg); timer = null; }, ms);
  };
}

const setFreqThrottled   = throttle(v => sendSet({ freq: v }), 150);
const setGainThrottled   = throttle(v => sendSet({ gain: v }), 150);
const setOffsetThrottled = throttle(v => sendSet({ offset: v }), 150);

function freqSliderMoved(v) {
  document.getElementById('freqNum').value = v;
  setFreqThrottled(v);
}
function setFreq(v) {
  document.getElementById('freqSlider').value = v;
  document.getElementById('freqNum').value = v;
  sendSet({ freq: v });
}
function gainSliderMoved(v) {
  document.getElementById('gainVal').textContent = v;
  setGainThrottled(v);
}
function setGain(v) { sendSet({ gain: v }); }
function offsetSliderMoved(v) {
  document.getElementById('offsetVal').textContent = v;
  setOffsetThrottled(v);
}
function setOffset(v) { sendSet({ offset: v }); }

function toggleEnabled() {
  lastEnabled = !lastEnabled;
  sendSet({ enabled: lastEnabled ? '1' : '0' });
}

// Polls the device every 200ms rather than using a push mechanism
// (WebSocket/SSE) -- simplest approach given the existing single-page,
// no-filesystem architecture; a command sent via /set takes effect well
// within one poll interval.
async function poll() {
  try {
    const r = await fetch('/state');
    const s = await r.json();
    const fStr = s.freq >= 1000 ? (s.freq/1000).toFixed(3)+' kHz' : s.freq.toFixed(1)+' Hz';
    info.textContent =
      (s.enabled ? 'ON' : 'OFF') +
      '  |  ' + s.wave +
      '  |  ' + fStr +
      '  |  Gain ' + s.gain +
      '  |  Offset ' + s.offset;
    drawWave(s.wave);
    lastEnabled = s.enabled;

    modeEl.textContent = s.remote ? 'REMOTE' : 'LOCAL';
    modeEl.classList.toggle('remote', s.remote);

    document.querySelectorAll('#waveBtns button').forEach(b => {
      b.classList.toggle('active', b.textContent.toUpperCase() === s.wave);
    });
    if (!dragging.has('freqSlider')) {
      document.getElementById('freqSlider').value = s.freq;
      document.getElementById('freqNum').value = Math.round(s.freq);
    }
    if (!dragging.has('gainSlider')) {
      document.getElementById('gainSlider').value = s.gain;
      document.getElementById('gainVal').textContent = s.gain;
    }
    if (!dragging.has('offsetSlider')) {
      document.getElementById('offsetSlider').value = s.offset;
      document.getElementById('offsetVal').textContent = s.offset;
    }
  } catch(e) {}
  setTimeout(poll, 200);
}
poll();
</script>
</body>
</html>
)rawhtml";

// ── Handler helpers ──────────────────────────────────────────────────────────

/// Serves the static dashboard page (GET /).
static void handleRoot() {
    server.send_P(200, "text/html", PAGE_HTML);
}

/// Serves the current generator state as JSON (GET /state), polled by the
/// dashboard's JS every 200ms.
static void handleState() {
    char buf[160];
    snprintf(buf, sizeof(buf),
        "{\"freq\":%.2f,\"wave\":\"%s\",\"gain\":%u,\"offset\":%u,\"enabled\":%s,\"remote\":%s}",
        gState.freqHz,
        waveformName(gState.waveform),
        gState.gain,
        gState.offset,
        gState.enabled ? "true" : "false",
        gState.remote  ? "true" : "false");
    server.send(200, "application/json", buf);
}

/// Reverse of waveformName(): parses a dashboard-supplied waveform string.
/// @return true if `s` matched a known waveform (out-param `w` written); false otherwise.
static bool parseWaveformArg(const String& s, Waveform& w) {
    if (s == "SINE")     { w = Waveform::SINE;     return true; }
    if (s == "TRIANGLE") { w = Waveform::TRIANGLE;  return true; }
    if (s == "SQUARE")   { w = Waveform::SQUARE;    return true; }
    return false;
}

/// Accepts a new control command from the dashboard (POST/GET /set), e.g.
/// `/set?freq=440&wave=SINE&gain=200&offset=128&enabled=1`. Any subset of
/// the five parameters may be present; recognized ones are staged into
/// gPendingCmd for main.cpp to pick up via WebUI::pollCommand() on its next
/// loop() iteration -- this handler never touches the DDS/pots directly.
static void handleSet() {
    GenCommand cmd;
    bool anyValid   = false;
    bool anyInvalid = false;

    if (server.hasArg("freq")) {
        float hz = server.arg("freq").toFloat();
        if (hz > 0.0f) {
            cmd.hasFreq = true;
            cmd.freq    = constrain(hz, DDS_FREQ_MIN, DDS_FREQ_MAX);
            anyValid    = true;
        } else {
            anyInvalid = true;
        }
    }
    if (server.hasArg("wave")) {
        Waveform w;
        if (parseWaveformArg(server.arg("wave"), w)) {
            cmd.hasWave = true;
            cmd.wave    = w;
            anyValid    = true;
        } else {
            anyInvalid = true;
        }
    }
    if (server.hasArg("gain")) {
        cmd.hasGain = true;
        cmd.gain    = (uint8_t)constrain(server.arg("gain").toInt(), 0, 255);
        anyValid    = true;
    }
    if (server.hasArg("offset")) {
        cmd.hasOffset = true;
        cmd.offset    = (uint8_t)constrain(server.arg("offset").toInt(), 0, 255);
        anyValid      = true;
    }
    if (server.hasArg("enabled")) {
        String v = server.arg("enabled");
        cmd.hasEnabled = true;
        cmd.enabled    = (v == "1" || v == "true");
        anyValid       = true;
    }

    if (!anyValid) {
        server.send(400, "application/json", "{\"ok\":false,\"error\":\"no recognized parameters\"}");
        return;
    }

    // Overwrite any not-yet-consumed previous command rather than queueing --
    // only the latest requested state matters (same "only apply what's
    // current" philosophy as main.cpp's diff-against-hardware writes).
    gPendingCmd    = cmd;
    gHasPendingCmd = true;

    server.send(200, "application/json",
        anyInvalid ? "{\"ok\":true,\"warning\":\"some parameters ignored\"}"
                   : "{\"ok\":true}");
}

// ── Public API ───────────────────────────────────────────────────────────────

void WebUI::begin(const GenState& initialState) {
    // Note: state is tracked in the file-scope `gState` (read by the free
    // handler functions below), not in the `_state` member declared in
    // webui.h -- `_state` is currently unused/write-only dead storage.
    gState = initialState;

    // softAP (rather than joining an existing network) so the dashboard is
    // reachable anywhere with no router/credentials setup beyond connecting
    // to this device's own AP.
    WiFi.softAP(WIFI_AP_SSID, WIFI_AP_PASS);
    Serial.printf("[WIFI] AP up  SSID=%s  IP=%s\n",
                  WIFI_AP_SSID, WiFi.softAPIP().toString().c_str());

    server.on("/",      handleRoot);
    server.on("/state", handleState);
    // Accept both methods: POST is the semantically-correct verb for a
    // state-changing request (and what the dashboard's JS uses), GET is
    // additionally registered so the endpoint is trivially testable from a
    // browser address bar or a plain `curl` during bring-up.
    server.on("/set",   HTTP_POST, handleSet);
    server.on("/set",   HTTP_GET,  handleSet);
    server.begin();
}

void WebUI::update(const GenState& s) {
    // handleState() reads the file-scope gState (not _state) since it's a
    // free function registered as a server callback and has no access to
    // this WebUI instance.
    gState = s;
}

void WebUI::handle() {
    // Non-blocking: processes at most one pending client request per call,
    // so it's safe (and required) to call this every main-loop iteration.
    server.handleClient();
}

bool WebUI::pollCommand(GenCommand& cmd) {
    // handleSet() writes the file-scope gPendingCmd (not a member) for the
    // same reason update()/handleState() use gState -- server callbacks are
    // free functions with no access to this WebUI instance.
    if (!gHasPendingCmd) return false;
    cmd = gPendingCmd;
    gHasPendingCmd = false;
    return true;
}
