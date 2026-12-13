import fs from 'node:fs';
import assert from 'node:assert/strict';
import {performance} from 'node:perf_hooks';
import {loadSequence,sequenceHeads,decodeSequence,tagSpans,UPOS} from './sequence-sidecar.mjs';
assert.throws(()=>loadSequence({format:'athenaeum-joint-lstm-research'}));
assert.deepEqual(tagSpans([3],[Array(16).fill(0)]),[{start:0,end:1,tag:'ADJ'}]);
const [modelPath,fixturePath,reportPath]=process.argv.slice(2);
if(modelPath){
 const t=performance.now(),model=loadSequence(JSON.parse(fs.readFileSync(modelPath,'utf8'))),loadMs=performance.now()-t;
 assert(model.joint);
 const cases=JSON.parse(fs.readFileSync(fixturePath,'utf8'));
 let maxBoundaryError=0,maxPosError=0,chars=0,words=0,gold=0,boundaryCorrect=0,jointCorrect=0,taggedGold=0;
 const times=[];
 for(const c of cases){
  const t=performance.now(),{boundary,pos}=sequenceHeads(model,c.text),labels=decodeSequence(boundary),tags=tagSpans(labels,pos);times.push(performance.now()-t);
  assert.deepEqual(labels,c.reference);assert.deepEqual(tags,c.words);
  for(let i=0;i<labels.length;i++){
   chars++;
   for(let k=0;k<4;k++)maxBoundaryError=Math.max(maxBoundaryError,Math.abs(boundary[i][k]-c.boundary[i][k]));
   for(let k=0;k<UPOS.length;k++)maxPosError=Math.max(maxPosError,Math.abs(pos[i][k]-c.pos[i][k]));
  }
  const goldSpans=new Map();let start=0;
  for(let i=0;i<c.gold.length;i++)if(c.gold[i]===2||c.gold[i]===3){goldSpans.set(start+':'+(i+1),c.goldTags[start]);start=i+1;}
  gold+=goldSpans.size;taggedGold+=[...goldSpans.values()].filter(x=>x>=0).length;
  for(const w of tags){words++;const tag=goldSpans.get(w.start+':'+w.end);if(tag===undefined)continue;boundaryCorrect++;jointCorrect+=+(UPOS[tag]===w.tag);}
 }
 assert(maxBoundaryError<.001&&maxPosError<.001);
 times.sort((a,b)=>a-b);
 const report={format:'athenaeum-joint-parity-research',schema:1,runs:cases.length,characters:chars,words,sequenceAgreement:1,tagAgreement:1,maxBoundaryError,maxPosError,segmentationF1:2*boundaryCorrect/(words+gold),jointF1:2*jointCorrect/(words+taggedGold),loadMs,p50Ms:times[Math.floor(times.length*.5)],p95Ms:times[Math.floor(times.length*.95)],runtime:'Node.js research harness'};
 fs.writeFileSync(reportPath,JSON.stringify(report)+'\n');console.log('JOINT_PARITY '+JSON.stringify(report));
}
