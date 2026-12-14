import fs from 'node:fs';
import assert from 'node:assert/strict';
import {performance} from 'node:perf_hooks';
import {loadNeuralContext,neuralInput,neuralVector} from './neural-context-sidecar.mjs';
function tensor(shape,value=0){
 const n=shape.reduce((a,b)=>a*b,1),buf=Buffer.alloc(n*4);
 for(let i=0;i<n;i++)buf.writeFloatLE(value,i*4);
 return {shape,data:buf.toString('base64')};
}
const tensors={'embedding.weight':tensor([4,64]),'region.weight':tensor([3,8]),'out.weight':tensor([64,128]),'out.bias':tensor([64],.25)};
for(const suffix of ['', '_reverse']){
 for(const [name,shape] of Object.entries({'weight_ih_l0':[256,72],'weight_hh_l0':[256,64],'bias_ih_l0':[256],'bias_hh_l0':[256]}))tensors['rnn.'+name+suffix]=tensor(shape);
}
const raw={format:'athenaeum-neural-context-research',schema:1,embedding:64,hidden:64,regionDimensions:8,representationDimensions:64,contextWindow:24,assertionsEnabled:false,characters:['行','𠀀'],tensors};
const model=loadNeuralContext(raw);
assert.deepEqual(neuralInput('行','𠀀<行>後。'),{chars:['𠀀','行','後','。'],start:1,end:2,regions:[0,1,2,2]});
assert.equal(neuralInput('行','甲'.repeat(30)+'<行>'+'乙'.repeat(30)).chars.length,49);
assert.deepEqual([...neuralVector(model,'行','<行>')],Array(64).fill(.25));
assert.throws(()=>neuralInput('行','<行>和<行>'));
assert.throws(()=>neuralInput('行','<走>'));
assert.throws(()=>loadNeuralContext({...raw,characters:['行','行']}));
assert.throws(()=>loadNeuralContext({...raw,assertionsEnabled:true}));
assert.throws(()=>loadNeuralContext({...raw,tensors:{...tensors,'out.bias':tensor([64],Infinity)}}));
assert.throws(()=>loadNeuralContext({...raw,tensors:{...tensors,'out.bias':tensor([63])}}));
const [modelPath,fixturesPath,reportPath]=process.argv.slice(2);
if(modelPath){
 const start=performance.now(),net=loadNeuralContext(JSON.parse(fs.readFileSync(modelPath,'utf8'))),loadMs=performance.now()-start;
 const fixtures=JSON.parse(fs.readFileSync(fixturesPath,'utf8'));
 let maxError=0,minCosine=1,sumError=0,n=0;
 const times=[];
 for(const c of fixtures){
  const t=performance.now(),v=neuralVector(net,c.word,c.text);times.push(performance.now()-t);
  assert.equal(v.length,c.vector.length);
  let dot=0,a=0,b=0;
  for(let i=0;i<v.length;i++){
   const error=Math.abs(v[i]-c.vector[i]);maxError=Math.max(maxError,error);sumError+=error;n++;
   dot+=v[i]*c.vector[i];a+=v[i]**2;b+=c.vector[i]**2;
  }
  if(a>1e-12&&b>1e-12)minCosine=Math.min(minCosine,dot/Math.sqrt(a*b));
 }
 assert(maxError<.0002);
 assert(minCosine>.99999);
 times.sort((a,b)=>a-b);
 const report={format:'athenaeum-neural-context-parity-research',schema:1,n:fixtures.length,maxError,meanError:sumError/n,minCosine,loadMs,p50Ms:times[Math.floor(times.length*.5)],p95Ms:times[Math.floor(times.length*.95)],assertionsEnabled:false};
 fs.writeFileSync(reportPath,JSON.stringify(report)+'\n');console.log('NEURAL_CONTEXT_PARITY '+JSON.stringify(report));
}
