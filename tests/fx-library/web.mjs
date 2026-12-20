import assert from 'node:assert/strict';
import { readFile } from 'node:fs/promises';
import { resolve } from 'node:path';
import { pathToFileURL } from 'node:url';

const [folder, path] = process.argv.slice(2);
const { loadFX } = await import(pathToFileURL(resolve(folder, 'rift-fx.mjs')));
async function open(pack) {
  const bytes = await readFile(resolve(folder, 'rift-fx' + (pack ? '-' + pack : '') + '.wasm'));
  assert.deepEqual(WebAssembly.Module.imports(new WebAssembly.Module(bytes)), []);
  return loadFX(bytes);
}
const packs = ['combat', 'elemental', 'projectiles', 'environment', 'status', 'rewards'];
const colors = ['native','jade','rose','solar','electric','violet',[1,224,0x334455,0xabcdef,0xfdecaa,0xfffff1]];
const materials = ['none', 'stone', 'water', 'meadow', 'snow'];
const all = await open();
const split = await Promise.all(packs.map(open));
assert.equal(all.effects.length, 50);
for (const [index, fx] of split.entries()) {
  const pack = packs[index];
  assert.deepEqual(fx.effects, all.effects.filter(e => e.pack === pack));
  assert.throws(() => fx.sample(pack === 'status' ? 'slash' : 'ward', 0), RangeError);
}
assert.throws(() => all.bytes);
assert.throws(() => all.each('all', () => {}));
all.sample('glacier', 653, 780, { surface:'water' });
const first = all.bytes;
assert.equal(first.buffer.byteLength,65536);
assert(all.count > 0);
assert.throws(() => all.each('bad', () => {}),RangeError);
assert.throws(() => all.each('body', () => all.sample('burning', 10)),/in use/);
assert.throws(() => all.each('front', () => all.each('body', () => {})),/in use/);
let cursor = 0;
for (const layer of ['ground','body','front']) {
  all.each(layer,(x,y,w,h,rgb,a,light) => {
    const d = new DataView(first.buffer, first.byteOffset + (cursor++) * 12);
    assert.deepEqual([x,y,w,h,rgb,a,light],[d.getInt16(0,true),d.getInt16(2,true),d.getUint8(4),
      d.getUint8(5),d.getUint32(8,true),d.getUint8(6),!!d.getUint8(7)]);
  });
  assert.equal(cursor,layer === 'ground'? all.groundEnd : layer==='body'? all.bodyEnd : all.count);
}
for(const args of [['wrong',100], ['storm',NaN], ['slash',1,-1],['ward',.5],
    ...[{marks:1025},{mirror:1},{intensity:300},{sourceX:-193},{particles:-1},{palette:'bogus'},
        {palette:[1,2]},{palette:[1,2,3,4,5,16777216]},{surface:'lava'}].map(o=>['arrow',1,1,o])]) {
  assert.throws(()=>all.sample(...args));
  assert.equal(all.count,0);
  assert.throws(()=>all.bytes);
}
all.sample('arrow',123,1,{marks:143});
assert(all.omitted && all.count===0);
assert.deepEqual([all.light,all.gust,all.lift,all.projectileX,all.projectileY],[0,0,0,null,null]);
all.sample('arrow',123,1,{intensity:0});
assert(!all.omitted && all.count===0);
assert.deepEqual([all.light,all.gust,all.lift,all.projectileX,all.projectileY],[0,0,0,null,null]);
const data = await readFile(path);
let cases=0, marks=0, offset=0;
while(offset < data.length) {
  const values = new Uint32Array(data.buffer,data.byteOffset+offset,28);
  const [index,age,seed,flags,ground,intensity,palette,particles,cap,sx,sy,n,g,b,used,dropped,
    omitted,light,gust,lift,x,y,active,impact,decay,end,loop,pack]=values;
  offset+=values.byteLength;
  const e=all.effects[index];
  assert.deepEqual([e.index,e.impactMs,e.decayMs,e.endMs,e.loop,e.pack],[index,impact,decay,end,!!loop,packs[pack]]);
  const options={mirror:!!(flags&2),surface:materials[ground],intensity,palette:colors[palette],
    particles,marks:cap,sourceX:sx|0,sourceY:sy|0};
  for(const fx of [all,split[pack]]){
    fx[flags&1?'contact':'sample'](e.id,age,seed,options);
    const label=e.id+' @ '+age+' seed '+seed;
    assert.deepEqual([fx.count,fx.groundEnd,fx.bodyEnd,fx.particles,fx.dropped,fx.omitted,fx.light,
      fx.gust,fx.lift,fx.projectileX,fx.projectileY],
      [n,g,b,used,dropped,!!omitted,light,gust|0,lift,active?(x|0):null,active?(y|0):null],label);
    assert.equal(data.compare(fx.bytes,0,n*12,offset,offset+n*12),0,label);
    if(fx===all)assert.equal(fx.bytes,first);
  }
  offset+=12*n;
  ++cases;
  marks+=n;
}
assert.equal(cases,11600);
assert.equal(offset,data.length);
console.log(JSON.stringify({cases,marks,modules:7,wasmMemory:first.buffer.byteLength}));
