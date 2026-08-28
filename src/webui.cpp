#include "webui.h"
#include "config.h"
#include <WiFi.h>
#include <WebServer.h>

static WebServer server(80);
static GenState  gState;

// ── HTML page (stored in flash) ──────────────────────────────────────────────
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

static void handleRoot() {
    server.send_P(200, "text/html", PAGE_HTML);
}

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
    gState = initialState;

    WiFi.softAP(WIFI_AP_SSID, WIFI_AP_PASS);
    Serial.printf("[WIFI] AP up  SSID=%s  IP=%s\n",
                  WIFI_AP_SSID, WiFi.softAPIP().toString().c_str());

    server.on("/",      handleRoot);
    server.on("/state", handleState);
    server.begin();
}

void WebUI::update(const GenState& s) {
    gState = s;
}

void WebUI::handle() {
    server.handleClient();
}
