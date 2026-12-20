// Timing only the sampler and optional JS traversal. No browser or GPU.
import { readFile } from 'node:fs/promises';
import { resolve } from 'node:path';
import { pathToFileURL } from 'node:url';
import { gzipSync } from 'node:zlib';
import { cpus, release } from 'node:os';
const dir = resolve(process.argv[2] ?? 'out/starfall/web');
const count = Number(process.argv[3] ?? 10000);
if (!Number.isInteger(count) || count < 100 || count > 100000) throw new RangeError('Invalid count');
const file = name => readFile(resolve(dir, name));
const { loadFX } = await import(pathToFileURL(resolve(dir, 'rift-fx.mjs')));
const bytes = await file('rift-fx.wasm');
const fx = await loadFX(bytes);
const js = await file('rift-fx.mjs');
const warmup = 1000;
const times = new Float64Array(count);
let hash = 0;
function consume(x,y,w,h,rgb,a,light) {
  hash = (hash + x + y + w + h + rgb + a + Number(light)) >>> 0;
}
function measure(targets, visit) {
  const o = { surface:'water', marks:targets===64 ? 144 : 1024 };
  let total=0;
  for(let i=0;i<count+warmup;++i) {
    const e=fx.effects[i % fx.effects.length];
    const t=e.loop? i*17 : e.impactMs + (i*17)%160;
    const start=performance.now();
    for(let n=0;n<targets;++n){
      fx.sample(e.id,t,n+41,o);
      if(fx.omitted)throw new Error('Omitted '+e.id);
      if(visit)fx.each('all',consume);
      total+=fx.count;
    }
    const end=performance.now();
    if(i>=warmup)times[i-warmup]=(end-start)*1000;
  }
  times.sort();
  const p=n=>Number(times[Math.ceil(n*count)-1].toFixed(3));
  return { targets, visit, p50_us:p(.5), p95_us:p(.95), p99_us:p(.99), max_us:p(1), marksIncludingWarmup:total };
}
const workloads = [];
for(const n of [1,6,64]) for(const visit of [false,true]) workloads.push(measure(n,visit));
console.log(JSON.stringify({host:[cpus()[0].model,process.platform,process.arch,release()],node:process.version,
  wasmBytes:bytes.length,jsBytes:js.length,gzipBytes:gzipSync(bytes,{level:9}).length+gzipSync(js,{level:9}).length,
  warmup,count,wasmMemory:fx.bytes.buffer.byteLength,rss:process.memoryUsage().rss,hash,workloads},null,2));
