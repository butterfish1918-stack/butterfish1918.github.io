import fs from 'node:fs';
import assert from 'node:assert/strict';
import {performance} from 'node:perf_hooks';
import {loadSequence,sequenceLogits,decodeSequence} from './sequence-sidecar.mjs';
assert.deepEqual(decodeSequence([[100,100,100,0]]),[3]);
assert.deepEqual(decodeSequence([]),[]);
assert.throws(()=>loadSequence({}));
const modelPath=process.argv[2],fixturePath=process.argv[3],reportPath=process.argv[4];
if(modelPath){
 const t=performance.now(),model=loadSequence(JSON.parse(fs.readFileSync(modelPath,'utf8'))),loadMs=performance.now()-t;
 const cases=JSON.parse(fs.readFileSync(fixturePath,'utf8'));
 let maxError=0,agree=0,labelAgree=0,chars=0,correct=0,pred=0,gold=0;const times=[];
 const spans=labels=>{let start=0;const out=new Set();for(let i=0;i<labels.length;i++)if(labels[i]===2||labels[i]===3){out.add(start+':'+(i+1));start=i+1;}assert.equal(start,labels.length);return out;};
 for(const c of cases){
  const t=performance.now(),logits=sequenceLogits(model,c.text),path=decodeSequence(logits);times.push(performance.now()-t);
  assert.equal(path.length,c.reference.length);
  for(let i=0;i<path.length;i++){labelAgree+=+(path[i]===c.reference[i]);chars++;for(let k=0;k<4;k++)maxError=Math.max(maxError,Math.abs(logits[i][k]-c.logits[i][k]));}
  agree+=+(path.every((x,i)=>x===c.reference[i]));
  const a=spans(path),b=spans(c.gold);correct+=[...a].filter(x=>b.has(x)).length;pred+=a.size;gold+=b.size;
 }
 assert(maxError<.001,'Numerical mismatch');
 assert.equal(agree,cases.length,'Sequence parity mismatch');
 times.sort((a,b)=>a-b);
 const report={format:'athenaeum-sequence-parity-research',schema:1,runs:cases.length,characters:chars,sequenceAgreement:agree/cases.length,labelAgreement:labelAgree/chars,maxLogitError:maxError,correct,predicted:pred,gold,f1:2*correct/(pred+gold),loadMs,p50Ms:times[Math.floor(times.length*.5)],p95Ms:times[Math.floor(times.length*.95)],runtime:'Node.js, not physical mobile or browser benchmark'};
 fs.writeFileSync(reportPath,JSON.stringify(report)+'\n');
 console.log('SEQUENCE_PARITY '+JSON.stringify(report));
}
