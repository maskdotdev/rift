// Optional fixed-rate playback for repeating poses. This module runs only
// when asked to bake a clip. Never keep a borrowed Wasm view in the cache.
export function* prepareClip(fx, id, config = {}) {
  const { fps = 30, seed = 1, maxBytes = 4194304, ...options } = config;
  if (!Number.isInteger(fps) || fps < 1 || fps > 120) throw new RangeError('Invalid clip rate');
  if (!Number.isSafeInteger(maxBytes) || maxBytes < 0) throw new RangeError('Invalid clip budget');
  if (Array.isArray(options.palette) || options.palette instanceof Uint32Array) {
    if (options.palette.length !== 6) throw new RangeError('Expected six RGB colors');
    options.palette = options.palette.slice();
  }
  const { loop, endMs } = fx.info(id);
  const length = Math.ceil(endMs * fps / 1000);
  const frames = new Array(length);
  let bytes = 0;
  for (let i = 0; i < length; ++i) {
    const ageMs = Math.floor(i * 1000 / fps);
    fx.sample(id, ageMs, seed, options);
    if (fx.omitted) throw new RangeError('Incomplete clip pose');
    bytes += fx.count * 12;
    if (bytes > maxBytes) throw new RangeError('Clip exceeds mark storage budget');
    frames[i] = Object.freeze({
      ageMs, count: fx.count, groundEnd: fx.groundEnd, bodyEnd: fx.bodyEnd, omitted: false,
      particles: fx.particles, dropped: fx.dropped, words: fx.words.slice(0, 3 * fx.count),
      light: fx.light, gust: fx.gust, lift: fx.lift,
      projectileX: fx.projectileX, projectileY: fx.projectileY
    });
    yield i + 1;
  }
  return Object.freeze({
    id, loop, fps, endMs, length, bytes,
    at(ageMs) {
      if (!Number.isInteger(ageMs) || ageMs < 0 || ageMs > 0xffffffff)
        throw new RangeError('Invalid playback age');
      if (!loop && ageMs >= endMs) return null;
      return frames[Math.floor((ageMs % endMs) * fps / 1000)];
    }
  });
}

// For loading screens or workers. On a busy main thread, advance the
// iterator above a frame at a time and publish only its completed result.
export function bakeClip(fx, id, config) {
  const plan = prepareClip(fx, id, config);
  let next = plan.next();
  while (!next.done) next = plan.next();
  return next.value;
}
