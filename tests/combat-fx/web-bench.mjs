// The optional JS interface, including the cost of reading every mark.
// This measures a Node process. No browser, painter or GL context is involved.
import {readFile} from 'node:fs/promises';
import {resolve} from 'node:path';
import {pathToFileURL} from 'node:url';
import {gzipSync} from 'node:zlib';

const root = pathToFileURL(resolve(process.argv[2]) + '/');
const {loadCombatFX} = await import(new URL('rift-combat.mjs', root));
const moduleBytes = await readFile(new URL('rift-combat.wasm', root));
const js = await readFile(new URL('rift-combat.mjs', root));
const fx = await loadCombatFX(moduleBytes);
const warmup = 960;
const n = 3200;
let digest = 0;
function visit(x, y, w, h, rgb, alpha, light) {
  digest = (digest + x + y + w * h + rgb + alpha + (light ? 1 : 0)) | 0;
}
function summarize(us) {
  us.sort();
  const percentile = p => +us[Math.ceil(n*p/100)-1].toFixed(3);
  return {n, p50_us:percentile(50), p95_us:percentile(95), p99_us:percentile(99), max_us:percentile(100)};
}
function run(effect, instances, readMarks) {
  const us = new Float64Array(n);
  const options = {marks:instances === 64 ? 56 : 320, mirror:false};
  let peak = 0;
  for (let i=0; i<n+warmup; ++i) {
    options.mirror = !!(Math.floor(i/160) & 1);
    const age = i*17%160;
    const start = performance.now();
    fx.contact(effect, age, 41, options);
    let count = fx.count;
    if (readMarks) fx.each('all',visit);
    for (let j=1; j<instances; ++j) {
      fx.variant(41 + j);
      count += fx.count;
      if (readMarks) fx.each('all',visit);
    }
    const end = performance.now();
    if (fx.omitted || !count || (instances<64 && fx.dropped)) throw Error('Unexpected omission');
    if (i >= warmup) us[i-warmup]=(end-start)*1000;
    peak = Math.max(peak,count);
  }
  return {peak, ...summarize(us)};
}
const workloads = [];
for (const instances of [1,16,64]) {
  for (const effect of ['slash','impact','critical','block','dodge','heal','miss']) {
    workloads.push({effect, instances, sample:run(effect,instances,false), stream:run(effect,instances,true)});
  }
}
const sizes = b => ({bytes:b.length, gzip_9:gzipSync(b,{level:9}).length});
console.log(JSON.stringify({node:process.version, os:process.platform, arch:process.arch,
  wasm:sizes(moduleBytes), js:sizes(js), warmup, peak_rss_bytes:process.resourceUsage().maxRSS*1024,
  digest, workloads},null,2));
