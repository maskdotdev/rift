// Compare command lookup and sampling at exactly the same 30 Hz ticks.
// Excludes the identical upload and draw work on both paths.
import {readFile} from 'node:fs/promises';
import {resolve} from 'node:path';
import {pathToFileURL} from 'node:url';
import {cpus,release} from 'node:os';
import assert from 'node:assert/strict';
const dir=process.argv[2]??'out/starfall/web';
const url=file=>pathToFileURL(resolve(dir,file));
const {loadFX}=await import(url('rift-fx.mjs'));
const {bakeClip}=await import(url('clip.mjs'));
const fx=await loadFX(await readFile(url('rift-fx.wasm')));
const ids=['ward','burning','frozen','suspend'];
const count=10000, warmup=1000, fps=30, seed=29;
const cases=[];
for(const marks of [1024,144]) {
  const options=ids.map(id=>({fps,marks,seed,palette:id==='ward'?'violet':'native'}));
  const clips=ids.map((id,i)=>bakeClip(fx,id,options[i]));
  const bytes=clips.reduce((sum,c)=>sum+c.bytes,0);
  function run(n,cached) {
    const times=new Float64Array(count);
    let hash=0;
    for(let i=0;i<warmup+count;++i){
      const t=performance.now();
      for(let j=0;j<n;++j) {
        const index=(i+j)%4,clip=clips[index],age=i*17+j*43;
        let p;
        if(cached) p=clip.at(age);
        else {
          const tick=Math.floor((age%clip.endMs)*fps/1000);
          fx.sample(clip.id,Math.floor(tick*1000/fps),seed,options[index]);
          p=fx;
        }
        hash=(hash+p.count+p.groundEnd+p.bodyEnd+p.words[p.count*3-1])>>>0;
      }
      if(i>=warmup)times[i-warmup]=(performance.now()-t)*1000;
    }
    times.sort();
    const rank=p=>Number(times[Math.ceil(p*count)-1].toFixed(3));
    return {n,cached,p50_us:rank(.5),p95_us:rank(.95),p99_us:rank(.99),max_us:rank(1),hash};
  }
  const workloads=[];
  for(const n of marks===144?[64]:[1,6]) {
    const a=run(n,false),b=run(n,true);
    assert.equal(a.hash,b.hash);
    workloads.push(a,b);
  }
  cases.push({marks,bytes,workloads});
}
console.log(JSON.stringify({cpu:cpus()[0].model,host:release(),node:process.version,ids,fps,seed,count,warmup,cases},null,2));
