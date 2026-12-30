// Pure VM regression of the actual controller: no browser, WebGL, or network.
// node --experimental-vm-modules test/UI/afm711_controls.test.mjs
import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import vm from 'node:vm';
class Element {
  constructor(tag = 'input') {
    this.tagName = tag.toUpperCase(); this.children = []; this.options = []; this.dataset = {};
    this.value = ''; this.checked = false; this.disabled = false; this.listeners = {};
    this.classList = { toggle() {} };
  }
  append(...children) { this.children.push(...children); }
  add(option) { this.options.push(option); }
  addEventListener(event, callback) { this.listeners[event] = callback; }
  replaceChildren(...children) { this.children = children; }
  reportValidity() { return true; }
}
const elements = new Map();
const get = id => { if (!elements.has(id)) elements.set(id, new Element()); return elements.get(id); };
const fields = ['sensorId','sortIndex','outputType'].map(key => {
  const e = new Element(key === 'sensorId' ? 'input' : 'select'); e.dataset.key = key;
  e.options = [0,1,2].map(n => ({ value: String(n) })); return e;
});
get('module').value = 'radar'; get('port').value = '7890';
const sockets = [], intervals = [];
class Socket {
  static OPEN = 1;
  constructor() { this.readyState = 0; this.sent = []; sockets.push(this); }
  send(text) { this.sent.push(JSON.parse(text.slice(0,-3))); }
  close() { this.readyState = 3; this.onclose?.(); }
  open() { this.readyState = 1; this.onopen(); }
}
const context = vm.createContext({
  document: { getElementById: get, querySelectorAll: () => fields,
    createElement: tag => new Element(tag), createTextNode: text => text, createDocumentFragment: () => new Element('fragment') },
  window: { addEventListener() {} }, location: { hostname: '127.0.0.1', protocol: 'http:' },
  crypto: { randomUUID: () => 'client' }, performance: { now: () => 1000 },
  Option: class { constructor(text,value) { this.text = text; this.value = value; } },
  WebSocket: Socket, structuredClone, requestAnimationFrame: () => 1, cancelAnimationFrame() {},
  setInterval: fn => { intervals.push(fn); return intervals.length; }, clearInterval() {}, console,
});
const protocol = new vm.SourceTextModule(await fs.readFile(new URL('../../html/viewer/w_AFM711/js/protocol.js', import.meta.url),'utf8'), { context });
const viewer = new vm.SyntheticModule(['Viewer3D'], function() {
  this.setExport('Viewer3D', class { configure() {} clear() {} dispose() {} });
}, { context });
const main = new vm.SourceTextModule(await fs.readFile(new URL('../../html/viewer/w_AFM711/js/main.js', import.meta.url),'utf8'), { context });
await main.link(name => name.endsWith('protocol.js') ? protocol : viewer); await main.evaluate();
const connect = () => { get('connection').listeners.submit({ preventDefault() {} }); sockets.at(-1).open(); return sockets.at(-1); };
const socket = connect();
assert.deepEqual(socket.sent.map(m => m.cmd), ['getConfig']);
const observed = { protocol:1, module:'radar', ok:true, connected:true, stateFresh:true,
  config:{ sensorId:0, sortIndex:1, outputType:1 }, state:{sensorId:0}, sensorId:0,
  firmware:[], parameters:{}, regions:[], stats:{}, save:{status:'idle'} };
socket.onmessage({ data:JSON.stringify({ ...observed, cmd:'getConfig', requestId:socket.sent[0].requestId }) });
assert(!get('fields').disabled);
fields[1].value = '2'; get('settings').oninput();
let prevented = false; get('settings').onsubmit({preventDefault(){prevented=true;}}); assert(prevented);
assert.equal(socket.sent.length,1,'editing and Enter must not send configuration');
get('save').onclick();
assert.equal(socket.sent.length,2); assert.equal(socket.sent[1].cmd,'saveSensor');
assert.deepEqual(socket.sent[1].config,{sortIndex:2}); assert.deepEqual(socket.sent[1].regions,[]);
get('save').onclick(); assert.equal(socket.sent.length,2,'pending save must not be resent');
get('stop').onclick();
const second = connect();
assert(second.sent.every(m => m.cmd !== 'saveSensor'),'reconnect must never retry a save');
console.log('AFM711 local draft, explicit save, double-click, and reconnect tests passed');
