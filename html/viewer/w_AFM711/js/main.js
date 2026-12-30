import { Viewer3D } from '../../../common/js/geometryViewer3D.js';
import { VERSION, request, receiver, freshScan, geometry } from './protocol.js';
const $ = id => document.getElementById(id);
let viewer;
try {
  viewer = new Viewer3D($('viewport'));
  viewer.configure({ background: [.035, .045, .065], showGrid: true, autoBound: false,
    camera: { type: 0, fov: 70, near: .01, far: 2000, eye: [-8, -10, 12], target: [6, 0, 0], up: [0, 0, 1] } });
} catch (e) { $('welcome').textContent = `3D preview unavailable: ${e.message}`; }
const clientId = crypto.randomUUID();
let sequence = 0, socket, poll, lastMessage, received = 0, lastScan = '', baseline = null;
let dirty = false, staleDraft = false, saving = false, pendingPoll = null, pollAt = 0, saveRequest = null;
let activeModule = 'radar', needsLoad = true, pendingRead = null;
$('host').value = location.hostname || '127.0.0.1';
for (let i = 0; i <= 10; ++i) $('sensitivity').add(new Option(String(i), String(i)));
const fields = [...document.querySelectorAll('[data-key]')];
const regionFields = [];
for (let id = 1; id <= 3; ++id) {
  const panel = document.createElement('details');
  const heading = document.createElement('summary'); heading.textContent = `Region ${id}`; panel.append(heading);
  const inputs = {};
  for (const [key, text, value, min, max] of [
    ['active', 'Active', false], ['maxObjects', 'Object limit', 20, 0, 63],
    ['p1Long', 'Near / forward (m)', 0, -500, 1138.2], ['p1Lat', 'Right edge (m)', 3, -204.6, 204.8],
    ['p2Long', 'Far / forward (m)', 20, -500, 1138.2], ['p2Lat', 'Left edge (m)', -3, -204.6, 204.8]
  ]) {
    const label = document.createElement('label'); label.append(document.createTextNode(text));
    const input = document.createElement('input'); input.type = key === 'active' ? 'checkbox' : 'number';
    if (input.type === 'number') { input.min = min; input.max = max; input.step = key === 'maxObjects' ? 1 : .2; input.value = value; input.required = true; }
    label.append(input); panel.append(label); inputs[key] = input;
  }
  $('regions').append(panel); regionFields.push(inputs);
}
function feedback(text, error = false) { $('feedback').textContent = text; $('feedback').classList.toggle('error', error); }
function ready() { return socket?.readyState === WebSocket.OPEN && lastMessage?.stateFresh && performance.now() - received < 2000; }
function controls() {
  const busy = saving || lastMessage?.save?.status === 'pending';
  $('fields').disabled = !baseline || !ready() || busy;
  $('refresh').disabled = !ready() || busy;
  $('save').disabled = !ready() || busy || !dirty || staleDraft;
  for (const inputs of regionFields) for (const input of Object.values(inputs)) input.disabled = !$('writeRegions').checked;
}
function send(cmd, payload = {}) {
  if (socket?.readyState !== WebSocket.OPEN) return null;
  const id = `${clientId}:${++sequence}`;
  socket.send(request(cmd, activeModule, id, payload)); return id;
}
function loadObserved(message) {
  if (!message.stateFresh || !Object.keys(message.config || {}).length) return;
  baseline = structuredClone(message.config);
  for (const input of fields) {
    const value = baseline[input.dataset.key];
    if (input.tagName === 'SELECT' && ![...input.options].some(o => o.value === String(value))) {
      const option = new Option(`Sensor value ${value} (read only)`, String(value)); option.disabled = true; input.add(option);
    }
    input.value = value ?? '';
  }
  $('sensitivity').value = ''; $('regionFilter').value = ''; $('writeRegions').checked = false;
  for (const r of message.regions || []) {
    if (!r.fresh || r.id < 1 || r.id > 3) continue;
    for (const [key, input] of Object.entries(regionFields[r.id - 1])) {
      if (key === 'active') input.checked = r.active; else input.value = r[key];
    }
  }
  dirty = staleDraft = needsLoad = false;
  feedback('Observed settings loaded. Edits remain local until Save to Sensor.');
}
function showState(m) {
  $('device').replaceChildren();
  const state = {
    'Sensor ID': m.sensorId, 'Firmware': m.firmware?.join('.') || 'Unknown',
    'State': m.stateFresh ? 'Current' : 'Stale / unavailable',
    'CAN bitrate': ['500 kbit/s', '250 kbit/s', '1 Mbit/s'][m.state?.canBaudRate] || 'Unknown',
    'Sensitivity readback': m.parameters?.sensitivity === undefined ? 'Unknown' : `${m.parameters.sensitivity}${m.parametersFresh ? '' : ' (stale)'}`,
    'NVM read status': m.state?.nvmRead === undefined ? 'Unknown' : m.state.nvmRead ? 'Successful' : 'Failed',
    'NVM write status': m.state?.nvmWrite === undefined ? 'Unknown' : m.state.nvmWrite ? 'Successful (last reported)' : 'Failed',
    'Save': m.save?.status || 'idle'
  };
  for (const [key, value] of Object.entries(state)) {
    const dt = document.createElement('dt'), dd = document.createElement('dd'); dt.textContent = key; dd.textContent = value;
    $('device').append(dt, dd);
  }
  $('diagnostics').textContent = JSON.stringify({ ...m.stats, regions: m.regions, parameters: m.parameters, save: m.save }, null, 2);
}
function receive(m) {
  if (m.cmd === 'hb' || m.module !== activeModule || !String(m.requestId || '').startsWith(clientId + ':')) return;
  if (m.protocol !== VERSION) { feedback('Viewer and driver protocol versions differ.', true); disconnect(); return; }
  if (m.requestId === pendingPoll) pendingPoll = null;
  if (!m.ok) { feedback(m.error || 'Command failed', true); if (m.requestId === saveRequest) saving = false; controls(); return; }
  lastMessage = m; received = performance.now(); showState(m);
  if (m.requestId === pendingRead) { needsLoad = true; pendingRead = null; }
  if (needsLoad) loadObserved(m);
  if (!saving && baseline && m.stateFresh && Object.keys(baseline).some(k => baseline[k] !== m.config[k])) {
    staleDraft = true; feedback('Sensor settings changed. Read sensor / discard draft before saving.', true);
  }
  if (saving && m.save?.requestId === saveRequest && m.save.status !== 'pending') {
    saving = false;
    const success = ['confirmed', 'unchanged'].includes(m.save.status);
    if (success) loadObserved(m); else staleDraft = true;
    feedback(m.save.message, !success);
  }
  if (saving && m.save?.requestId && m.save.requestId !== saveRequest) {
    saving = false; staleDraft = true;
    feedback('Another save has followed this request. Read sensor to verify the resulting settings.', true);
  }
  controls();
}
function clearTracks(text) {
  if (lastScan) { viewer?.clear(); $('rows').replaceChildren(); lastScan = ''; }
  $('scanStatus').textContent = text;
}
function draw() {
  const m = lastMessage;
  if (!freshScan(m, received, performance.now())) clearTracks('No recent radar scan');
  else {
    const s = m.scan, key = String(s.timestamp);
    $('scanStatus').textContent = `${s.objects.length} / ${s.expected} objects · scan ${s.counter}${s.complete ? '' : ' · incomplete: ' + s.reason}`;
    if (key !== lastScan) {
      lastScan = key;
      for (const type of ['points', 'lines']) viewer?.update(geometry(s.objects, type));
      const fragment = document.createDocumentFragment();
      for (const o of s.objects) {
        const row = document.createElement('tr');
        for (const value of [o.id, o.longitudinal, o.lateral, o.range, o.vLong, o.vLat, o.radialVelocity, o.rcs,
          ['Stopped', 'Oncoming', 'Going', 'Crossing'][o.dynamic] || `Unknown (${o.dynamic})`]) {
          const cell = document.createElement('td'); cell.textContent = typeof value === 'number' ? (value === o.id && row.children.length === 0 ? value : value.toFixed(2)) : value;
          row.append(cell);
        }
        fragment.append(row);
      }
      $('rows').replaceChildren(fragment);
    }
  }
  viewer?.render(); animation = requestAnimationFrame(draw);
}
let animation = requestAnimationFrame(draw);
function disconnect() {
  clearInterval(poll); poll = null;
  const old = socket; socket = null; if (old) { old.onclose = null; old.close(); }
  if (saving) { saving = false; staleDraft = true; feedback('Connection lost during save; result unknown. Read sensor before any further save.', true); }
  lastMessage = null; pendingPoll = null; clearTracks('Disconnected');
  $('start').disabled = false; $('stop').disabled = true; $('status').textContent = 'Disconnected'; controls();
}
$('connection').addEventListener('submit', event => {
  event.preventDefault(); disconnect();
  activeModule = $('module').value.trim();
  const host = $('host').value.trim();
  if (!/^[a-zA-Z0-9.:[\]-]+$/.test(host)) { feedback('Enter a hostname or IP address.', true); return; }
  const url = `${location.protocol === 'https:' ? 'wss' : 'ws'}://${host}:${$('port').value}`;
  try { socket = new WebSocket(url); } catch (e) { feedback(e.message, true); return; }
  const connection = socket, parse = receiver(receive);
  $('start').disabled = true; $('stop').disabled = false;
  socket.onopen = () => {
    if (socket !== connection) return;
    needsLoad = !dirty; send('getConfig'); $('welcome').hidden = !!viewer;
    poll = setInterval(() => {
      if (pendingPoll && performance.now() - pollAt > 3000) { disconnect(); feedback('Command connection timed out.', true); return; }
      if (!pendingPoll) { pendingPoll = send('getRadar'); pollAt = performance.now(); }
      $('status').textContent = lastMessage?.connected && performance.now() - received < 2000 ? 'Radar connected' : 'Waiting for radar'; controls();
    }, 100);
  };
  socket.onmessage = event => { if (socket === connection) { try { parse(event.data); } catch (e) { disconnect(); feedback(e.message, true); } } };
  socket.onerror = () => { if (socket === connection) feedback('WebSocket connection failed.', true); };
  socket.onclose = () => { if (socket === connection) disconnect(); };
});
$('stop').onclick = disconnect;
$('settings').onsubmit = e => e.preventDefault();
$('settings').oninput = () => { dirty = true; feedback('Unsaved draft. No configuration has been sent to the sensor.'); controls(); };
$('refresh').onclick = () => { pendingRead = send('readSensor'); };
$('save').onclick = () => {
  if (!ready() || !dirty || staleDraft || saving || !$('settings').reportValidity()) return;
  const config = {}, parameters = {};
  for (const input of fields) { const k = input.dataset.key, v = Number(input.value); if (v !== baseline[k]) config[k] = v; }
  for (const k of ['sensitivity', 'regionFilter']) if ($(k).value !== '') parameters[k] = Number($(k).value);
  const regions = !$('writeRegions').checked ? [] : regionFields.map((inputs, i) => Object.fromEntries([
    ['id', i + 1], ...Object.entries(inputs).map(([k, input]) => [k, k === 'active' ? input.checked : Number(input.value)])
  ]));
  saving = true; feedback('Save submitted; waiting for radar acknowledgment.');
  saveRequest = send('saveSensor', { config, parameters, regions }); controls();
};
$('reset').onclick = () => viewer?.resetCamera(); $('fit').onclick = () => viewer?.fit();
window.addEventListener('pagehide', () => { disconnect(); cancelAnimationFrame(animation); viewer?.dispose(); });
controls();
