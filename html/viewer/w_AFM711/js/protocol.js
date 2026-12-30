// The only supported viewer contract. No legacy envelope or binary fallback.
export const VERSION = 1;
export function request(cmd, module, requestId, payload = {}) {
  return JSON.stringify({ ...payload, cmd, module, requestId, protocol: VERSION }) + 'EOJ';
}
export function receiver(onMessage) {
  let buffer = '', index = 0, depth = 0, quoted = false, escaped = false;
  return chunk => {
    if (typeof chunk !== 'string') throw Error('Expected a text response');
    buffer += chunk;
    if (buffer.length > 2 * 1024 * 1024) throw Error('Response exceeds 2 MiB');
    while (buffer.length) {
      if (!index) {
        buffer = buffer.trimStart();
        if (!buffer) return;
        if (buffer[0] !== '{') throw Error('Invalid response framing');
      }
      let end = 0;
      while (index < buffer.length) {
        const c = buffer[index++];
        if (quoted) {
          if (escaped) escaped = false;
          else if (c === '\\') escaped = true;
          else if (c === '"') quoted = false;
        } else if (c === '"') quoted = true;
        else if (c === '{') ++depth;
        else if (c === '}' && --depth === 0) { end = index; break; }
      }
      if (!end) return;
      const value = JSON.parse(buffer.slice(0, end));
      buffer = buffer.slice(end); index = depth = 0; quoted = escaped = false;
      onMessage(value);
    }
  };
}
export function freshScan(message, received, now) {
  return message?.connected === true && message.scan?.timestamp > 0 &&
    Number.isFinite(message.scan.ageMs) && message.scan.ageMs + now - received < 1500;
}
export function geometry(objects, type) {
  const points = [], colors = [];
  for (const o of objects) {
    if (![o.longitudinal, o.lateral, o.vLong, o.vLat].every(Number.isFinite)) continue;
    const color = o.dynamic === 1 ? [255, 135, 113] : o.dynamic === 2 ? [100, 220, 181] : [114, 183, 246];
    points.push(o.longitudinal, -o.lateral, 0); colors.push(...color);
    if (type === 'lines') { points.push(o.longitudinal + o.vLong, -o.lateral - o.vLat, 0); colors.push(...color); }
  }
  const bounds = [Infinity, Infinity, Infinity, -Infinity, -Infinity, -Infinity];
  for (let i = 0; i < points.length; i++) {
    bounds[i % 3] = Math.min(bounds[i % 3], points[i]);
    bounds[3 + i % 3] = Math.max(bounds[3 + i % 3], points[i]);
  }
  return { type, objects: points.length ? [{ id: 1, count: points.length / 3, pointSize: 10,
    positions: new Float32Array(points), colors: new Uint8Array(colors), bounds }] : [] };
}
