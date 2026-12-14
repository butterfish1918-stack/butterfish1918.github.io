// v96: portable research ranking, bound to the exact encoder bytes.
import {loadNeuralContext,neuralVector,neuralInput} from './neural-context-sidecar.mjs';
import {senseFeatures} from './sense-sidecar.mjs';
const valid=(s,n)=>typeof s==='string'&&s.length>0&&[...s].length<=n;
export async function loadNeuralRank(raw,encoderBytes){
 if(raw?.format!=='athenaeum-neural-rank-research'||raw.schema!==1||raw.inventory!=='CWN 2.0'||
 raw.assertionsEnabled!==false||raw.dimensions!==64||raw.contextScale!==16||raw.lexicalCap!==1024||
 !/^[a-f0-9]{64}$/.test(raw.encoderSha256)||!(encoderBytes instanceof ArrayBuffer)||encoderBytes.byteLength>10*1024*1024||
 !Array.isArray(raw.words)||raw.words.length>20000)throw Error('Invalid neural rank metadata');
 const copy=encoderBytes.slice(0),expected=raw.encoderSha256,words=new Map();let total=0;
 for(const w of raw.words){
  if(!valid(w.word,64)||words.has(w.word)||!Array.isArray(w.center)||w.center.length!==64||w.center.some(x=>!Number.isFinite(x)||Math.abs(x)>1000)||
  !Array.isArray(w.classes)||w.classes.length<1||w.classes.length>512||!w.classes.every(s=>valid(s,256))||new Set(w.classes).size!==w.classes.length||
  !Array.isArray(w.features)||w.features.length>100000||new Set(w.features).size!==w.features.length||
  !Array.isArray(w.rows)||w.rows.length!==(w.classes.length===1?0:w.classes.length===2?1:w.classes.length))throw Error('Invalid word model');
  const features=w.features.map(f=>{
   if(!valid(f,32))throw Error('Invalid feature');
   if(f.startsWith('@neural:')){const m=/^@neural:(0|[1-9]\d*)$/.exec(f);if(!m||+m[1]>64)throw Error('Invalid neural feature');return +m[1];}
   if(!/^[LR](?:[1-5])?:.+$/us.test(f))throw Error('Invalid lexical feature');return f;
  });
  const rows=w.rows.map(r=>{
   if(!Number.isFinite(r.scale)||r.scale<=0||r.scale>1000||!Number.isFinite(r.intercept)||Math.abs(r.intercept)>1e6||
   !Array.isArray(r.weights)||r.weights.length>1089)throw Error('Invalid coefficient row');
   let last=-1,lexical=0;const indices=[],weights=[];
   for(const p of r.weights){
    if(!Array.isArray(p)||p.length!==2||!Number.isSafeInteger(p[0])||p[0]<=last||p[0]>=features.length||
    !Number.isSafeInteger(p[1])||!p[1]||Math.abs(p[1])>32767)throw Error('Invalid coefficient');
    last=p[0];indices.push(p[0]);weights.push(p[1]);if(typeof features[p[0]]==='string')lexical++;
   }
   total+=weights.length;if(lexical>1024||total>20000000)throw Error('Coefficient budget exceeded');
   return {indices:Uint32Array.from(indices),weights:Int16Array.from(weights),scale:r.scale,intercept:r.intercept};
  });
  words.set(w.word,{center:Float64Array.from(w.center),classes:w.classes.slice(),features,rows});
 }
 const hash=Array.from(new Uint8Array(await crypto.subtle.digest('SHA-256',copy)),x=>x.toString(16).padStart(2,'0')).join('');
 if(hash!==expected)throw Error('Encoder hash mismatch');
 return {encoder:loadNeuralContext(JSON.parse(new TextDecoder('utf-8',{fatal:true}).decode(copy))),words,inventory:'CWN 2.0'};
}
export function rankNeural(model,word,marked){
 const empty={inventory:model.inventory,candidates:[],assertion:null};
 const entry=model.words.get(word);if(!entry||typeof marked!=='string'||marked.length>16384)return empty;
 try{neuralInput(word,marked);}catch{return empty;}
 const raw=neuralVector(model.encoder,word,marked),delta=Float64Array.from(raw,(v,i)=>v-entry.center[i]);
 const norm=Math.sqrt(delta.reduce((s,v)=>s+v*v,0)),dense=new Float32Array(65);
 if(norm>1e-8){for(let i=0;i<64;i++)dense[i]=Math.fround(Math.fround(delta[i]/norm)*16);dense[64]=16;}
 const lexical=senseFeatures(word,marked),values=entry.features.map(f=>typeof f==='number'?dense[f]:Number(lexical.has(f)));
 let active=false;
 const scores=entry.rows.map(r=>{let s=r.intercept;for(let j=0;j<r.indices.length;j++){const v=values[r.indices[j]];if(v!==0){active=true;s+=v*r.weights[j]*r.scale;}}return s;});
 let p;
 if(entry.classes.length===1)p=[1];
 else if(entry.classes.length===2){const q=1/(1+Math.exp(-scores[0]));p=[1-q,q];}
 else{const max=Math.max(...scores),e=scores.map(s=>Math.exp(s-max)),sum=e.reduce((a,b)=>a+b,0);p=e.map(v=>v/sum);}
 const candidates=entry.classes.map((id,i)=>({id,score:p[i],i})).sort((a,b)=>b.score-a.score||a.i-b.i).map(({i,...c})=>c);
 return {inventory:model.inventory,candidates,activeEvidence:active,assertion:null};
}
