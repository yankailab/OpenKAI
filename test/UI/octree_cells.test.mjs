import assert from 'node:assert/strict';
import test from 'node:test';
import * as THREE from '../../html/viewer/w_SelectableOctGrid/vendor/three.module.min.js';
import { cellBox, CELL_BYTES, validateCellIDs } from '../../html/viewer/w_SelectableOctGrid/js/octreeCells.js';
import { childID, cellIDKey, decodeSelection, remapSelection, rootBounds, selectionGrid } from '../../html/viewer/w_SelectableOctGrid/js/gridSelection.js';
import { GridBoxes } from '../../html/viewer/w_SelectableOctGrid/js/gridBoxes.js';
import { GridCellPicker } from '../../html/viewer/w_SelectableOctGrid/js/gridCellPicker.js';
import { decodeFrame } from '../../html/viewer/w_SelectableOctGrid/js/protocol.js';
import { decodeFrame as decodeGeometryFrame } from '../../html/common/js/geometryProtocol.js';

const header = { origin: [0, 0, 0], size: [8, 8, 8], maxLevel: 40 };
const ids = (...values) => new Map(values.map(id => [cellIDKey(id), id]));

// Build the 128-bit format independently from the viewer's byte operations.
function encodedPath(path) {
  let packed = 0n;
  for (let level = 0; level < 40; ++level)
    packed = (packed << 3n) | BigInt(path[level] ?? 0);
  packed = (packed << 6n) | BigInt(path.length);
  return Uint8Array.from({ length: 16 }, (_, byte) => Number((packed >> BigInt(byte * 8)) & 255n));
}

test('cell IDs put depth after all forty path indices, through byte and 64-bit boundaries', () => {
  let id = new Uint8Array(16);
  const path = [];
  for (let depth = 0; depth <= 40; ++depth) {
    assert.deepEqual(id, encodedPath(path));
    const grid = selectionGrid(header, ids(id));
    validateCellIDs(grid.cells, 40);
    const box = cellBox(grid, 0);
    const expected = [0, 1, 2].map(axis =>
      path.reduce((sum, child, level) => sum + ((child & (4 >> axis)) ? 1 : -1) * 2 ** (1 - level), 0));
    assert.deepEqual(box.center, expected);
    assert.deepEqual(box.size, [8, 8, 8].map(value => value / 2 ** depth));
    if (depth === 40) break;
    const child = (depth * 5 + 3) % 8;
    path.push(child);
    id = childID(id, child);
  }
  assert.throws(() => childID(id, 0), /Maximum grid depth/);
  assert.equal(cellIDKey(encodedPath([5, 2])), '0200000000000000000000000000002a');
  assert.equal(cellIDKey(encodedPath(Array(40).fill(7))), 'e8ffffffffffffffffffffffffffff3f');
});

test('cell ID validation checks reserved, depth and every unused path bit', () => {
  for (let depth = 0; depth <= 40; ++depth) {
    const id = encodedPath(Array(depth).fill(7));
    const { cells } = selectionGrid(header, ids(id));
    assert.doesNotThrow(() => validateCellIDs(cells, depth));
    if (depth > 0) assert.throws(() => validateCellIDs(cells, depth - 1), /Invalid grid cell ID/);
    for (let bit = 6; bit < 126 - depth * 3; ++bit) {
      const invalid = cells.slice();
      invalid[bit >> 3] |= 1 << (bit % 8);
      assert.throws(() => validateCellIDs(invalid, 40), /Noncanonical grid cell ID/);
    }
    for (const reserved of [64, 128]) {
      const invalid = cells.slice();
      invalid[15] |= reserved;
      assert.throws(() => validateCellIDs(invalid, 40), /Invalid grid cell ID/);
    }
  }
  const invalid = new Uint8Array(CELL_BYTES);
  invalid[0] = 41;
  assert.throws(() => validateCellIDs(invalid, 40), /Invalid grid cell ID/);
});

test('selection commands preserve byte-order hex and remap nested or deeper selections', () => {
  const command = { vPorigin: ['0', '0', '0'], vRootCellSize: ['8', '8', '8'], nMaxLevel: 40,
    cellIDs: ['01000000000000000000000000000028', '0200000000000000000000000000002a'] };
  const selected = decodeSelection(command);
  assert.deepEqual([...selected.ids.values()], [encodedPath([5]), encodedPath([5, 2])]);
  const local = { origin: [2, -2, 2], size: [4, 4, 4], maxLevel: 40 };
  assert.deepEqual([...remapSelection(header, local, selected.ids).values()], [encodedPath([])]);
  assert.deepEqual([...remapSelection(header, { ...header, maxLevel: 1 }, ids(encodedPath([5, 2]))).values()],
    [encodedPath([5])]);
  assert.throws(() => decodeSelection({ ...command, cellIDs: ['40000000000000000000000000000000'] }),
    /Noncanonical grid cell ID/);
  const { nMaxLevel, ...missingDepth } = command;
  assert.throws(() => decodeSelection(missingDepth), /Invalid selection data/);
  assert.throws(() => decodeSelection({ ...command, nMaxLevel: null }), /Invalid selection data/);
});

test('grid level filtering, picking and loading use the low six bits of the ID', t => {
  const grid = selectionGrid(header, ids(encodedPath([]), encodedPath([5]), encodedPath([5, 2])));
  const boxes = new GridBoxes();
  const picker = new GridCellPicker({
    renderer: { domElement: { addEventListener() {}, removeEventListener() {} } },
    scene: new THREE.Scene(),
  });
  t.after(() => { picker.dispose(); boxes.dispose(); });
  boxes.update(grid, rootBounds(header), 1);
  boxes.setLevelRange(1, 1);
  assert.equal(boxes.geometry.instanceCount, 1);
  assert.deepEqual(boxes.getCell(0).id, encodedPath([5]));
  boxes.setLevelRange(0, 40);
  picker.configure([{ id: 1, name: 'grid', selectableGrid: true }]);
  picker.updateObject({ id: 1, boxes, visible: true }, { ...grid, timestamp: [10, 0] });
  const hit = picker.pickRay(new THREE.Ray(new THREE.Vector3(1, -1, 10), new THREE.Vector3(0, 0, -1)));
  assert.equal(hit.depth, 2);
  assert.deepEqual(hit.id, encodedPath([5, 2]));
  picker.updateObject({ id: 1, boxes, visible: true }, { ...grid, maxLevel: 1, timestamp: [20, 0] });
  picker.replaceSelection({ module: 'grid', vPorigin: ['0', '0', '0'], vRootCellSize: ['8', '8', '8'],
    nMaxLevel: 40, tStamp: '15', cellIDs: [cellIDKey(encodedPath([5, 2]))] });
  assert.deepEqual([...picker.sourceFor(1).selected.values()], [encodedPath([5])]);
  assert.equal(picker.commands()[0].cmd, 'setCellSelection');
  assert.equal(picker.commands()[0].nMaxLevel, 1);
  picker.replaceSelection({ module: 'grid', vPorigin: ['0', '0', '0'], vRootCellSize: ['8', '8', '8'],
    nMaxLevel: 1, tStamp: '30', cellIDs: [] });
  assert.equal(picker.count, 0, 'Load replaces local selections, including with an empty selection');
  assert.deepEqual(picker.commands()[0].cellIDs, [], 'Apply sends empty lists to clear backend selections');
});

test('selection replies retain their exact cells when geometry arrives later or has moved ahead', t => {
  const picker = new GridCellPicker({
    renderer: { domElement: { addEventListener() {}, removeEventListener() {} } },
    scene: new THREE.Scene(),
  });
  t.after(() => picker.dispose());
  picker.configure([{ id: 1, name: 'grid', selectableGrid: true }]);
  const object = { id: 1, visible: true };
  const oldHeader = { origin: [0, 0, 0], size: [8, 8, 8], maxLevel: 1 };
  const newHeader = { origin: [1, 1, 1], size: [8, 8, 8], maxLevel: 3 };
  const selected = encodedPath([5, 2, 7]), selectedIDs = ids(selected);
  const loaded = { module: 'grid', vPorigin: newHeader.origin.map(String),
    vRootCellSize: newHeader.size.map(String), nMaxLevel: 3, cellIDs: [cellIDKey(selected)] };
  const snapshot = (header, timestamp) => ({ ...selectionGrid(header, ids()), timestamp: [timestamp, 0] });
  picker.updateObject(object, snapshot(oldHeader, 100));
  for (const tStamp of [undefined, 200, '-1', '1.2', '18446744073709551616']) {
    assert.throws(() => picker.replaceSelection({ ...loaded, tStamp }), /Invalid selection timestamp/);
    assert.equal(picker.sourceFor(1).headerTimestamp, 100n);
    assert.equal(picker.count, 0);
  }
  assert.throws(() => picker.replaceSelection({ ...loaded, tStamp: '200', cellIDs: ['invalid'] }), /Invalid selected cell ID/);
  assert.equal(picker.sourceFor(1).headerTimestamp, 100n, 'invalid IDs must not advance the header clock');
  picker.replaceSelection({ ...loaded, tStamp: '200' });
  picker.updateObject(object, snapshot(oldHeader, 150));
  assert.deepEqual(picker.commands()[0], { ...loaded, cmd: 'setCellSelection' },
    'Apply must never send the temporary projection onto an older streamed root');
  picker.updateObject(object, snapshot(newHeader, 250));
  assert.deepEqual([...picker.sourceFor(1).selected.values()], [selected],
    'the arriving root restores exact authoritative cells, without a coarse round trip');
  const ahead = { origin: [2, 2, 2], size: [8, 8, 8], maxLevel: 4 };
  picker.updateObject(object, snapshot(ahead, 400));
  picker.replaceSelection({ ...loaded, tStamp: '350' });
  picker.updateObject(object, snapshot(newHeader, 375));
  assert.deepEqual([...picker.sourceFor(1).selected.keys()], [...remapSelection(newHeader, ahead, selectedIDs).keys()],
    'a newer stream projects directly from the reply, not through the previous display');
  assert.deepEqual(picker.commands()[0].vPorigin, ['2', '2', '2']);
  assert.equal(picker.sourceFor(1).headerTimestamp, 400n);
  picker.updateObject(object, snapshot({ ...ahead, origin: [100, 100, 100] }, 500));
  assert.equal(picker.count, 0);
  picker.updateObject(object, snapshot(newHeader, 600));
  assert.equal(picker.count, 0, 'later root changes cannot resurrect previously clipped cells');
  picker.configure([{ id: 1, name: 'grid', selectableGrid: true }]);
  picker.updateObject(object, snapshot(oldHeader, 1));
  assert.equal(picker.sourceFor(1).headerTimestamp, 1n, 'a new connection may use a lower boot clock');
  assert.equal(picker.commands()[0].nMaxLevel, 1);
  assert.deepEqual(picker.commands()[0].cellIDs, []);
});

test('version 8 frames decode the new IDs and all viewers reject earlier protocols', () => {
  const buffer = new ArrayBuffer(112 + CELL_BYTES * 2), view = new DataView(buffer);
  for (const [offset, value] of [
    [0, 0x38443357], [4, 8], [8, 3], [16, 1], [20, buffer.byteLength], [32, 1], [36, 2], [96, 40],
  ]) view.setUint32(offset, value, true);
  view.setFloat32(40, 1, true);
  view.setFloat32(44, 1, true);
  for (let axis = 0; axis < 3; ++axis) view.setFloat32(84 + axis * 4, 8, true);
  const expected = selectionGrid(header, ids(encodedPath([5, 2]), encodedPath(Array(40).fill(7))));
  new Uint8Array(buffer, 112).set(expected.cells);
  const decoded = decodeFrame(buffer, 'cells');
  assert.deepEqual(decoded.objects[0].grid.cells, expected.cells);
  assert.deepEqual(cellBox(decoded.objects[0].grid, 0).center, [1, -1, 1]);
  const pointBuffer = buffer.slice(0, 72), pointView = new DataView(pointBuffer);
  pointView.setUint32(8, 1, true);
  pointView.setUint32(20, pointBuffer.byteLength, true);
  pointView.setUint32(36, 0, true);
  for (const [decode, frame, type] of [
    [decodeFrame, buffer, 'cells'], [decodeFrame, pointBuffer, 'points'], [decodeGeometryFrame, pointBuffer, 'points'],
  ]) {
    const frameView = new DataView(frame);
    assert.doesNotThrow(() => decode(frame, type));
    for (let version = 1; version < 8; ++version) {
      frameView.setUint32(4, version, true);
      assert.throws(() => decode(frame, type), /Unsupported geometry protocol/);
      frameView.setUint32(0, 0x30443357 + version * 2 ** 24, true);
      assert.throws(() => decode(frame, type), /Unsupported geometry protocol/);
      frameView.setUint32(4, 8, true);
      assert.throws(() => decode(frame, type), /Unsupported geometry protocol/);
      frameView.setUint32(0, 0x38443357, true);
    }
  }
});
