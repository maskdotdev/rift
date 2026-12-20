// Every recorded mark and layer must equal a fresh sample at that tick.
import assert from 'node:assert/strict';
import {readFile} from 'node:fs/promises';
import {resolve} from 'node:path';
import {pathToFileURL} from 'node:url';
const dir=process.argv[2];
const url=file=>pathToFileURL(resolve(dir,file));
const {loadFX}=await import(url('rift-fx.mjs'));
const {bakeClip,prepareClip}=await import(url('clip.mjs'));
const fx=await loadFX(await readFile(url('rift-fx.wasm')));
for(const bad of [{fps:0},{fps:121},{fps:2.5},{maxBytes:1},{maxBytes:NaN},{marks:0}]){
  assert.throws(()=>bakeClip(fx,'ward',bad));
}
const colors=[0,0x010203,0x334444,0x447788,0x88bbff,0xffffff];
const options={fps:30,seed:29,palette:[...colors],mirror:true,surface:'water'};
const plan=prepareClip(fx,'frozen',options);
let step=plan.next();
assert.equal(step.value,1);
options.palette.fill(0);
options.surface='stone';
while(!step.done){
  fx.sample('missile',372);
  step=plan.next();
}
const frozen=step.value;
assert.throws(()=>frozen.at(-1));
assert.throws(()=>frozen.at(.1));
assert.throws(()=>frozen.at(0x100000000));
assert.equal(frozen.at(2400),frozen.at(0));
assert.equal(frozen.at(0),frozen.at(33));
assert.notEqual(frozen.at(0),frozen.at(34));
for(let i=0;i<frozen.length;i++){
  fx.sample('frozen',Math.floor(i*1000/30),29,{palette:colors,mirror:true,surface:'water'});
  assert.deepEqual(frozen.at(Math.ceil(i*1000/30)).words,fx.words.subarray(0,3*fx.count));
}
let frames=0,bytes=0;
for(const marks of [1024,144]){
  for(const e of fx.effects){
    const config={seed:29,fps:30,marks,surface:'water',intensity:225};
    const clip=bakeClip(fx,e.id,config);
    assert.equal(clip.length,Math.ceil(e.endMs*30/1000));
    if(!e.loop)assert.equal(clip.at(e.endMs),null);
    else assert.equal(clip.at(0xffffffff),clip.at(0xffffffff%e.endMs));
    let total=0;
    for(let i=0;i<clip.length;i++){
      const age=Math.floor(i*1000/30);
      fx.sample(e.id,age,config.seed,config);
      const tick=clip.at(Math.ceil(i*1000/30));
      assert.equal(tick.ageMs,age);
      assert(!tick.omitted && !fx.omitted);
      for(const key of ['groundEnd','bodyEnd','count','particles','dropped','light',
          'gust','lift','projectileX','projectileY'])assert.equal(tick[key],fx[key]);
      assert.deepEqual(tick.words,fx.words.subarray(0,3*fx.count));
      total+=tick.words.byteLength;
      ++frames;
    }
    assert.equal(clip.bytes,total);
    bytes+=total;
  }
}
console.log(JSON.stringify({effects:fx.effects.length,frames,bytes}));
