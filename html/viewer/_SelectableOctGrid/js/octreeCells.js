export const CELL_BYTES = 20; // 16-byte ID + RGBA8

// Little-endian ID: bits 127:126 reserved, 125:6 child path, 5:0 depth.
export function cellDepth(cells, at = 0) {
  return cells[at] & 63;
}

// Least significant bit of the used path at this depth.
function pathStart(depth) {
  return 126 - depth * 3;
}

export function cellChild(cells, level, at = 0) {
  const bit = pathStart(level + 1), byte = at + (bit >> 3), shift = bit % 8;
  let child = cells[byte] >> shift;
  if (shift > 5) child |= cells[byte + 1] << (8 - shift);
  return child & 7;
}

export function childID(parent, child) {
  const depth = cellDepth(parent) + 1;
  if (depth > 40) throw new Error('Maximum grid depth reached');
  const id = parent.slice();
  const bit = pathStart(depth), byte = bit >> 3, shift = bit % 8;
  id[byte] |= (child << shift) & 255;
  if (shift > 5) id[byte + 1] |= child >> (8 - shift);
  id[0] = (id[0] & 192) | depth;
  return id;
}

export function validateCellIDs(cells, maxLevel) {
  for (let at = 0; at < cells.length; at += CELL_BYTES) {
    const depth = cellDepth(cells, at);
    if (depth > maxLevel || (cells[at + 15] & 192)) throw new Error('Invalid grid cell ID');
    // Unused bits between the depth and the used path must be zero.
    const end = pathStart(depth);
    for (let bit = 6; bit < end;) {
      const n = Math.min(8 - (bit % 8), end - bit);
      if ((cells[at + (bit >> 3)] >> (bit % 8)) & ((1 << n) - 1))
        throw new Error('Noncanonical grid cell ID');
      bit += n;
    }
  }
}

// IDs stay as bytes, including paths crossing the 64-bit boundary and depth 40.
export function cellBox(grid, index) {
  const at = index * CELL_BYTES, center = [...grid.origin], size = [...grid.size];
  const depth = cellDepth(grid.cells, at);
  for (let level = 0; level < depth; ++level) {
    const child = cellChild(grid.cells, level, at);
    for (let axis = 0; axis < 3; ++axis) {
      center[axis] += size[axis] * ((child & (4 >> axis)) ? 0.25 : -0.25);
      size[axis] *= 0.5;
    }
  }
  return { id: grid.cells.subarray(at, at + 16), center, size,
    color: grid.cells.subarray(at + 16, at + CELL_BYTES) };
}
