import fs from 'node:fs';
import assert from 'node:assert/strict';
import {performance} from 'node:perf_hooks';
import {loadStatic,staticFeatures,rankStatic} from './static-sidecar.mjs';
const q=new Uint8Array(64);q[0]=10;q[32]=246;
const data={format:'athenaeum-static-student-research',schema:1,inventory:'CWN 2.0',assertionsEnabled:false,lexicalCap:256,teacherMix:.25,denseScale:1,windows:[3,8,24],table:{characters:['甲','乙'],dimensions:32,scale:.1,int8Base64:btoa(String.fromCharCode(...q))},words:[{word:'行',classes:['a','b'],features:['L1:甲','@static:0','@static:32'],rows:[{scale:.1,intercept:0,weights:[[0,10],[1,10],[2,10]]}]}]};
const model=loadStatic(data);
const f=staticFeatures(model,'行','甲<行>乙');
assert.equal(f.dense[0],1);assert.equal(f.dense[32],1);assert.equal(f.dense[99],-1);
assert.equal(rankStatic(model,'行','甲<行>乙').candidates[0].id,'b');
assert(Math.abs(rankStatic(model,'行','甲<行>乙').candidates[0].score-1/(1+Math.exp(-3)))<1e-9);
assert.equal(rankStatic(model,'行','甲<行>乙').assertion,null);
assert.equal(rankStatic(model,'行','<行><行>').candidates.length,0);
assert.equal(rankStatic(model,'未知','<未知>').candidates.length,0);
for(const mutate of [d=>d.assertionsEnabled=true,d=>d.table.characters=['甲','甲'],d=>d.words[0].features[1]='@static:198',d=>d.words[0].rows[0].weights[0][1]=32768,d=>d.words[0].rows[0].weights.reverse()]){
 const d=structuredClone(data);mutate(d);assert.throws(()=>loadStatic(d));
}
const [modelPath,fixturePath,reportPath]=process.argv.slice(2);
if(modelPath){
 const t=performance.now(),m=loadStatic(JSON.parse(fs.readFileSync(modelPath,'utf8'))),loadMs=performance.now()-t;
 const cases=JSON.parse(fs.readFileSync(fixturePath,'utf8'));
 let agree=0,correct=0,referenceCorrect=0,maxError=0,nearTieChanges=0;const times=[];
 for(const c of cases){
  const t=performance.now(),out=rankStatic(m,c.word,c.text);times.push(performance.now()-t);
  const p=new Map(out.candidates.map(x=>[x.id,x.score]));assert.equal(p.size,c.probabilities.length);
  let error=0;for(const [id,value] of c.probabilities){assert(p.has(id));error=Math.max(error,Math.abs(p.get(id)-value));}
  maxError=Math.max(maxError,error);
  const best=out.candidates[0]?.id,ref=c.probabilities[0][0];
  agree+=+(best===ref);correct+=+(best===c.gold);referenceCorrect+=+(ref===c.gold);
  if(best!==ref){assert(c.probabilities[0][1]-c.probabilities[1][1]<=2*error+1e-8);nearTieChanges++;}
  assert.equal(out.assertion,null);
 }
 assert(maxError<.001);
 times.sort((a,b)=>a-b);
 const report={format:'athenaeum-static-parity-research',schema:1,n:cases.length,agreement:agree/cases.length,accuracy:correct/cases.length,referenceAccuracy:referenceCorrect/cases.length,maxProbabilityError:maxError,nearTieChanges,loadMs,p50Ms:times[Math.floor(times.length*.5)],p95Ms:times[Math.floor(times.length*.95)]};
 fs.writeFileSync(reportPath,JSON.stringify(report)+'\n');console.log('STATIC_PARITY '+JSON.stringify(report));
}
