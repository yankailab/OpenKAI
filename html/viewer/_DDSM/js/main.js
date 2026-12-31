/* DDSM115 control and telemetry over the shared OpenKAI command socket. */
let config, state, session, lastReply, timer, running = false;
const query = new URLSearchParams(location.search);
if (location.hostname) $('#host').value = location.hostname;
if (query.has('cmdPort')) $('#cmdPort').value = query.get('cmdPort');

function viewerEndpoint(port) {
  const host = $('#host').value.trim().replace(/^\[|\]$/g, '');
  if (!$('#connection').reportValidity() || !host || /[\s/@?#\\]/.test(host))
    throw Error('Check the host, port and module.');
  const scheme = location.protocol === 'https:' ? 'wss' : 'ws';
  return scheme + '://' + (host.includes(':') ? '[' + host + ']' : host) + ':' + port + '/';
}

function message(text, error = false) {
  $('#message').textContent = text;
  $('#message').classList.toggle('error', error);
}

function send(cmd, fields = {}) {
  if (!session) return;
  if (['setMode', 'power', 'move', 'brake'].includes(cmd) && $('#allowNoFeedback').checked)
    fields.allowNoFeedback = true;
  if (!wsSendCmd({ cmd, module: $('#module').value.trim(), requestId: session, ...fields }))
    message('Could not send the command.', true);
}

function cmdReset() {
  clearInterval(timer);
  session = config = state = null;
  running = false;
  $('#allowNoFeedback').checked = false;
  samples.length = 0;
  updateControls();
  showFeedback(null, null);
  message('Connect to read the motor settings.');
}

function poll() {
  if (performance.now() - lastReply > 2000) {
    disconnectMotor();
    wsStop();
    message('No reply from the module. Check its name and connection.', true);
    return;
  }
  send(running ? 'keepAlive' : 'getStatus');
}

function disconnectMotor() {
  running = false;
  // An observer leaving does not own or cancel a launch-configured run.
  if (state?.standaloneNoFeedback) return;
  if (session && (state?.power || state?.move)) send('power', { on: false });
}

window.addEventListener('wscmdstatechange', () => {
  const open = wsSocket?.readyState === WebSocket.OPEN;
  $('#status').textContent = open ? 'Connected' : wsCmdActive() ? 'Connecting…' : 'Disconnected';
  $('#status').classList.toggle('online', open);
  for (const input of document.querySelectorAll('#connection input')) input.disabled = wsCmdActive();
  if (!open || session) return;
  session = Date.now().toString(36);
  lastReply = performance.now();
  send('getConfig');
  timer = setInterval(poll, 100);
});
$('#connection').onsubmit = event => { event.preventDefault(); wsInit(); };
$('#cmdDisconnect').addEventListener('click', disconnectMotor, true);
window.addEventListener('pagehide', disconnectMotor, true);
document.addEventListener('visibilitychange', () => { if (document.hidden) disconnectMotor(); });

function cmdHandler(event) {
  let reply;
  try { reply = JSON.parse(event.data); }
  catch { wsCmdLog('Invalid JSON reply'); return; }
  if (!session || reply.requestId !== session || reply.module !== $('#module').value.trim()) return;
  const { cmd, bSuccess, error, status } = reply;
  lastReply = performance.now();
  if (!['getStatus', 'keepAlive'].includes(cmd) || error) wsCmdLog(cmd + ' · ' + (error || 'OK'));
  if (!bSuccess) {
    if (cmd === 'setMode') $('#mode').value = config.mode;
    message(error || 'Command rejected', true);
  }
  if (!status) return;
  if (state && status.id !== state.id) samples.length = 0;
  const wasFinding = state?.findingID;
  if (state?.standaloneNoFeedback || status.standaloneNoFeedback)
    $('#allowNoFeedback').checked = !!status.standaloneNoFeedback;
  state = status;
  if (cmd === 'getConfig') {
    $('#address').open = !state.connected && !$('#allowNoFeedback').checked;
    $('#metric').value = axes[reply.config.mode];
  }
  if (reply.config && bSuccess) {
    config = reply.config;
    if (['getConfig', 'setConfig', 'selectID', 'setID'].includes(cmd)) loadFields();
    if (cmd === 'move' || cmd === 'setMode') $('#metric').value = axes[config.mode];
    if (['setMode', 'stop', 'gotoOrigin', 'brake'].includes(cmd) || (cmd === 'power' && !state.power)) loadTarget();
  }
  if (wasFinding && !state.findingID) {
    if (state.connected) send('getConfig');
    else message('No ID reply. Check the serial link and motor power.', true);
  }
  if (bSuccess && (cmd === 'move' || cmd === 'gotoOrigin')) running = state.move;
  if (running && !state.move) {
    running = false;
    message('Output stopped. Check the motor and command timeout.', true);
    send('getConfig');
  }
  const notices = {
    getConfig: state.standaloneNoFeedback ? 'Standalone output continues after disconnect. Use Stop or Escape to end it.' :
      state.serialOpen === false ? 'Serial port closed. Check the USB connection.' :
      state.connected ? 'Settings loaded.' : 'No feedback. Check the ID or use Find ID.',
    setConfig: 'Settings applied.', saveConfig: 'Launch configuration saved.',
    setMode: 'Mode requested. Check the reported mode.', stop: 'Stop requested.', brake: 'Brake requested.',
    move: 'Sending targets. Stop or press Escape to end output.', gotoOrigin: 'Moving to origin.',
    power: state.power ? 'Output enabled. Run sends the target.' : 'Output disabled.',
    setID: 'ID write requested. Check for feedback at the new ID.', selectID: 'Polling the selected ID.',
    findID: 'Looking for a single motor…'
  };
  if (bSuccess && notices[cmd]) message(notices[cmd]);
  if (cmd === 'move' && bSuccess) $('#slider').value = $('#target').value;
  updateControls();
  showFeedback(state, config);
}

function loadTarget() {
  const key = axes[config.mode];
  $('#mode').value = config.mode;
  $('#targetLabel').textContent = 'Target ' + modes[config.mode].toLowerCase() + (key === 's' ? ' (RPM)' : ' (raw)');
  const [min, max] = config[key + 'Range'];
  $('#min').textContent = min;
  $('#max').textContent = max;
  for (const input of [$('#target'), $('#slider')]) {
    input.min = min;
    input.max = max;
    input.value = config[key + 'Target'];
  }
}

function loadFields() {
  $('#motorID').value = config.id;
  for (const key of ['s', 'c', 'p']) {
    const range = config[key + 'Range'];
    $('#' + key + 'Min').value = range[0];
    $('#' + key + 'Max').value = range[1];
  }
  $('#aTarget').value = config.aTarget;
  $('#pOrigin').value = config.pOrigin;
  $('#timeout').value = config.tCmdTimeoutNs / 1e6;
  loadTarget();
}

function updateControls() {
  const busy = !config || state.findingID;
  const moving = !!state?.move;
  const enabled = !!state?.power;
  const mode = config?.mode ?? 2;
  const allow = $('#allowNoFeedback').checked;
  const canSend = state?.ready || (allow && state?.txReady);
  const unconfirmed = state?.txActive && !state.connected;
  $('#controls').disabled = busy;
  $('#params').disabled = busy || moving;
  $('#idFields').disabled = busy || moving || enabled;
  $('#addressValue').textContent = state ? '· ' + state.id : '';
  $('#allowNoFeedback').disabled = moving;
  $('#outputWarning').hidden = !allow;
  $('#mode').disabled = busy || moving || state.serialOpen === false || (!state.connected && !allow);
  $('#mode option[value="3"]').disabled = !state?.connected;
  $('#switchMode').hidden = $('#mode').disabled || (state.connected && mode === state.mode);
  $('#target').disabled = $('#slider').disabled = moving;
  $('#power').disabled = !enabled && !canSend;
  $('#power').textContent = enabled ? 'Disable output' : 'Enable output';
  $('#outputState').textContent = state?.standaloneNoFeedback ? (state.txActive ? 'Standalone · Sending' : 'Standalone · Waiting') :
    state?.txActive ? (unconfirmed ? 'Sending · No feedback' : 'Sending') :
    moving ? 'Starting…' : enabled ? 'Enabled' : 'Disabled';
  $('#outputState').classList.toggle('active', enabled);
  $('#outputState').classList.toggle('warning', !!unconfirmed);
  $('#run').disabled = !enabled || moving || !canSend;
  $('#stop').disabled = !enabled && !moving;
  $('#brake').hidden = mode !== 2;
  $('#brake').disabled = !canSend;
  $('#origin').hidden = mode !== 3;
  $('#origin').disabled = $('#run').disabled;
  $('#save').disabled = enabled;
  $('#setID').disabled = !state?.connected;
}

function stopMotor() {
  running = false;
  send('stop');
}
$('#allowNoFeedback').onchange = () => {
  if ($('#allowNoFeedback').checked) {
    $('#address').open = false;
    message('Confirm the ID and target before starting. Position mode requires feedback.');
  } else {
    message('Output requires live motor feedback.');
  }
  updateControls();
};
$('#target').oninput = () => { $('#slider').value = $('#target').value; };
$('#slider').oninput = () => { $('#target').value = $('#slider').value; };
$('#mode').onchange = $('#switchMode').onclick = () => send('setMode', { mode: Number($('#mode').value) });
$('#power').onclick = () => { running = false; send('power', { on: !state.power }); };
$('#run').onclick = () => {
  if ($('#target').reportValidity()) send('move', { on: true, mode: config.mode, target: $('#target').valueAsNumber });
};
$('#stop').onclick = stopMotor;
$('#brake').onclick = () => { running = false; send('brake'); };
$('#origin').onclick = () => send('gotoOrigin');
window.addEventListener('keydown', event => { if (event.key === 'Escape' && session) stopMotor(); });
$('#refresh').onclick = () => send('getConfig');
$('#save').onclick = () => send('saveConfig');
$('#apply').onclick = () => {
  for (const input of document.querySelectorAll('#params input, #target')) {
    if (!input.reportValidity()) return;
  }
  const patch = { aTarget: $('#aTarget').valueAsNumber, pOrigin: $('#pOrigin').valueAsNumber,
    tCmdTimeoutNs: $('#timeout').valueAsNumber * 1e6, [axes[config.mode] + 'Target']: $('#target').valueAsNumber };
  for (const key of ['s', 'c', 'p'])
    patch[key + 'Range'] = [$('#' + key + 'Min').valueAsNumber, $('#' + key + 'Max').valueAsNumber];
  send('setConfig', { config: patch });
};
$('#selectID').onclick = () => {
  if ($('#motorID').reportValidity()) send('selectID', { id: $('#motorID').valueAsNumber });
};
$('#findID').onclick = () => {
  if (confirm('Only one motor may be connected. Query its ID?')) send('findID', { singleMotor: true });
};
$('#setID').onclick = () => {
  const id = $('#motorID').valueAsNumber;
  if ($('#motorID').reportValidity() && confirm('Write ID ' + id + ' to the only motor on the bus? This changes the motor permanently.'))
    send('setID', { id, singleMotor: true });
};
$('#metric').onchange = drawHistory;
window.addEventListener('resize', () => showFeedback(state, config));
cmdReset();
