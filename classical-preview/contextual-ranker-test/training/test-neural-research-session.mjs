import assert from 'node:assert/strict';
import {createNeuralResearchSession} from './neural-research-session.mjs';
const t={'embedding.weight':new Float32Array(3*64),'region.weight':new Float32Array(3*8),
 'out.weight':new Float32Array(64*128),'out.bias':new Float32Array(64)};
for(const suffix of ['', '_reverse']){
 for(const [name,n] of Object.entries({'weight_ih_l0':256*72,'weight_hh_l0':256*64,'bias_ih_l0':256,'bias_hh_l0':256}))
  t['rnn.'+name+suffix]=new Float32Array(n);
}
const model={inventory:'CWN 2.0',encoder:{ids:new Map([['行',2]]),t},
 words:new Map([['行',{center:new Float64Array(64),classes:['sample'],features:[],rows:[]} ]])};
const row=version=>({version,encoderSha256:'a'.repeat(64),rankSha256:'b'.repeat(64),model,assertionsEnabled:false});
const query={text:'𠀀行，行',start:2,end:3};
let reads=0,mode='v1',releases=[];
const session=createNeuralResearchSession(async()=>{
 reads++;
 if(mode==='error')throw Error('Storage corrupted');
 if(mode==='empty')return null;
 if(mode==='delay')return new Promise(resolve=>releases.push(resolve));
 return row(mode);
});
const first=await session.lookup(query);
assert.equal(first.bundle.version,'v1');
assert.deepEqual(first.result.selection,{start:2,end:3,text:'行'});
assert.equal(first.result.semantic.candidates[0].id,'sample');
assert.equal(first.result.semantic.assertion,null);
assert.equal(first.assertion,null);
await session.lookup({...query,start:4,end:5});assert.equal(reads,1);
await assert.rejects(session.lookup({...query,start:1,end:3}),/splits/);
assert.equal(reads,1);
session.invalidate();mode='v2';
assert.equal((await session.lookup(query)).bundle.version,'v2');
session.invalidate();mode='delay';
const a=session.lookup(query),b=session.lookup({...query,start:4,end:5});
await Promise.resolve();
assert.equal(releases.length,1);releases.shift()(row('v3'));
assert.equal(await a,null);
assert.equal((await b).result.selection.start,4);
session.invalidate();
const stale=session.lookup(query);
await Promise.resolve();
const finish=releases.shift();
session.invalidate();mode='v4';
const fresh=await session.lookup(query);finish(row('stale'));
assert.equal(await stale,null);assert.equal(fresh.bundle.version,'v4');
assert.equal((await session.lookup(query)).bundle.version,'v4');
session.invalidate();mode='error';
const bad=await session.lookup(query);
assert.equal(bad.bundle.status,'unavailable');assert.equal(bad.result.semantic,null);
session.invalidate();mode='empty';
const empty=await session.lookup(query);
assert.equal(empty.bundle.status,'not-installed');assert.equal(empty.result.semantic,null);
assert.equal(empty.assertion,null);
const unsafe=createNeuralResearchSession(async()=>({...row('v1'),assertionsEnabled:true}));
assert.equal((await unsafe.lookup(query)).bundle.status,'unavailable');
console.log('Neural research session cache, offsets, invalidation and fallback passed');
