// A module consumes a fixed 64 KiB of WebAssembly memory. Reuse it across
// draws and consume the borrowed marks before asking for another pose.
const keys = (
  'slash impact critical block dodge heal miss ' +
  'inferno thunder glacier venom radiance eclipse tide rupture cyclone ' +
  'arrow fireball missile lance chain disc volley meteor blink ' +
  'rain storm snow fog wind waterfall fireflies petals aurora ' +
  'ward burning frozen stun bleed regen haste bind suspend ' +
  'level beacon rarity forge coins xp revive'
).split(' ');
const packs = ['combat', 'elemental', 'projectiles', 'environment', 'status', 'rewards'];
const surfaces = ['none', 'stone', 'water', 'meadow', 'snow'];
const palettes = ['native', 'jade', 'rose', 'solar', 'electric', 'violet'];
const defaults = Object.freeze({});
const version = 0x52465801;

function integer(n, label, max = 0xffffffff, min = 0) {
  if (!Number.isInteger(n) || n < min || n > max) throw new RangeError('Invalid ' + label);
  return n;
}
function color(p, index) {
  return p ? integer(p[index], 'RGB', 0xffffff) : 0;
}

export async function loadFX(source = new URL('./rift-fx.wasm', import.meta.url)) {
  if (typeof source === 'string' || source instanceof URL) {
    const response = await fetch(source);
    if (!response.ok) throw new Error('Unable to load Rift FX (' + response.status + ')');
    source = await response.arrayBuffer();
  }
  const { instance } = await WebAssembly.instantiate(source, {});
  const wasm = instance.exports;
  wasm._initialize();
  const memory = wasm.memory.buffer;
  const data = new DataView(memory);
  const decoder = new TextDecoder();
  const entries = new Map();
  let base = 0;
  for (let i = 0; i < keys.length; ++i) {
    const p = wasm.fx_info(i);
    if (!p) continue;
    const offset = data.getUint32(p + 4, true);
    const pack = packs[data.getUint32(p + 8, true)];
    if (data.getUint32(p, true) !== version || !pack || !offset || (base && base !== offset))
      throw new Error('Incompatible Rift FX module');
    base = offset;
    const name = decoder.decode(new Uint8Array(memory, data.getUint32(p + 28, true), data.getUint32(p + 32, true)));
    entries.set(keys[i], Object.freeze({
      id: keys[i], index: i, name, pack, impactMs: data.getUint32(p + 12, true),
      decayMs: data.getUint32(p + 16, true), endMs: data.getUint32(p + 20, true),
      loop: Boolean(data.getUint32(p + 24, true))
    }));
  }
  if (!base || base + 12 * 1024 > memory.byteLength) throw new Error('Missing Rift FX storage');
  const bytes = new Uint8Array(memory, base, 12 * 1024);
  const words = new Uint32Array(memory, base, 3 * 1024);
  const effects = Object.freeze([...entries.values()]);
  let ready = false, busy = false, omitted = false;
  let count = 0, particles = 0, dropped = 0, ground = 0, body = 0;
  let light = 0, gust = 0, lift = 0, x = null, y = null;

  function info(key) {
    const entry = entries.get(key);
    if (!entry) throw new RangeError('Effect unavailable in this module');
    return entry;
  }
  function pose(key, age, seed, o, flags) {
    if (busy) throw new Error('Mark stream in use');
    ready = omitted = false;
    count = particles = dropped = ground = body = light = gust = lift = 0;
    x = y = null;
    busy = true;
    try {
      const mirror = o.mirror ?? false;
      if (typeof mirror !== 'boolean') throw new TypeError('Invalid mirror');
      const palette = o.palette ?? 'native';
      const custom = Array.isArray(palette) || palette instanceof Uint32Array ? palette : null;
      if (custom && custom.length !== 6) throw new RangeError('Expected six RGB colors');
      const p = wasm.fx_sample(
        info(key).index, integer(age, 'age'), integer(seed, 'seed'), flags | (mirror ? 2 : 0),
        integer(surfaces.indexOf(o.surface ?? 'none'), 'surface'), integer(o.intensity ?? 255, 'intensity', 255),
        custom ? palettes.length : integer(palettes.indexOf(palette), 'palette'),
        integer(o.particles ?? 0xffffffff, 'particles'), integer(o.marks ?? 1024, 'marks', 1024),
        integer(o.sourceX ?? -110, 'sourceX', 192, -192), integer(o.sourceY ?? -32, 'sourceY', 192, -192),
        color(custom, 0), color(custom, 1), color(custom, 2), color(custom, 3), color(custom, 4), color(custom, 5)
      );
      if (!p || data.getUint32(p, true) !== version) throw new Error('Invalid Rift FX sample');
      const n = data.getUint32(p + 4, true);
      const g = data.getUint32(p + 8, true);
      const b = data.getUint32(p + 12, true);
      if (g > b || b > n || n > 1024) throw new RangeError('Invalid mark bounds');
      count = n;
      ground = g;
      body = b;
      particles = data.getUint32(p + 16, true);
      dropped = data.getUint32(p + 20, true);
      omitted = Boolean(data.getUint32(p + 24, true));
      light = data.getUint32(p + 28, true);
      gust = data.getInt32(p + 32, true);
      lift = data.getInt32(p + 36, true);
      if (data.getUint32(p + 48, true)) {
        x = data.getInt32(p + 40, true);
        y = data.getInt32(p + 44, true);
      }
      ready = true;
    } finally {
      busy = false;
    }
  }
  function each(layer, visit) {
    if (!ready) throw new Error('Call sample or contact first');
    if (busy) throw new Error('Mark stream in use');
    let start = 0, end = count;
    switch (layer) {
      case 'ground': end = ground; break;
      case 'body': start = ground; end = body; break;
      case 'front': start = body; break;
      case 'all': break;
      default: throw new RangeError('Invalid layer');
    }
    busy = true;
    try {
      for (let p = base + 12 * start, stop = base + 12 * end; p < stop; p += 12) {
        visit(data.getInt16(p, true), data.getInt16(p + 2, true), data.getUint8(p + 4),
          data.getUint8(p + 5), data.getUint32(p + 8, true), data.getUint8(p + 6),
          data.getUint8(p + 7) !== 0);
      }
    } finally {
      busy = false;
    }
  }
  return Object.freeze({
    effects, info, each,
    sample(key, ageMs, seed = 1, options = defaults) { pose(key, ageMs, seed, options, 0); },
    contact(key, elapsedMs, seed = 1, options = defaults) { pose(key, elapsedMs, seed, options, 1); },
    get count() { return count; }, get groundEnd() { return ground; }, get bodyEnd() { return body; },
    get particles() { return particles; }, get dropped() { return dropped; }, get omitted() { return omitted; },
    get light() { return light; }, get gust() { return gust; }, get lift() { return lift; },
    get projectileX() { return x; }, get projectileY() { return y; },
    get words() {
      if (!ready) throw new Error('Call sample or contact first');
      return words;
    },
    get bytes() {
      if (!ready) throw new Error('Call sample or contact first');
      return bytes;
    }
  });
}
