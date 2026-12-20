// One fixed-memory WebAssembly instance per independent stream.
// Reuse your callback. All coordinates are relative to the target's feet.
const moves = ['slash', 'impact', 'critical', 'block', 'dodge', 'heal', 'miss'];
const palettes = ['native', 'jade', 'rose', 'solar', 'electric', 'violet'];
const defaults = Object.freeze({});

function u32(value, name, max = 0xffffffff) {
  if (!Number.isInteger(value) || value < 0 || value > max) throw new RangeError('Invalid ' + name);
  return value;
}

export async function loadCombatFX(source = new URL('./rift-combat.wasm', import.meta.url)) {
  if (typeof source === 'string' || source instanceof URL) {
    const response = await fetch(source);
    if (!response.ok) throw new Error('Unable to load Rift Combat (' + response.status + ')');
    source = await response.arrayBuffer();
  }
  const { instance } = await WebAssembly.instantiate(source, {});
  const wasm = instance.exports;
  wasm._initialize();
  const data = new DataView(wasm.memory.buffer);
  const timings = moves.map((_, i) => {
    const p = wasm.combat_timing(i);
    return Object.freeze({
      impactMs: data.getUint32(p, true),
      decayMs: data.getUint32(p + 4, true),
      endMs: data.getUint32(p + 8, true)
    });
  });
  let base = 0, count = 0, ground = 0, body = 0, particles = 0, dropped = 0;
  let ready = false, reading = false, omitted = false;

  function reset() {
    if (reading) throw new Error('Finish the current mark stream before resampling');
    ready = omitted = false;
    count = particles = dropped = 0;
  }
  function read(p) {
    if (!p || data.getUint32(p, true) !== 1) throw new Error('Incompatible Rift Combat module');
    base = data.getUint32(p + 4, true);
    count = data.getUint32(p + 8, true);
    ground = data.getUint32(p + 12, true);
    body = data.getUint32(p + 16, true);
    if (ground > body || body > count || count > 320 || base + count*12 > data.byteLength)
      throw new Error('Invalid mark stream');
    particles = data.getUint32(p + 20, true);
    dropped = data.getUint32(p + 24, true);
    omitted = Boolean(data.getUint32(p + 28, true));
    ready = true;
  }
  function pose(move, age, seed, options, start) {
    reset();
    const mirror = options.mirror ?? false;
    if (typeof mirror !== 'boolean') throw new RangeError('Invalid mirror');
    read(wasm.combat_sample(
      u32(moves.indexOf(move), 'move'), u32(age, 'age'), u32(seed, 'seed'),
      start | (mirror ? 2 : 0), u32(palettes.indexOf(options.palette ?? 'native'), 'palette'),
      u32(options.particles ?? 0xffffffff, 'particles'), u32(options.marks ?? 320, 'marks', 320)
    ));
  }
  function each(layer, visit) {
    if (!ready) throw new Error('Call sample or contact first');
    if (reading) throw new Error('Finish the current layer before reading another');
    let start = 0, end = count;
    switch (layer) {
      case 'ground': end = ground; break;
      case 'body': start = ground; end = body; break;
      case 'front': start = body; break;
      case 'all': break;
      default: throw new RangeError('Invalid layer');
    }
    reading = true;
    try {
      for (let p = base + 12*start, limit = base + 12*end; p < limit; p += 12) {
        visit(data.getInt16(p, true), data.getInt16(p + 2, true),
              data.getUint8(p + 4), data.getUint8(p + 5), data.getUint32(p + 8, true),
              data.getUint8(p + 6), data.getUint8(p + 7) !== 0);
      }
    } finally {
      reading = false;
    }
  }
  return Object.freeze({
    sample(move, ageMs, seed = 1, options = defaults) { pose(move, ageMs, seed, options, 0); },
    contact(move, elapsedMs, seed = 1, options = defaults) { pose(move, elapsedMs, seed, options, 1); },
    variant(seed) {
      if (!ready) throw new Error('Call sample or contact first');
      reset();
      read(wasm.combat_variant(u32(seed, 'seed')));
    },
    timing(move) { return timings[u32(moves.indexOf(move), 'move')]; },
    each,
    get count() { return count; },
    get particles() { return particles; },
    get dropped() { return dropped; },
    get omitted() { return omitted; }
  });
}
