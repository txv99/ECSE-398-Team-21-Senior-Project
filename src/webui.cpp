/**
 * @file webui.cpp
 * @brief Implementation of the Wi-Fi control page (see webui.h).
 *
 * The page is one PROGMEM string served from flash, so deployment is just
 * "flash the firmware" with no filesystem upload.
 */
#include "webui.h"
#include "config.h"
#include <WiFi.h>
#include <WebServer.h>
#include <math.h>

static WebServer server(80);
static DacWave*  gDac = nullptr;
static bool      gChanged = false;   ///< set by /set, consumed by WebUI::handle()

static const char PAGE_HTML[] PROGMEM = R"rawhtml(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Function Generator</title>
<style>
  * { box-sizing:border-box; }
  body { background:#0b0f14; color:#f4f7fa; font-family:system-ui,sans-serif;
         max-width:720px; margin:0 auto; padding:16px; }
  h1 { font-size:1.2rem; margin:0; }
  .top, .info, .btns, .row { display:flex; align-items:center; gap:8px; }
  .top, .info { justify-content:space-between; }
  #link { font-size:.85rem; color:#4ade80; } #link.bad { color:#fb923c; }
  .info { color:#9aa7b4; font-size:.85rem; margin:12px 0 4px; min-height:1.2em; }
  #flag.clip { color:#fb923c; font-weight:600; }
  canvas { width:100%; display:block; background:#08100c; border-radius:6px; }
  .btns { margin:12px 0; }
  button { flex:1; padding:12px 4px; border:0; border-radius:6px; background:#222b36;
           color:#f4f7fa; font-size:1rem; cursor:pointer; }
  button.sel { background:#3cbcff; color:#04121c; }
  #power { background:#b93038; } #power.on { background:#2aac53; }
  .row { margin:14px 0; } .row label { width:92px; color:#9aa7b4; }
  .row input[type=range] { flex:1; min-width:60px; accent-color:#3cbcff; }
  .row input[type=number] { width:104px; padding:8px; border-radius:6px; font-size:1rem;
         border:1px solid #3a4654; background:#131a22; color:#f4f7fa; }
  .row span { width:22px; color:#9aa7b4; }
</style>
</head>
<body>
<div class="top"><h1>Function Generator</h1><span id="link">Connecting...</span></div>
<div class="info"><span id="scale"></span><span id="flag"></span></div>
<canvas id="wave" width="960" height="320"></canvas>
<div class="btns">
  <button data-wave="SINE">Sine</button><button data-wave="TRIANGLE">Triangle</button>
  <button data-wave="SQUARE">Square</button><button id="power">-</button>
</div>
<div class="row"><label for="fN">Frequency</label>
  <input type="range" id="fR" min="0" max="1000" aria-label="Frequency slider">
  <input type="number" id="fN" step="any"><span>Hz</span></div>
<div class="row"><label for="aN">Amplitude</label>
  <input type="range" id="aR" min="0" max="255" aria-label="Amplitude slider">
  <input type="number" id="aN" step="0.01" min="0"><span>Vpp</span></div>
<div class="row"><label for="oN">DC level</label>
  <input type="range" id="oR" min="0" max="255" aria-label="DC level slider">
  <input type="number" id="oN" step="0.01" min="0"><span>V</span></div>
<script>
const $ = id => document.getElementById(id);
let s = null;            // last known settings
let pending = null;      // changes not sent yet
let sending = false;
let seq = 0;             // bumped on every local change, so stale polls are ignored

// ---- Same math as DacWave: table lookup, gain, offset, clamp. This is what is
// sent to the DAC, not a measurement of the pin. ----
function tableValue(wave, i) {
  const p = i / 256;
  if (wave === 'SINE') return Math.round(127.5 + 127.5 * Math.sin(2 * Math.PI * p));
  if (wave === 'TRIANGLE') return Math.round(p < 0.5 ? 510 * p : 510 * (1 - p));
  return p < 0.5 ? 255 : 0;
}
function scale(code) { return 128 + Math.trunc((code - 128) * s.gain / 255) + s.offset - 128; }
function sampleAt(n) {
  if (!s.enabled) return 128;
  const inc = Math.round(s.freq * 4294967296 / s.rate);
  const i = Math.floor(((n * inc) % 4294967296) / 16777216);
  return Math.min(255, Math.max(0, scale(tableValue(s.wave, i))));
}
function clipping() {
  for (let i = 0; i < 256; i++) {
    const v = scale(tableValue(s.wave, i));
    if (v < 0 || v > 255) return true;
  }
  return false;
}
function timePerDiv(hz) {      // smallest 1-2-5 step showing at least two cycles
  const want = 0.2 / hz, dec = Math.pow(10, Math.floor(Math.log10(want)));
  for (const m of [1, 2, 5, 10]) if (m * dec >= want * 0.9999) return m * dec;
}
function draw() {
  const c = $('wave'), g = c.getContext('2d'), W = c.width, H = c.height;
  const y = code => H - 4 - code / 255 * (H - 8);
  g.clearRect(0, 0, W, H);
  g.strokeStyle = '#24342c'; g.fillStyle = '#7d8b96'; g.font = '18px system-ui';
  g.lineWidth = 1;
  g.beginPath();
  for (let i = 1; i < 10; i++) { g.moveTo(i * W / 10, 0); g.lineTo(i * W / 10, H); }
  for (let v = 0; v <= s.vref; v++) {
    const yy = y(v * 255 / s.vref);
    g.moveTo(0, yy); g.lineTo(W, yy);
    g.fillText(v + ' V', 4, yy - 4);
  }
  g.stroke();
  const t = timePerDiv(s.freq), perPx = t * 10 / W * s.rate;
  g.strokeStyle = s.enabled ? '#3cff3c' : '#9aa7b4'; g.lineWidth = 3;
  g.beginPath();
  for (let x = 0; x < W; x++) {
    const yy = y(sampleAt(Math.floor(x * perPx + 1e-6)));
    x ? g.lineTo(x, yy) : g.moveTo(x, yy);
  }
  g.stroke();
  const r = v => +v.toPrecision(3);
  $('scale').textContent = (t >= 0.9995 ? r(t) + ' s' : t >= 0.9995e-3 ? r(t * 1e3) + ' ms'
                            : r(t * 1e6) + ' µs') + '/div   1 V/div';
  const clip = s.enabled && clipping();
  $('flag').textContent = clip ? 'CLIPPING' : s.enabled ? 'OUTPUT ON' : 'OUTPUT OFF';
  $('flag').className = clip ? 'clip' : '';
}

function render() {
  const put = (id, v) => { if (document.activeElement !== $(id) || $(id).type === 'range') $(id).value = v; };
  put('fR', Math.log(s.freq / s.fmin) / Math.log(s.fmax / s.fmin) * 1000);
  put('fN', +s.freq.toFixed(2));
  put('aR', s.gain);   put('aN', (s.gain * s.vref / 255).toFixed(2));
  put('oR', s.offset); put('oN', (s.offset * s.vref / 255).toFixed(2));
  document.querySelectorAll('[data-wave]').forEach(b =>
    b.classList.toggle('sel', b.dataset.wave === s.wave));
  $('power').textContent = s.enabled ? 'ON' : 'OFF';
  $('power').classList.toggle('on', s.enabled);
  draw();
}

function link(ok) {
  $('link').textContent = ok ? 'Connected' : 'No connection';
  $('link').className = ok ? '' : 'bad';
}
async function request(url, opt) {
  const ctl = new AbortController(), timer = setTimeout(() => ctl.abort(), 4000);
  try {
    const r = await fetch(url, Object.assign({signal: ctl.signal, cache: 'no-store'}, opt));
    if (!r.ok) throw new Error(await r.text());
    return await r.json();
  } finally { clearTimeout(timer); }
}

// Apply locally at once, then send. Only one request is in flight at a time;
// changes made meanwhile (e.g. dragging) are merged into the next one.
function change(c) {
  if (!s) return;
  seq++;
  Object.assign(s, c);
  pending = Object.assign(pending || {}, c);
  render();
  flush();
}
async function flush() {
  if (sending || !pending) return;
  sending = true;
  const body = new URLSearchParams();
  for (const k in pending) body.set(k, k === 'enabled' ? (pending[k] ? 1 : 0) : pending[k]);
  pending = null;
  const mine = seq;
  try {
    const r = await request('/set', {method: 'POST', body});
    if (mine === seq) { s = r; render(); }
    link(true);
  } catch (e) { link(false); }     // the next poll restores the real settings
  sending = false;
  flush();
}
async function poll() {
  if (!sending && !pending) {
    const mine = seq;
    try {
      const r = await request('/state');
      if (mine === seq) { s = r; render(); }
      link(true);
    } catch (e) { link(false); }
  }
  setTimeout(poll, 300);
}

document.querySelectorAll('[data-wave]').forEach(b => b.onclick = () => change({wave: b.dataset.wave}));
$('power').onclick = () => s && change({enabled: !s.enabled});
$('fR').oninput = e => {
  if (!s) return;
  const hz = s.fmin * Math.pow(s.fmax / s.fmin, e.target.value / 1000);
  change({freq: Math.min(s.fmax, Math.max(s.fmin, Number(hz.toPrecision(2))))});
};
$('aR').oninput = e => change({gain: Number(e.target.value)});
$('oR').oninput = e => change({offset: Number(e.target.value)});
function typed(id, fn) {
  $(id).onchange = e => {
    const v = parseFloat(e.target.value);
    e.target.blur();                        // so render() may rewrite the box
    if (s && isFinite(v)) fn(v); else if (s) render();
  };
}
const code = v => Math.min(255, Math.max(0, Math.round(v * 255 / s.vref)));
typed('fN', v => change({freq: Math.min(s.fmax, Math.max(s.fmin, v))}));
typed('aN', v => change({gain: code(v)}));
typed('oN', v => change({offset: code(v)}));
poll();
</script>
</body>
</html>
)rawhtml";

// ── Handlers ─────────────────────────────────────────────────────────────────

static void handleRoot() {
    server.sendHeader("Cache-Control", "no-store");   // never show a stale page after reflashing
    server.send_P(200, "text/html", PAGE_HTML);
}

static void handleState() {
    char buf[192];
    snprintf(buf, sizeof(buf),
        "{\"freq\":%.3f,\"wave\":\"%s\",\"gain\":%u,\"offset\":%u,\"enabled\":%s,"
        "\"rate\":%lu,\"vref\":%.2f,\"fmin\":%.1f,\"fmax\":%.1f}",
        gDac->getFrequency(), waveformName(gDac->getWaveform()),
        (unsigned)gDac->getGain(), (unsigned)gDac->getOffset(),
        gDac->isEnabled() ? "true" : "false",
        (unsigned long)DAC_SAMPLE_RATE_HZ, DAC_VREF, GEN_FREQ_MIN, GEN_FREQ_MAX);
    server.send(200, "application/json", buf);
}

/// Parse a numeric request argument; false if it is malformed or out of range.
static bool numArg(const char* name, float lo, float hi, float& out) {
    const String str = server.arg(name);
    char* end = nullptr;
    out = strtof(str.c_str(), &end);
    return end != str.c_str() && *end == '\0' && isfinite(out) && out >= lo && out <= hi;
}

/// Everything is validated before anything is applied.
static void handleSet() {
    const bool hasF = server.hasArg("freq"), hasW = server.hasArg("wave"),
               hasG = server.hasArg("gain"), hasO = server.hasArg("offset"),
               hasE = server.hasArg("enabled");
    float f = 0, g = 0, o = 0, e = 0;
    int w = -1;
    if (hasW)
        for (int i = 0; i < 3; i++)
            if (server.arg("wave") == waveformName((Waveform)i)) w = i;

    if (!(hasF || hasW || hasG || hasO || hasE) || (hasW && w < 0) ||
        (hasF && !numArg("freq", GEN_FREQ_MIN, GEN_FREQ_MAX, f)) ||
        (hasG && !numArg("gain", 0, 255, g)) ||
        (hasO && !numArg("offset", 0, 255, o)) ||
        (hasE && !numArg("enabled", 0, 1, e))) {
        server.send(400, "text/plain", "bad value");
        return;
    }
    if (hasF) gDac->setFrequency(f);
    if (hasW) gDac->setWaveform((Waveform)w);
    if (hasG) gDac->setGain((uint8_t)lroundf(g));
    if (hasO) gDac->setOffset((uint8_t)lroundf(o));
    if (hasE) gDac->setEnabled(e >= 0.5f);
    gChanged = true;
    handleState();
}

// ── Public API ───────────────────────────────────────────────────────────────

void WebUI::begin(DacWave& dac) {
    gDac = &dac;
    WiFi.softAP(WIFI_AP_SSID, WIFI_AP_PASS);
    Serial.printf("[WIFI] AP up  SSID=%s  IP=%s\n",
                  WIFI_AP_SSID, WiFi.softAPIP().toString().c_str());

    server.on("/",      handleRoot);
    server.on("/state", handleState);
    server.on("/set",   HTTP_POST, handleSet);
    server.begin();
}

bool WebUI::handle() {
    server.handleClient();   // non-blocking; at most one request per call
    const bool changed = gChanged;
    gChanged = false;
    return changed;
}
