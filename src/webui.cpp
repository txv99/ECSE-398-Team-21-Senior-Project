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

// ── HTML page (stored in flash) ──────────────────────────────────────────────
// PROGMEM keeps this out of RAM (it's only ever read via send_P, never
// modified), which matters because the whole page/script is embedded as one
// string literal here rather than loaded from a filesystem.
static const char PAGE_HTML[] PROGMEM = R"rawhtml(
<!DOCTYPE html>
<html>
<head>
<meta charset="utf-8">
<title>Function Generator</title>
<style>
  body { background:#111; color:#0f0; font-family:monospace; margin:20px; }
  h2   { color:#0ff; }
  #info { font-size:1.4em; margin:12px 0; }
  canvas { border:1px solid #0f0; display:block; margin:10px 0; }
</style>
</head>
<body>
<h2>ESP32 Function Generator</h2>
<div id="info">Loading...</div>
<canvas id="wave" width="480" height="120"></canvas>
<script>
// Client-side only: draws an illustrative waveform shape based on the
// reported type. This is NOT a real-time trace of the analog output --
// there is no data acquisition/feedback path from the circuit into the
// ESP32, so this is purely a schematic preview for the viewer's benefit.
const canvas = document.getElementById('wave');
const ctx    = canvas.getContext('2d');
const info   = document.getElementById('info');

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

// Polls the device every 200ms rather than using a push mechanism
// (WebSocket/SSE) -- simplest approach for a read-only dashboard; revisit if
// a future version adds low-latency browser-driven control.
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
/// dashboard's JS every 200ms. No POST/control endpoint exists yet -- see
/// webui.h and readme.md for why the dashboard is currently read-only.
static void handleState() {
    char buf[128];
    snprintf(buf, sizeof(buf),
        "{\"freq\":%.2f,\"wave\":\"%s\",\"gain\":%u,\"offset\":%u,\"enabled\":%s}",
        gState.freqHz,
        waveformName(gState.waveform),
        gState.gain,
        gState.offset,
        gState.enabled ? "true" : "false");
    server.send(200, "application/json", buf);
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
