import { strict as assert } from 'node:assert';
import { readFile } from 'node:fs/promises';
import { resolve } from 'node:path';
import { pathToFileURL } from 'node:url';

const root = pathToFileURL(resolve(process.argv[2]) + '/');
const { loadCombatFX } = await import(new URL('rift-combat.mjs', root));
const bytes = await readFile(new URL('rift-combat.wasm', root));
const compiled = await WebAssembly.compile(bytes);
assert.deepEqual(WebAssembly.Module.imports(compiled), []);
const direct = await WebAssembly.instantiate(compiled);
assert.equal(direct.exports.memory.buffer.byteLength, 65536);
const fx = await loadCombatFX(bytes);
const data = await readFile(process.argv[3]);
let cursor = 0;
const word = () => { cursor += 2; return data.readUInt16LE(cursor - 2); };
let frames = 0, marks = 0;

function check(x,y,w,h,rgb,alpha,light) {
  assert.equal(x, data.readInt16LE(cursor));
  assert.equal(y, data.readInt16LE(cursor + 2));
  assert.equal(w, data[cursor + 4]);
  assert.equal(h, data[cursor + 5]);
  assert.equal(alpha, data[cursor + 6]);
  assert.equal(+light, data[cursor + 7]);
  assert.equal(rgb, data.readUInt32LE(cursor + 8));
  cursor += 12;
  ++marks;
}

assert.throws(() => fx.each('all', check));
assert.throws(() => fx.variant(8));
for (const kind of ['slash','impact','critical','block','dodge','heal','miss']) {
  const [impactMs,decayMs,endMs] = [word(),word(),word()];
  assert.deepEqual(fx.timing(kind), {impactMs,decayMs,endMs});
  for (const cap of [56,320]) {
    for (let age = 0; age <= endMs; ++age) {
      const opts = {mirror: !!(age & 1), palette: ['native','rose','jade'][age % 3], marks: cap};
      if (age < impactMs) fx.sample(kind, age, age*1193, opts);
      else fx.contact(kind, age-impactMs, age*1193, opts);
      const count = word(), ground = word(), body = word();
      assert.equal(fx.count, count);
      assert.equal(fx.omitted, false);
      assert.equal(fx.particles, data[cursor++]);
      assert.equal(fx.dropped, data[cursor++]);
      const start = cursor;
      fx.each('ground', check);
      assert.equal(cursor, start + 12*ground);
      fx.each('body', check);
      assert.equal(cursor, start + 12*body);
      fx.each('front', check);
      assert.equal(cursor, start + 12*count);
      if (age % 19 === 0) {
        fx.variant(23);
        fx.variant(age*1193);
        cursor = start;
        fx.each('all', check);
        assert.equal(cursor, start + 12*count);
      }
      ++frames;
    }
  }
}
assert.equal(cursor, data.length);
fx.contact('dodge', 0, 1, {marks:55});
assert.ok(fx.omitted && !fx.count);
fx.contact('slash', 0xffffffff);
assert.ok(!fx.omitted && !fx.count);
fx.contact('block', 0, 8, {particles:0});
assert.equal(fx.particles,0);
assert.ok(fx.count && fx.dropped);
assert.throws(() => fx.each('all', () => fx.contact('heal', 33)));
assert.throws(() => fx.each('all', () => fx.variant(42)));
assert.throws(() => fx.each('other', check));
for (const invalid of [
  () => fx.sample('bolt', 0), () => fx.contact('block', -1),
  () => fx.sample('dodge', 0, 1, {mirror: 1}), () => fx.sample('heal', 3.5),
  () => fx.sample('miss', 0, 0, {palette: 'wrong'}), () => fx.variant(-2),
]) {
  fx.contact('critical', 1);
  assert.throws(invalid, RangeError);
  assert.equal(fx.count,0);
  assert.throws(() => fx.each('all', check));
}
console.log(frames,'matching native frames,',marks,'mark comparisons,',bytes.length,'bytes, 64 KiB memory, no imports');
