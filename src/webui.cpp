/**
 * @file webui.cpp
 * @brief Implementation of the Wi-Fi control page (see webui.h).
 *
 * The page is one PROGMEM string served from flash, so deployment is just
 * "flash the firmware" with no filesystem upload.
 */
#include "webui.h"
#include "config.h"
#include "appmode.h"
#include <WiFi.h>
#include <WebServer.h>
#include <math.h>

static WebServer server(80);
static DacWave*  gDac = nullptr;
static FuncGenLink* gLink = nullptr;
static bool      gChanged = false;   ///< set by /set, consumed by WebUI::handle()

static const char PAGE_HTML[] PROGMEM = R"rawhtml(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Function Generator</title>
<style>
  /* Dark theme (default); body.light overrides. The canvas reads --grid, --label, --trace. */
  body { --bg:#0b0f14; --fg:#f4f7fa; --muted:#9aa7b4; --ok:#4ade80; --bad:#fb923c;
         --scope:#08100c; --grid:#24342c; --label:#7d8b96; --trace:#3cff3c;
         --btn:#222b36; --sel:#3cbcff; --selfg:#04121c; --off:#b93038; --on:#2aac53;
         --field:#131a22; --border:#3a4654; }
  body.light { --bg:#f5f7fa; --fg:#111827; --muted:#4b5563; --ok:#15803d; --bad:#c2410c;
         --scope:#eef3ef; --grid:#c9d3cc; --label:#5b6670; --trace:#0a8f2a;
         --btn:#dde3ea; --sel:#0b74d1; --selfg:#ffffff; --off:#d9434b; --on:#23a04a;
         --field:#ffffff; --border:#b8c2cc; }
  * { box-sizing:border-box; }
  body { background:var(--bg); color:var(--fg); font-family:system-ui,sans-serif;
         max-width:720px; margin:0 auto; padding:16px; }
  h1 { font-size:1.2rem; margin:0; flex:1; }
  .top, .info, .btns, .row { display:flex; align-items:center; gap:8px; }
  .info { justify-content:space-between; }
  #link { font-size:.85rem; color:var(--ok); } #link.bad { color:var(--bad); }
  .info { color:var(--muted); font-size:.85rem; margin:12px 0 4px; min-height:1.2em; }
  #flag.clip, #pcb.clip { color:var(--bad); font-weight:600; }
  canvas { width:100%; display:block; background:var(--scope); border-radius:6px; }
  .btns { margin:12px 0; }
  button { flex:1; padding:12px 4px; border:0; border-radius:6px; background:var(--btn);
           color:var(--fg); font-size:1rem; cursor:pointer; }
  button.sel { background:var(--sel); color:var(--selfg); }
  #power { background:var(--off); color:#fff; } #power.on { background:var(--on); }
  #theme { flex:none; padding:6px 12px; font-size:.85rem; }
  .row { margin:14px 0; } .row label { width:92px; color:var(--muted); }
  .row input[type=range] { flex:1; min-width:60px; accent-color:var(--sel); }
  .row input[type=number] { width:104px; padding:8px; border-radius:6px; font-size:1rem;
         border:1px solid var(--border); background:var(--field); color:var(--fg); }
  .row span { width:22px; color:var(--muted); }
  .row select { flex:1; padding:8px; border-radius:6px; font-size:1rem;
         border:1px solid var(--border); background:var(--field); color:var(--fg); }
  .note { color:var(--muted); font-size:.85rem; margin:-8px 0 8px 100px; }
</style>
</head>
<body>
<script>   // theme before first paint: saved choice, else the device's preference
  if ((localStorage.getItem('theme') ||
       (matchMedia('(prefers-color-scheme: light)').matches ? 'light' : 'dark')) === 'light')
    document.body.classList.add('light');
</script>
<div class="top"><h1>Function Generator</h1><span id="link">Connecting...</span>
  <button id="theme" aria-label="Switch light or dark theme"></button></div>
<div class="info"><span id="scale"></span><span id="pcb"></span><span id="flag"></span></div>
<canvas id="wave" width="960" height="320"></canvas>
<div class="btns">
  <button data-wave="SINE">Sine</button><button data-wave="TRIANGLE">Triangle</button>
  <button data-wave="SQUARE" id="third">Square</button><button id="power">-</button>
</div>
<div class="row"><label for="arb">Arbitrary</label>
  <select id="arb"><option value="">Choose a demo shape...</option></select></div>
<div class="note" id="arbNote"></div>
<div class="row"><label for="fN">Frequency</label>
  <input type="range" id="fR" min="0" max="1000" aria-label="Frequency slider">
  <input type="number" id="fN" step="any"><span>Hz</span></div>
<div class="row"><label for="aN">Amplitude</label>
  <input type="range" id="aR" min="0" max="255" aria-label="Amplitude slider">
  <input type="number" id="aN" step="0.01" min="0"><span id="aU">Vpp</span></div>
<div class="row"><label for="oN" id="oL">DC level</label>
  <input type="range" id="oR" min="0" max="255" aria-label="DC level slider">
  <input type="number" id="oN" step="0.01" min="0"><span id="oU">V</span></div>
<script>
const $ = id => document.getElementById(id);
let s = null;            // last known settings
let pending = null;      // changes not sent yet
let sending = false;
let seq = 0;             // bumped on every local change, so stale polls are ignored

// ---- Same math as DacWave: table lookup, gain, offset, clamp. This is what is
// sent to the DAC, not a measurement of the pin. ----
let arbs = {};            // arbitrary shapes from /tables: name -> 256 DAC codes
function tableValue(wave, i) {
  if (arbs[wave]) return arbs[wave][i];
  const p = i / 256;
  if (wave === 'SINE') return Math.round(127.5 + 127.5 * Math.sin(2 * Math.PI * p));
  if (wave === 'TRIANGLE') return Math.round(p < 0.5 ? 510 * p : 510 * (1 - p));
  return p < 0.5 ? 255 : 0;
}
function scale(code) { return 128 + Math.trunc((code - 128) * s.gain / 255) + s.offset - 128; }
const pcb = () => s.mode === 'pcb';
function sampleAt(n) {
  if (!s.enabled) return 128;
  if (pcb()) {             // ideal shape x amplitude; the PCB's offset is a separate DC path
    const code = tableValue(s.wave, Math.floor((n - Math.floor(n)) * 256));
    return 128 + Math.trunc((code - 128) * s.gain / 255);
  }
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
const css = v => getComputedStyle(document.body).getPropertyValue(v).trim();
function draw() {
  const c = $('wave'), g = c.getContext('2d'), W = c.width, H = c.height;
  const y = code => H - 4 - code / 255 * (H - 8);
  g.clearRect(0, 0, W, H);
  g.strokeStyle = css('--grid'); g.fillStyle = css('--label'); g.font = '18px system-ui';
  g.lineWidth = 1;
  g.beginPath();
  for (let i = 1; i < 10; i++) { g.moveTo(i * W / 10, 0); g.lineTo(i * W / 10, H); }
  if (pcb()) {             // no volt scale on the preview: quarter-height lines
    for (let q = 1; q < 4; q++) { g.moveTo(0, q * H / 4); g.lineTo(W, q * H / 4); }
  } else for (let v = 0; v <= s.vref; v++) {
    const yy = y(v * 255 / s.vref);
    g.moveTo(0, yy); g.lineTo(W, yy);
    g.fillText(v + ' V', 4, yy - 4);
  }
  g.stroke();
  const t = timePerDiv(s.freq), perPx = t * 10 / W * s.rate;
  g.strokeStyle = s.enabled ? css('--trace') : css('--muted'); g.lineWidth = 3;
  g.beginPath();
  for (let x = 0; x < W; x++) {
    const yy = y(pcb() ? sampleAt(x * t * 10 / W * s.freq) : sampleAt(Math.floor(x * perPx + 1e-6)));
    x ? g.lineTo(x, yy) : g.moveTo(x, yy);
  }
  g.stroke();
  const r = v => +v.toPrecision(3);
  $('scale').textContent = (t >= 0.9995 ? r(t) + ' s' : t >= 0.9995e-3 ? r(t * 1e3) + ' ms'
                            : t >= 0.9995e-6 ? r(t * 1e6) + ' µs' : r(t * 1e9) + ' ns')
                          + (pcb() ? '/div   preview' : '/div   1 V/div');
  $('pcb').textContent = s.link ? 'PCB linked' : 'PCB no link';
  $('pcb').className = s.link ? '' : 'clip';
  const clip = !pcb() && s.enabled && clipping();
  $('flag').textContent = clip ? 'CLIPPING' : s.enabled ? 'OUTPUT ON' : 'OUTPUT OFF';
  $('flag').className = clip ? 'clip' : '';
}

function render() {
  const put = (id, v) => { if (document.activeElement !== $(id) || $(id).type === 'range') $(id).value = v; };
  put('fR', Math.log(s.freq / s.fmin) / Math.log(s.fmax / s.fmin) * 1000);
  put('fN', +s.freq.toFixed(2));
  put('aR', s.gain);   put('aN', toAmp(s.gain));
  put('oR', s.offset); put('oN', toDc(s.offset));
  $('aU').textContent = pcb() ? '%' : 'Vpp';
  $('oL').textContent = pcb() ? 'Offset DAC' : 'DC level';
  document.querySelectorAll('[data-wave]').forEach(b =>
    b.classList.toggle('sel', b.dataset.wave === s.wave));
  if (document.activeElement !== $('arb')) $('arb').value = arbs[s.wave] ? s.wave : '';
  $('arbNote').textContent = pcb()
    ? "Choosing one switches to Local + mirror mode. It plays on the screen board's DAC: probe GPIO25 (P4 pin 3)."
    : "Plays on the screen board's DAC: probe GPIO25 (P4 pin 3). Looks best at 100 Hz - 2 kHz.";
  if (pcb()) {             // no square on the PCB: this button is its gain relay
    $('third').textContent = s.relay ? 'Relay ON' : 'Relay off';
    $('third').classList.toggle('sel', s.relay);
  } else {
    $('third').textContent = 'Square';
  }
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
  for (const k in pending)
    body.set(k, k === 'enabled' || k === 'relay' ? (pending[k] ? 1 : 0) : pending[k]);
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

document.querySelectorAll('[data-wave]').forEach(b => b.onclick = () => {
  if (s && pcb() && b.id === 'third') change({relay: !s.relay});
  else change({wave: b.dataset.wave});
});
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
// Setting (0-255) <-> shown value. PCB mode: amplitude = pot code as % of the
// DDS output (code/256), DC = offset DAC volts (DAC code = setting * 257).
const clamp255 = v => Math.min(255, Math.max(0, Math.round(v)));
const toAmp = g => pcb() ? (g * 100 / 256).toFixed(1) : (g * s.vref / 255).toFixed(2);
const toDc  = o => pcb() ? (o * 257 * s.pcbVref / 65536).toFixed(3) : (o * s.vref / 255).toFixed(2);
typed('fN', v => change({freq: Math.min(s.fmax, Math.max(s.fmin, v))}));
typed('aN', v => change({gain: clamp255(pcb() ? v * 256 / 100 : v * 255 / s.vref)}));
typed('oN', v => change({offset: clamp255(pcb() ? v * 65536 / s.pcbVref / 257 : v * 255 / s.vref)}));
// Arbitrary shapes (the PCB's AD9833 can't make them): switch to local mode if needed.
$('arb').onchange = e => {
  const v = e.target.value;
  e.target.blur();
  if (s && v) change(pcb() ? {mode: 'local', wave: v} : {wave: v});
};
async function loadArbs() {
  try {
    const list = await request('/tables');
    for (const a of list) {
      arbs[a.name] = a.data;
      const o = document.createElement('option');
      o.value = a.name; o.textContent = a.label;
      $('arb').appendChild(o);
    }
    if (s) render();
  } catch (e) { setTimeout(loadArbs, 2000); }
}
loadArbs();

function showTheme() {
  $('theme').textContent = document.body.classList.contains('light') ? 'Dark mode' : 'Light mode';
}
$('theme').onclick = () => {
  const light = document.body.classList.toggle('light');
  localStorage.setItem('theme', light ? 'light' : 'dark');
  showTheme();
  if (s) draw();
};
showTheme();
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
    char buf[320];
    snprintf(buf, sizeof(buf),
        "{\"freq\":%.3f,\"wave\":\"%s\",\"gain\":%u,\"offset\":%u,\"enabled\":%s,"
        "\"rate\":%lu,\"vref\":%.2f,\"fmin\":%.1f,\"fmax\":%.1f,"
        "\"mode\":\"%s\",\"link\":%s,\"relay\":%s,\"pcbVref\":%.2f}",
        gDac->getFrequency(), waveformName(gDac->getWaveform()),
        (unsigned)gDac->getGain(), (unsigned)gDac->getOffset(),
        gDac->isEnabled() ? "true" : "false",
        (unsigned long)DAC_SAMPLE_RATE_HZ, DAC_VREF, GEN_FREQ_MIN, genFreqMax(),
        pcbMode() ? "pcb" : "local", gLink->connected() ? "true" : "false",
        gLink->relay() ? "true" : "false", PCB_DAC_VREF);
    server.send(200, "application/json", buf);
}

/// The arbitrary shapes' lookup tables, so the page can draw them (~9 KB, fetched once).
static void handleTables() {
    String out;
    out.reserve(ARB_COUNT * (DAC_TABLE_SIZE * 4 + 48) + 8);
    out += '[';
    for (int w = FIRST_ARB; w < WAVE_COUNT; w++) {
        if (w > FIRST_ARB) out += ',';
        out += "{\"name\":\"";  out += waveformName((Waveform)w);
        out += "\",\"label\":\""; out += waveformLabel((Waveform)w);
        out += "\",\"data\":[";
        const uint8_t* t = DacWave::table((Waveform)w);
        for (int i = 0; i < DAC_TABLE_SIZE; i++) {
            if (i) out += ',';
            out += t[i];
        }
        out += "]}";
    }
    out += ']';
    server.sendHeader("Cache-Control", "max-age=3600");
    server.send(200, "application/json", out);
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
               hasE = server.hasArg("enabled"), hasR = server.hasArg("relay");
    float f = 0, g = 0, o = 0, e = 0, r = 0;
    int w = -1;
    if (hasW)
        for (int i = 0; i < WAVE_COUNT; i++)
            if (server.arg("wave") == waveformName((Waveform)i)) w = i;
    // mode=pcb|local is applied first, so "switch to local + play an arb" works in one request.
    const bool hasM = server.hasArg("mode");
    const String m = server.arg("mode");
    const bool modeOk = !hasM || m == "pcb" || m == "local";
    const bool pcbAfter = hasM ? (m == "pcb") : pcbMode();
    if (pcbAfter && w >= 0 && !pcbCanMake((Waveform)w)) w = -1;   // PCB: sine/triangle only

    if (!(hasF || hasW || hasG || hasO || hasE || hasR || hasM) || (hasW && w < 0) || !modeOk ||
        (hasF && !numArg("freq", GEN_FREQ_MIN, pcbAfter ? GEN_FREQ_MAX_PCB : GEN_FREQ_MAX_LOCAL, f)) ||
        (hasG && !numArg("gain", 0, 255, g)) ||
        (hasO && !numArg("offset", 0, 255, o)) ||
        (hasE && !numArg("enabled", 0, 1, e)) ||
        (hasR && !numArg("relay", 0, 1, r))) {
        server.send(400, "text/plain", "bad value");
        return;
    }
    if (hasM && pcbAfter != pcbMode()) applyPcbMode(*gDac, *gLink, pcbAfter);
    if (hasF) gDac->setFrequency(f);
    if (hasW) gDac->setWaveform((Waveform)w);
    if (hasG) gDac->setGain((uint8_t)lroundf(g));
    if (hasO) gDac->setOffset((uint8_t)lroundf(o));
    if (hasE) gDac->setEnabled(e >= 0.5f);
    if (hasR) gLink->setRelay(r >= 0.5f);
    gChanged = true;
    handleState();
}

// ── Public API ───────────────────────────────────────────────────────────────

void WebUI::begin(DacWave& dac, FuncGenLink& link) {
    gDac = &dac;
    gLink = &link;
    WiFi.softAP(WIFI_AP_SSID, WIFI_AP_PASS);
    Serial.printf("[WIFI] AP up  SSID=%s  IP=%s\n",
                  WIFI_AP_SSID, WiFi.softAPIP().toString().c_str());

    server.on("/",      handleRoot);
    server.on("/state", handleState);
    server.on("/set",   HTTP_POST, handleSet);
    server.on("/tables", handleTables);
    server.begin();
}

bool WebUI::handle() {
    server.handleClient();   // non-blocking; at most one request per call
    const bool changed = gChanged;
    gChanged = false;
    return changed;
}
