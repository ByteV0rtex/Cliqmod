// ============================================================
//  CLIQMOD MOCK SERVER
//  Mirrors the real firmware's (v0.5.0) endpoints and JSON shapes, so the app can be
//  built and tested with zero hardware. No dependencies — just:
//
//    node mock-server.js
//
//  Then point the app at http://localhost:8080 instead of the brain's IP.
//
//  Like the real brain, every /api call needs the pairing code in an
//  `X-Cliqmod-Token` header. The mock's code is printed at startup (override it with
//  CLIQMOD_PAIRING_CODE=...). It listens on 127.0.0.1 only; set HOST=0.0.0.0 to test
//  from a physical phone on your LAN.
// ============================================================

const http = require('http');
const fs = require('fs');
const path = require('path');

function loadFirmwareHtml() {
  try {
    const ino = fs.readFileSync(path.join(__dirname, '..', 'cliqmod_brain_firmware.ino'), 'utf8');
    const m = ino.match(/R"rawhtml\(([\s\S]*?)\)rawhtml"/);
    return m ? m[1] : null;
  } catch (e) {
    return null;
  }
}

const PORT = Number(process.env.PORT) || 8080;
const HOST = process.env.HOST || '127.0.0.1';
const PAIRING_CODE = (process.env.CLIQMOD_PAIRING_CODE || '7KQ2MX').toUpperCase();
const MAX_MAPPINGS = 48;
const MAX_BODY_BYTES = 16 * 1024;

// ── Fake state ────────────────────────────────────────────────
// Starts in AP/setup mode so you can build and test the FIRST-RUN pairing screen too,
// not just Deck/Config mode. POST /api/wifi/join flips this to "sta".
let network = {
  mode: 'ap',
  connected: false,
  ssid: 'Cliqmod',
  ip: '192.168.4.1',
  hostname: 'cliqmod.local',
  lastError: ''
};

const BRAIN_SOURCES = { 0xF0: 'Brain Enc Hold', 0xF1: 'Brain Btn Left', 0xF2: 'Brain Btn Right' };
const EVENT_LABELS = {
  0x00: 'none', 0x01: 'enc_turn', 0x02: 'enc_click', 0x03: 'enc_hold_turn', 0x04: 'fader',
  0x05: 'button', 0x11: 'enc_cw', 0x12: 'enc_ccw', 0x13: 'enc_hold_cw', 0x14: 'enc_hold_ccw'
};

function sourceName(code) {
  return BRAIN_SOURCES[code] || `Module 0x${(code || 0).toString(16).toUpperCase().padStart(2, '0')}`;
}

function makeMapping(id, m) {
  const isCompanion = !!m.isCompanion;
  return {
    id,
    label: String(m.label || '').slice(0, 19),
    source: sourceName(m.srcCode),
    srcCode: m.srcCode ?? 0xF0,
    controlId: m.controlId || 0,
    eventType: m.eventType || 0,
    eventTypeLabel: EVENT_LABELS[m.eventType || 0] || 'none',
    keycombo: String(m.keycombo || '').slice(0, 63),
    isString: !!m.isString && !isCompanion,
    isCompanion,
    companionSubtype: isCompanion ? (m.companionSubtype || 'openApp') : ''
  };
}

let activeProfile = 0;
let profiles = [
  {
    name: 'Default',
    mappings: [
      makeMapping(0, { label: 'Undo', srcCode: 0xF0, keycombo: 'CTRL+Z' }),
      makeMapping(1, { label: 'Redo', srcCode: 0xF1, keycombo: 'CTRL+Y' }),
      makeMapping(2, { label: 'Save', srcCode: 0xF2, keycombo: 'CTRL+S' })
    ]
  },
  { name: 'DAW', mappings: [] },
  { name: 'Video Edit', mappings: [] },
  { name: 'Gaming', mappings: [] },
  { name: 'Custom', mappings: [] }
];

// Same formula as faderMidiCC() in the firmware: left chain CC 20-31, right 102-113.
function faderMidiCC(address, ctrl) {
  const left = address < 0x20;
  return (left ? 20 : 102) + (address - (left ? 0x10 : 0x20)) * 4 + ctrl;
}

// One fake Knob+Slider on the left, one fake Button Matrix on the right — enough to
// exercise both module types' source lists and Deck mode rendering.
let modules = [
  { present: true,  label: 'K+Slide', side: 'L', pos: 1, address: 0x10, type: 'knob_slider',
    encValues: [50, 50, 0, 0], faderValues: [80, 20, 0, 0], faderMidiCC: [faderMidiCC(0x10, 0), faderMidiCC(0x10, 1)] },
  { present: false, label: '',        side: 'L', pos: 2, address: 0,    type: 'unknown' },
  { present: false, label: '',        side: 'L', pos: 3, address: 0,    type: 'unknown' },
  { present: true,  label: 'Buttons', side: 'R', pos: 1, address: 0x20, type: 'buttons' },
  { present: false, label: '',        side: 'R', pos: 2, address: 0,    type: 'unknown' },
  { present: false, label: '',        side: 'R', pos: 3, address: 0,    type: 'unknown' }
];

// ── Diagnostics (uptime, heap, bus health, power budget) ─────
const bootTime = Date.now();
function buildDiagnostics() {
  const side = s => ({
    busRecoveries: 0, lastHeartbeatAgoMs: 120,
    modulesConnected: modules.filter(m => m.side === s && m.present).length, powerBudgetMax: 3
  });
  return {
    uptimeMs: Date.now() - bootTime,
    freeHeap: 160000, minFreeHeap: 150000, largestFreeBlock: 110000,
    left: side('L'), right: side('R')
  };
}

// ── Helpers ──────────────────────────────────────────────────
// Faders are deliberately absent: the real brain sends them as USB-MIDI CC, not as
// mappable key events.
function buildSources() {
  const sources = Object.entries(BRAIN_SOURCES).map(([code, label]) =>
    ({ srcCode: Number(code), controlId: 0, eventType: 0, eventTypeLabel: 'none', label }));
  const add = (m, c, evt, label) =>
    sources.push({ srcCode: m.address, controlId: c, eventType: evt, eventTypeLabel: EVENT_LABELS[evt], label });
  for (const m of modules) {
    if (!m.present) continue;
    const p = `${m.side}${m.pos}`;
    if (m.type === 'knob_slider') {
      for (let c = 0; c < 2; c++) {
        add(m, c, 0x11, `${p} Enc${c + 1} CW`);
        add(m, c, 0x12, `${p} Enc${c + 1} CCW`);
        add(m, c, 0x13, `${p} Enc${c + 1} Hold CW`);
        add(m, c, 0x14, `${p} Enc${c + 1} Hold CCW`);
        add(m, c, 0x02, `${p} Enc${c + 1} Click`);
      }
    } else if (m.type === 'buttons') {
      for (let c = 0; c < 16; c++) add(m, c, 0x05, `${p} Key${c + 1}`);
    }
  }
  return { sources };
}

function buildState() {
  return {
    activeProfile,
    firmware: '0.5.0-mock',
    storageOk: true,
    network,
    profiles,
    modules,
    diagnostics: buildDiagnostics()
  };
}

// No CORS headers, on purpose — same as the real brain. A web page on another origin
// must not be able to drive it.
function sendJson(res, status, obj) {
  res.writeHead(status, { 'Content-Type': 'application/json' });
  res.end(JSON.stringify(obj));
}
const sendError = (res, status, error) => sendJson(res, status, { ok: false, error });

function readBody(req) {
  return new Promise((resolve, reject) => {
    let data = '';
    req.on('data', chunk => {
      data += chunk;
      if (data.length > MAX_BODY_BYTES) { reject(new Error('body too large')); req.destroy(); }
    });
    req.on('end', () => {
      try { resolve(data ? JSON.parse(data) : {}); }
      catch (e) { reject(e); }
    });
  });
}

function authorized(req) {
  return String(req.headers['x-cliqmod-token'] || '').trim().toUpperCase() === PAIRING_CODE;
}

// Same slot rules as the firmware: entries with a valid id keep their slot, the rest
// fill free slots in order.
function placeMappings(list) {
  const slots = new Array(MAX_MAPPINGS).fill(null);
  const pending = [];
  for (const m of list) {
    const id = Number.isInteger(m.id) ? m.id : -1;
    if (id >= 0 && id < MAX_MAPPINGS && !slots[id]) slots[id] = makeMapping(id, m);
    else pending.push(m);
  }
  let free = 0;
  for (const m of pending) {
    while (free < MAX_MAPPINGS && slots[free]) free++;
    if (free >= MAX_MAPPINGS) break;
    slots[free] = makeMapping(free, m);
  }
  return slots.filter(m => m && (m.label || m.keycombo));
}

// ── Server ───────────────────────────────────────────────────
const server = http.createServer(async (req, res) => {
  const url = req.url.split('?')[0];

  if (url === '/' && req.method === 'GET') {
    // Serve the real firmware's web UI (the HTML_INDEX raw string in the .ino), so the
    // page can be developed against the mock too.
    const html = loadFirmwareHtml();
    res.writeHead(html ? 200 : 404, { 'Content-Type': html ? 'text/html' : 'text/plain' });
    res.end(html || 'Could not find HTML_INDEX in ../cliqmod_brain_firmware.ino\n');
    return;
  }
  if (!url.startsWith('/api/')) { sendError(res, 404, 'not found'); return; }
  if (!authorized(req)) { sendError(res, 401, 'pairing code required'); return; }

  try {
    if (url === '/api/state' && req.method === 'GET') {
      sendJson(res, 200, buildState());

    } else if (url === '/api/sources' && req.method === 'GET') {
      sendJson(res, 200, buildSources());

    } else if (url === '/api/profile' && req.method === 'POST') {
      const body = await readBody(req);
      if (!Number.isInteger(body.index)) { sendError(res, 400, 'index required'); return; }
      if (body.index < 0 || body.index >= profiles.length) { sendError(res, 400, 'no such profile'); return; }
      activeProfile = body.index;
      sendJson(res, 200, { ok: true });

    } else if (url === '/api/mappings' && req.method === 'POST') {
      const body = await readBody(req);
      const idx = Number.isInteger(body.profile) ? body.profile : activeProfile;
      if (idx < 0 || idx >= profiles.length) { sendError(res, 400, 'no such profile'); return; }
      if (!Array.isArray(body.mappings)) { sendError(res, 400, 'mappings array required'); return; }
      if (body.mappings.length > MAX_MAPPINGS) { sendError(res, 400, 'too many mappings (max 48)'); return; }
      profiles[idx].mappings = placeMappings(body.mappings);
      sendJson(res, 200, { ok: true });

    } else if (url === '/api/trigger' && req.method === 'POST') {
      const body = await readBody(req);
      if (Number.isInteger(body.mappingId)) {
        const m = profiles[activeProfile].mappings.find(mm => mm.id === body.mappingId);
        if (!m) { sendError(res, 404, 'mapping not found'); return; }
        const what = m.isCompanion ? `${m.companionSubtype} "${m.keycombo}"` : m.isString ? `type "${m.keycombo}"` : m.keycombo;
        console.log(`[TRIGGER] mapping ${body.mappingId}: ${m.label} (${what})`);
        sendJson(res, 200, { ok: true });
      } else if (typeof body.keycombo === 'string') {
        const what = body.isCompanion ? `${body.companionSubtype || 'openApp'} "${body.keycombo}"`
                   : body.isString ? `type "${body.keycombo}"` : body.keycombo;
        console.log(`[TRIGGER] ad-hoc: ${what}`);
        sendJson(res, 200, { ok: true });
      } else {
        sendError(res, 400, 'mappingId or keycombo required');
      }

    } else if (url === '/api/rescan' && req.method === 'POST') {
      // Real firmware re-enumerates the I2C chains here; the mock just acknowledges.
      sendJson(res, 200, { ok: true });

    } else if (url === '/api/wifi/join' && req.method === 'POST') {
      const body = await readBody(req);
      const ssid = String(body.ssid || ''), password = String(body.password || '');
      if (!ssid || ssid.length > 32) { sendError(res, 400, 'SSID must be 1-32 characters'); return; }
      if (password.length > 63)      { sendError(res, 400, 'password too long (max 63)'); return; }

      // Test hook: a password containing "fail" simulates a bad join, so you can test the
      // error-state UI without real hardware failing on cue.
      await new Promise(r => setTimeout(r, 1500)); // simulate real join latency
      if (password.includes('fail')) {
        network.lastError = 'Could not reach that network — check the password and try again';
        sendJson(res, 200, { ok: false, error: network.lastError });
        return;
      }
      network = { mode: 'sta', connected: true, ssid, ip: '192.168.1.42', hostname: 'cliqmod.local', lastError: '' };
      sendJson(res, 200, { ok: true, ip: network.ip });

    } else if (url === '/api/wifi/forget' && req.method === 'POST') {
      network = { mode: 'ap', connected: false, ssid: 'Cliqmod', ip: '192.168.4.1', hostname: 'cliqmod.local', lastError: '' };
      sendJson(res, 200, { ok: true });

    } else {
      sendError(res, 404, 'not found');
    }
  } catch (e) {
    sendError(res, 400, 'invalid JSON');
  }
});

server.listen(PORT, HOST, () => {
  console.log(`Cliqmod mock server running at http://${HOST}:${PORT}`);
  console.log(`Pairing code: ${PAIRING_CODE}  (send it as the X-Cliqmod-Token header)`);
  console.log(`Starts in AP/setup mode — POST /api/wifi/join to simulate a successful pairing.`);
  console.log(`Use a password containing "fail" to simulate a failed join.`);
});
