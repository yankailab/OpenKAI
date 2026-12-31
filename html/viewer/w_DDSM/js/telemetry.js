/* The 0x74 and 0x64 feedback formats are normalized by w_DDSM to encoder counts. */
const modes = ['', 'Current', 'Speed', 'Position'];
const axes = ['', 'c', 's', 'p'];
const scale = { s: 1, c: 8 / 32767, p: 360 / 32767 };
const samples = [];

function canvasContext(canvas) {
  const ratio = window.devicePixelRatio || 1;
  const w = canvas.clientWidth, h = canvas.clientHeight;
  if (canvas.width !== Math.round(w * ratio) || canvas.height !== Math.round(h * ratio)) {
    canvas.width = Math.round(w * ratio);
    canvas.height = Math.round(h * ratio);
  }
  const ctx = canvas.getContext('2d');
  ctx.setTransform(ratio, 0, 0, ratio, 0, 0);
  ctx.clearRect(0, 0, w, h);
  return { ctx, w, h };
}

function drawDial(state, config) {
  const { ctx, w, h } = canvasContext($('#dial'));
  const limit = config ? Math.max(1, ...config.sRange.map(Math.abs)) : 100;
  const start = -Math.PI * 1.25, end = Math.PI * .25;
  const angle = rpm => -Math.PI / 2 + Math.max(-1, Math.min(1, rpm / limit)) * Math.PI * .75;
  const size = Math.min(w / 360, h / 315, 1.6);
  ctx.translate(w / 2, h / 2 + 15 * size);
  ctx.scale(size, size);
  ctx.textAlign = 'center';
  ctx.textBaseline = 'middle';
  function arc(from, to, color) {
    ctx.beginPath();
    ctx.arc(0, 0, 130, from, to, to < from);
    ctx.strokeStyle = color;
    ctx.lineWidth = 9;
    ctx.lineCap = 'round';
    ctx.stroke();
  }
  arc(start, end, '#243242');
  if (state) arc(angle(0), angle(state.s), '#64dcb5');
  ctx.font = '12px system-ui';
  for (let i = 0; i <= 40; i++) {
    const value = limit * (i - 20) / 20;
    const x = Math.cos(angle(value)), y = Math.sin(angle(value));
    const major = i % 5 === 0;
    ctx.strokeStyle = major ? '#8ea5b9' : '#46586b';
    ctx.lineWidth = major ? 2 : 1;
    ctx.beginPath();
    ctx.moveTo(x * 143, y * 143);
    ctx.lineTo(x * (major ? 153 : 148), y * (major ? 153 : 148));
    ctx.stroke();
    if (i % 10 === 0) {
      ctx.fillStyle = '#98adbf';
      ctx.fillText(value, x * 105, y * 105);
    }
  }
  ctx.fillStyle = '#e2edf6';
  ctx.font = '600 52px system-ui';
  ctx.fillText(state ? state.s : '—', 0, -4);
  ctx.font = '13px system-ui';
  ctx.fillStyle = '#98adbf';
  ctx.fillText('RPM', 0, 37);
  if (config?.mode === 2) {
    const a = angle(config.sTarget);
    ctx.fillStyle = '#ffba76';
    ctx.beginPath();
    ctx.arc(130 * Math.cos(a), 130 * Math.sin(a), 5, 0, 2 * Math.PI);
    ctx.fill();
    ctx.fillText('Target  ' + config.sTarget, 0, 94);
  }
}

function drawHistory() {
  const { ctx, w, h } = canvasContext($('#plot'));
  const key = $('#metric').value;
  const now = performance.now();
  const left = 48, width = w - left - 18, height = h - 40;
  const x = t => left + width * (1 - (now - t) / 20000);
  const values = samples.flatMap(p => [p[key], p.axis === key ? p.target : null]).filter(Number.isFinite);
  const limit = key === 'p' ? 360 : Math.max(key === 'c' ? .1 : 10, ...values.map(Math.abs));
  const min = key === 'p' ? 0 : -limit;
  const y = v => 14 + height * (limit - v) / (limit - min);
  ctx.font = '11px system-ui';
  ctx.fillStyle = '#8ba2b5';
  ctx.strokeStyle = '#233040';
  ctx.lineWidth = 1;
  for (let i = 0; i <= 4; i++) {
    const gx = left + width * i / 4, gy = 14 + height * i / 4;
    ctx.beginPath();
    ctx.moveTo(gx, 14);
    ctx.lineTo(gx, height + 14);
    ctx.moveTo(left, gy);
    ctx.lineTo(left + width, gy);
    ctx.stroke();
    ctx.textAlign = 'right';
    ctx.fillText(Number((limit + (min - limit) * i / 4).toFixed(2)), left - 8, gy + 4);
    ctx.textAlign = 'center';
    ctx.fillText(i === 4 ? 'Now' : (i * 5 - 20) + 's', gx, h - 4);
  }
  for (const target of [true, false]) {
    ctx.beginPath();
    let lastTime = 0;
    for (const p of samples) {
      const v = target ? (p.axis === key ? p.target : null) : p[key];
      if (v == null) { lastTime = 0; continue; }
      if (p.t - lastTime > 400 || !lastTime) ctx.moveTo(x(p.t), y(v));
      else ctx.lineTo(x(p.t), y(v));
      lastTime = p.t;
    }
    ctx.setLineDash(target ? [5, 5] : []);
    ctx.strokeStyle = target ? '#ffba76' : '#64dcb5';
    ctx.lineWidth = target ? 1.5 : 2;
    ctx.stroke();
  }
  if (!samples.length) {
    ctx.textAlign = 'center';
    ctx.font = '13px system-ui';
    ctx.fillText('Waiting for motor feedback', left + width / 2, 14 + height * .375);
  }
}

function showFeedback(status, config) {
  const state = status?.connected ? status : null;
  $('#serialState').textContent = status?.serialOpen == null ? 'Serial —' : status.serialOpen ? 'Serial open' : 'Serial closed';
  $('#serialState').classList.toggle('warning', status?.serialOpen === false);
  $('#tx').textContent = status ? 'TX ' + status.txCount + ' targets' : 'TX —';
  $('#tx').classList.toggle('active', !!status?.txActive);
  $('#rx').textContent = status ? 'RX ' + status.rxCount + ' valid · ' + status.rxBytes + ' B' : 'RX —';
  $('#rx').classList.toggle('active', !!state);
  $('#motor').classList.toggle('online', !!state);
  $('#motor').textContent = !status ? 'No motor connected' : status.findingID ? 'Finding motor…' :
    'ID ' + status.id + (state ? ' · ' + state.ageMs + ' ms ago' : ' · No feedback');
  $('#position').textContent = state ? (state.p * scale.p).toFixed(1) + '°' : '—';
  $('#current').textContent = state ? (state.c * scale.c).toFixed(3) + ' A' : '—';
  $('#temperature').textContent = state && state.temperature >= 0 ? state.temperature + ' °C' : '—';
  $('#reportedMode').textContent = modes[state?.mode] || '—';
  $('#fault').classList.toggle('error', !!status?.alarm);
  $('#fault').textContent = state || status?.alarm ?
    (state ? '' : 'Last ') + '0x' + status.errorCode.toString(16).padStart(2, '0') : '—';
  const t = performance.now();
  if ((state || status?.txActive) && config && (!samples.length || t - samples.at(-1).t >= 70)) {
    const axis = axes[config.mode];
    samples.push({ t, s: state?.s, c: state ? state.c * scale.c : null, p: state ? state.p * scale.p : null,
      axis, target: status.txActive ? config[axis + 'Target'] * scale[axis] : null });
  }
  while (samples.length && samples[0].t < t - 20000) samples.shift();
  drawDial(state, config);
  drawHistory();
}
