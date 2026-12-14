// v74: portable static semantic student, research candidates only.
import {senseFeatures} from './sense-sidecar.mjs';
const DIM=32, SIZE=198, WINDOWS=[3,8,24];
const validString=(s,n)=>typeof s==='string'&&s.length>0&&[...s].length<=n;
export function loadStatic(data,{grammarKeys=null}={}){
 const fusion=grammarKeys!==null;
 if(fusion&&(!Array.isArray(grammarKeys)||grammarKeys.length!==87||JSON.stringify(data?.grammarKeys)!==JSON.stringify(grammarKeys)||data?.grammarScale!==2||!(/^[a-f0-9]{64}$/).test(data?.jointSha256)||data?.normalization?.converter!=='opencc-python-reimplemented'||data.normalization.version!=='0.1.7'||data.normalization.configuration!=='t2s'||!(/^[a-f0-9]{64}$/).test(data.normalization.sha256)))throw Error('Invalid fusion dependencies');
 if(data?.format!==(fusion?'athenaeum-fusion-student-research':'athenaeum-static-student-research')||data.schema!==1||data.inventory!=='CWN 2.0'||data.assertionsEnabled!==false||![256,1024,4096].includes(data.lexicalCap)||data.teacherMix!==.25||data.denseScale!==1||JSON.stringify(data.windows)!==JSON.stringify(WINDOWS))throw Error('Invalid static sidecar');
 const t=data.table;
 if(!t||t.dimensions!==DIM||!Number.isFinite(t.scale)||t.scale<=0||t.scale>10||!Array.isArray(t.characters)||t.characters.length>20000||t.characters.some(c=>!validString(c,1))||new Set(t.characters).size!==t.characters.length)throw Error('Invalid character table');
 const n=t.characters.length*DIM;
 if(typeof t.int8Base64!=='string'||t.int8Base64.length!==4*Math.ceil(n/3))throw Error('Invalid character bytes');
 const bytes=atob(t.int8Base64);if(bytes.length!==n)throw Error('Invalid character bytes');
 const table=new Map();
 for(let i=0;i<t.characters.length;i++){
  const row=new Float32Array(DIM);
  for(let j=0;j<DIM;j++){let q=bytes.charCodeAt(i*DIM+j);if(q>=128)q-=256;if(q===-128)throw Error('Invalid quantization value');row[j]=q*t.scale;}
  table.set(t.characters[i],row);
 }
 if(!Array.isArray(data.words)||data.words.length>20000)throw Error('Invalid word inventory');
 const words=new Map();let budget=0;
 for(const w of data.words){
  if(!validString(w.word,64)||words.has(w.word)||!Array.isArray(w.classes)||!w.classes.length||w.classes.length>512||w.classes.some(c=>!validString(c,256))||new Set(w.classes).size!==w.classes.length||!Array.isArray(w.features)||w.features.length>100000||new Set(w.features).size!==w.features.length||!Array.isArray(w.rows)||w.rows.length!==(w.classes.length===1?0:w.classes.length===2?1:w.classes.length))throw Error('Invalid word entry');
  const features=w.features.map(f=>{
   if(!validString(f,32))throw Error('Invalid feature');
   if(f.startsWith('@static:')){const match=/^@static:(0|[1-9]\d*)$/.exec(f);if(!match||+match[1]>=SIZE)throw Error('Invalid dense index');return +match[1];}
   if(f.startsWith('@grammar:')){const match=/^@grammar:(0|[1-9]\d*)$/.exec(f);if(!fusion||!match||+match[1]>=grammarKeys.length)throw Error('Invalid grammar index');return SIZE+ +match[1];}
   if(!/^[LR](?:[1-5])?:.+$/us.test(f))throw Error('Invalid lexical feature');
   return f;
  });
  const rows=w.rows.map(r=>{
   if(!Number.isFinite(r.scale)||r.scale<=0||r.scale>1000||!Number.isFinite(r.intercept)||Math.abs(r.intercept)>1e6||!Array.isArray(r.weights)||r.weights.length>data.lexicalCap+SIZE+(fusion?grammarKeys.length:0))throw Error('Invalid coefficient row');
   const indices=[],weights=[];let last=-1,lexical=0;
   for(const p of r.weights){
    if(!Array.isArray(p)||p.length!==2||!Number.isSafeInteger(p[0])||p[0]<=last||p[0]>=features.length||!Number.isSafeInteger(p[1])||!p[1]||Math.abs(p[1])>32767)throw Error('Invalid coefficient');
    last=p[0];indices.push(p[0]);weights.push(p[1]);if(typeof features[p[0]]==='string')lexical++;
   }
   if(lexical>data.lexicalCap)throw Error('Lexical budget exceeded');
   budget+=weights.length;if(budget>20000000)throw Error('Model budget exceeded');
   return {indices:Uint32Array.from(indices),weights:Int16Array.from(weights),scale:r.scale,intercept:r.intercept};
  });
  words.set(w.word,{classes:w.classes.slice(),features,rows});
 }
 return {table,words,inventory:data.inventory,...(fusion?{grammarCount:grammarKeys.length,grammarScale:2,jointSha256:data.jointSha256}:{})};
}
function split(word,text){
 if(!validString(word,64)||typeof text!=='string'||text.length>16384)return null;
 const marker='<'+word+'>',i=text.indexOf(marker);
 if(i<0||text.indexOf(marker,i+marker.length)>=0)return null;
 const l=text.slice(0,i),r=text.slice(i+marker.length);
 return /[<>]/.test(l+r)?null:[[...l],[...r]];
}
export function staticFeatures(model,word,text){
 const sides=split(word,text);if(!sides)return null;
 const dense=new Float32Array(SIZE);let offset=0;
 for(let side=0;side<2;side++)for(const width of WINDOWS){
  const context=side===0?sides[side].slice(-width):sides[side].slice(0,width);
  const sum=new Float64Array(DIM);let count=0;
  for(const c of context){const v=model.table.get(c);if(!v)continue;count++;for(let k=0;k<DIM;k++)sum[k]+=v[k];}
  for(let k=0;k<DIM;k++)dense[offset++]=count?sum[k]/count:0;
  dense[offset++]=count/Math.max(context.length,1);
 }
 return {dense,lexical:senseFeatures(word,text)};
}
export function rankStatic(model,word,text,grammar=null){
 const entry=model.words.get(word),f=staticFeatures(model,word,text);
 const empty={inventory:model.inventory,candidates:[],assertion:null};
 if(!entry||!f)return empty;
 if(model.grammarCount&&(!(grammar instanceof Float32Array)||grammar.length!==model.grammarCount||grammar.some(v=>!Number.isFinite(v)||v<0||v>1)))return empty;
 const values=entry.features.map(k=>typeof k==='number'?(k<SIZE?f.dense[k]:Math.fround(grammar[k-SIZE]*model.grammarScale)):Number(f.lexical.has(k)));
 let active=false;
 const scores=entry.rows.map(r=>{
  let s=r.intercept;
  for(let j=0;j<r.indices.length;j++){const v=values[r.indices[j]];if(v!==0){active=true;s+=v*r.weights[j]*r.scale;}}
  return s;
 });
 let probs;
 if(entry.classes.length===1)probs=[1];
 else if(entry.classes.length===2){const p=1/(1+Math.exp(-scores[0]));probs=[1-p,p];}
 else {const max=Math.max(...scores),exp=scores.map(s=>Math.exp(s-max)),sum=exp.reduce((a,b)=>a+b,0);probs=exp.map(x=>x/sum);}
 const candidates=entry.classes.map((id,i)=>({id,score:probs[i],index:i})).sort((a,b)=>b.score-a.score||a.index-b.index).map(({index,...c})=>c);
 return {inventory:model.inventory,candidates,activeEvidence:active,assertion:null};
}
