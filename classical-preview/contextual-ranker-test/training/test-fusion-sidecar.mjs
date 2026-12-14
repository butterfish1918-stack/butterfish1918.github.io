import fs from 'node:fs';
import assert from 'node:assert/strict';
import {performance} from 'node:perf_hooks';
import {GRAMMAR_KEYS,grammarVector} from './fusion-grammar.mjs';
import {loadStatic,rankStatic} from './static-sidecar.mjs';
import {loadFusion,rankFusion} from './fusion-sidecar.mjs';
assert.equal(GRAMMAR_KEYS.length,87);
const boundary=[[10,0,0,0],[0,10,0,0],[0,10,0,0],[0,0,10,0]];
const pos=Array.from({length:4},()=>Array(16).fill(0));
const v=grammarVector(boundary,pos,1,3);
assert.equal(v[GRAMMAR_KEYS.indexOf('target:NOUN')],1/16);
assert.equal(v[GRAMMAR_KEYS.indexOf('boundary:conflict')],1);
assert.equal(v[GRAMMAR_KEYS.indexOf('boundary:constraint-cost')],1);
assert.equal(v[GRAMMAR_KEYS.indexOf('L2:missing')],1);
assert.equal(v[GRAMMAR_KEYS.indexOf('R2:missing')],1);
const raw={format:'athenaeum-fusion-student-research',schema:1,inventory:'CWN 2.0',assertionsEnabled:false,lexicalCap:256,teacherMix:.25,denseScale:1,windows:[3,8,24],grammarScale:2,grammarKeys:GRAMMAR_KEYS,jointSha256:'a'.repeat(64),normalization:{converter:'opencc-python-reimplemented',version:'0.1.7',configuration:'t2s',sha256:'b'.repeat(64)},table:{characters:['甲'],dimensions:32,scale:.1,int8Base64:btoa('\0'.repeat(32))},words:[{word:'甲',classes:['a','b'],features:['@grammar:85'],rows:[{scale:.1,intercept:0,weights:[[0,10]]}]}]};
const model=loadStatic(raw,{grammarKeys:GRAMMAR_KEYS});
assert.equal(rankStatic(model,'甲','<甲>',v).candidates[0].id,'b');
assert.equal(rankStatic(model,'甲','<甲>').candidates.length,0);
assert.throws(()=>loadStatic(raw));
assert.throws(()=>loadStatic({...raw,grammarScale:1},{grammarKeys:GRAMMAR_KEYS}));
const buffer=new ArrayBuffer(1);
const hex=async b=>Array.from(new Uint8Array(await crypto.subtle.digest('SHA-256',b)),v=>v.toString(16).padStart(2,'0')).join('');
const digest=await hex(buffer);
await assert.rejects(()=>loadFusion({...raw,normalization:{...raw.normalization,sha256:digest}},buffer,buffer),/checkpoint mismatch/);
await assert.rejects(()=>loadFusion({...raw,jointSha256:digest},buffer,buffer),/normalization table mismatch/);
assert.throws(()=>loadStatic({...raw,normalization:{...raw.normalization,sha256:undefined}},{grammarKeys:GRAMMAR_KEYS}));
const [modelPath,jointPath,normPath,fixturePath,reportPath]=process.argv.slice(2);
if(modelPath){
 const t=performance.now();
 const bytes=fs.readFileSync(jointPath);
 const bundle=await loadFusion(JSON.parse(fs.readFileSync(modelPath,'utf8')),bytes.buffer.slice(bytes.byteOffset,bytes.byteOffset+bytes.byteLength),Uint8Array.from(fs.readFileSync(normPath)).buffer);
 const loadMs=performance.now()-t;
 const cases=JSON.parse(fs.readFileSync(fixturePath,'utf8'));
 let agree=0,correct=0,refCorrect=0,maxError=0,nearTieChanges=0;
 const times=[];
 for(const c of cases){
  const t=performance.now(),out=rankFusion(bundle,c.word,c.text);times.push(performance.now()-t);
  assert.equal(out.assertion,null);
  const p=new Map(out.candidates.map(x=>[x.id,x.score]));assert.equal(p.size,c.probabilities.length);
  let error=0;for(const [id,value] of c.probabilities){assert(p.has(id));error=Math.max(error,Math.abs(p.get(id)-value));}
  maxError=Math.max(maxError,error);
  const best=out.candidates[0]?.id,ref=c.probabilities[0][0];
  agree+=+(best===ref);correct+=+(best===c.gold);refCorrect+=+(ref===c.gold);
  if(best!==ref){assert(c.probabilities[0][1]-c.probabilities[1][1]<=2*error+1e-8);nearTieChanges++;}
 }
 assert(maxError<.001);
 times.sort((a,b)=>a-b);
 const report={format:'athenaeum-fusion-parity-research',schema:1,n:cases.length,agreement:agree/cases.length,accuracy:correct/cases.length,referenceAccuracy:refCorrect/cases.length,maxProbabilityError:maxError,nearTieChanges,loadMs,p50Ms:times[Math.floor(times.length*.5)],p95Ms:times[Math.floor(times.length*.95)],assertionsEnabled:false};
 fs.writeFileSync(reportPath,JSON.stringify(report)+'\n');console.log('FUSION_PARITY '+JSON.stringify(report));
}
