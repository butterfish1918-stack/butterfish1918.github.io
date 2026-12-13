import assert from 'node:assert/strict';
import fs from 'node:fs';
import {performance} from 'node:perf_hooks';
import {loadSenseSidecar,rankSidecar,senseFeatures} from './sense-sidecar.mjs';
const fixture={format:'athenaeum-linear-sense-research',schema:1,inventory:'CWN 2.0',scale:4096,sourceSha256:'0'.repeat(64),assertionsEnabled:false,words:[{word:'打',ids:['a','b'],prior:[0,0],features:[['R:電話',[4096,-4096]]]}]};
const model=loadSenseSidecar(fixture);
assert.equal(rankSidecar(model,'打','他<打>電話。').candidates[0].id,'a');
assert.equal(rankSidecar(model,'打','他<打>電話。').assertion,null);
assert.equal(rankSidecar(model,'打','他<打>又<打>').candidates.length,0);
assert.equal(rankSidecar(model,'未知','<未知>詞').candidates.length,0);
assert(senseFeatures('打','𠀀<打>電話').has('L1:𠀀'));
assert.throws(()=>loadSenseSidecar({...fixture,assertionsEnabled:true}));
assert.throws(()=>loadSenseSidecar({...fixture,words:[{...fixture.words[0],features:[['x',[4097,0]]]}]}));
assert.throws(()=>loadSenseSidecar({...fixture,words:[fixture.words[0],fixture.words[0]]}));
if(process.argv.length>2){
 const start=performance.now();
 const loaded=loadSenseSidecar(JSON.parse(fs.readFileSync(process.argv[2],'utf8')));
 const loadMs=performance.now()-start;
 const cases=JSON.parse(fs.readFileSync(process.argv[3],'utf8'));
 let agree=0,correct=0,referenceCorrect=0,maxError=0,nearTieChanges=0;
 const times=[];
 for(const c of cases){
  const t=performance.now(),r=rankSidecar(loaded,c.word,c.text);times.push(performance.now()-t);
  assert.equal(r.assertion,null);
  assert.equal(r.candidates.length,c.reference.length);
  const reference=new Map(c.reference);
  for(const v of r.candidates){
   assert(reference.has(v.id));
   const err=Math.abs(v.score-reference.get(v.id));
   maxError=Math.max(maxError,err);
   assert(err<.04,'Quantization or feature mismatch');
  }
  const top=r.candidates[0]?.id,ref=c.reference[0]?.[0];
  agree+=+(top===ref);correct+=+(top===c.gold);referenceCorrect+=+(ref===c.gold);
  if(top!==ref){
   assert(c.reference[0][1]-reference.get(top)<.08,'Unexpected ranking drift');
   nearTieChanges++;
  }
 }
 times.sort((a,b)=>a-b);
 const report={format:'athenaeum-sidecar-parity-research',schema:1,n:cases.length,topAgreement:agree/cases.length,accuracy:correct/cases.length,referenceAccuracy:referenceCorrect/cases.length,nearTieChanges,maxScoreError:maxError,loadMs,p50Ms:times[Math.floor(times.length*.5)],p95Ms:times[Math.floor(times.length*.95)],runtime:'Node.js research harness; not browser performance'};
 fs.writeFileSync(process.argv[4],JSON.stringify(report)+'\n');
 console.log('SENSE_SIDECAR_PARITY '+JSON.stringify(report));
}
console.log('SIDE_CAR_TESTS_PASS');
