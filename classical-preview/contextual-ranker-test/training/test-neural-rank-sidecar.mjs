import fs from 'node:fs';
import assert from 'node:assert/strict';
import {performance} from 'node:perf_hooks';
import {loadNeuralRank,rankNeural} from './neural-rank-sidecar.mjs';
const [encoderPath,rankPath,fixturePath,reportPath]=process.argv.slice(2);
const bytes=Uint8Array.from(fs.readFileSync(encoderPath)).buffer;
const raw=JSON.parse(fs.readFileSync(rankPath,'utf8'));
await assert.rejects(loadNeuralRank({...raw,encoderSha256:'0'.repeat(64)},bytes),/hash mismatch/);
await assert.rejects(loadNeuralRank({...raw,assertionsEnabled:true},bytes));
await assert.rejects(loadNeuralRank({...raw,words:[{...raw.words[0],center:[0]}]},bytes));
const t=performance.now(),model=await loadNeuralRank(raw,bytes),loadMs=performance.now()-t;
assert.deepEqual(rankNeural(model,'𠀀','<𠀀>').candidates,[]);
assert.deepEqual(rankNeural(model,raw.words[0].word,'unmarked').candidates,[]);
const fixtures=JSON.parse(fs.readFileSync(fixturePath,'utf8'));
let correct=0,agreement=0,maxError=0,nearTie=0;const times=[];
for(const f of fixtures){
 const t=performance.now(),result=rankNeural(model,f.word,f.text);times.push(performance.now()-t);
 assert.equal(result.assertion,null);assert.equal(result.candidates.length,f.probabilities.length);
 const reference=new Map(f.probabilities);
 for(const c of result.candidates){assert(reference.has(c.id));maxError=Math.max(maxError,Math.abs(c.score-reference.get(c.id)));}
 const same=result.candidates[0].id===f.probabilities[0][0];agreement+=Number(same);correct+=Number(result.candidates[0].id===f.gold);
 if(!same){assert(f.probabilities.length>1&&f.probabilities[0][1]-f.probabilities[1][1]<.001);nearTie++;}
}
assert(maxError<.001);assert(agreement/fixtures.length>=.999);
times.sort((a,b)=>a-b);
const report={n:fixtures.length,accuracy:correct/fixtures.length,agreement:agreement/fixtures.length,maxError,nearTie,loadMs,p50Ms:times[Math.floor(times.length*.5)],p95Ms:times[Math.floor(times.length*.95)],assertionsEnabled:false};
fs.writeFileSync(reportPath,JSON.stringify(report)+'\n');console.log('NEURAL_RANK_PARITY '+JSON.stringify(report));
