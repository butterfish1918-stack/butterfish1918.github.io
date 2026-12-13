// v54: data-only research reader. Never returns a production sense assertion.
const LETTER=/^\p{L}$/u;
function safeInt(x,max){return Number.isSafeInteger(x)&&Math.abs(x)<=max;}
export function loadSenseSidecar(data){
 if(data?.format!=='athenaeum-linear-sense-research'||data.schema!==1||data.inventory!=='CWN 2.0'||data.assertionsEnabled!==false||data.scale!==4096||!(/^[a-f0-9]{64}$/).test(data.sourceSha256)||!Array.isArray(data.words)||data.words.length>20000)throw Error('Invalid research sidecar');
 const words=new Map();let cells=0;
 for(const row of data.words){
  if(typeof row.word!=='string'||!row.word||[...row.word].length>64||words.has(row.word)||!Array.isArray(row.ids)||row.ids.length<1||row.ids.length>512||row.ids.some(s=>typeof s!=='string'||!s||s.length>256)||new Set(row.ids).size!==row.ids.length||!Array.isArray(row.prior)||row.prior.length!==row.ids.length||row.prior.some(x=>!safeInt(x,1000000))||!Array.isArray(row.features)||row.features.length>100000)throw Error('Invalid sense word');
  const features=new Map();
  for(const f of row.features){
   if(!Array.isArray(f)||f.length!==2||typeof f[0]!=='string'||!f[0]||f[0].length>32||features.has(f[0])||!Array.isArray(f[1])||f[1].length!==row.ids.length||f[1].some(x=>!safeInt(x,4096)))throw Error('Invalid sense feature');
   cells+=f[1].length;if(cells>20000000)throw Error('Sidecar budget exceeded');
   features.set(f[0],Int16Array.from(f[1]));
  }
  words.set(row.word,{ids:row.ids.slice(),prior:Int32Array.from(row.prior),features});
 }
 return {words,scale:data.scale,inventory:data.inventory};
}
export function senseFeatures(word,text){
 if(typeof word!=='string'||!word||typeof text!=='string'||text.length>16384)return new Set();
 const marker='<'+word+'>',at=text.indexOf(marker);
 if(at<0||text.indexOf(marker,at+marker.length)>=0)return new Set();
 const left=text.slice(0,at),right=text.slice(at+marker.length);
 if(/[<>]/.test(left+right))return new Set();
 const out=new Set();
 for(const [side,part] of [['L',left],['R',right]]){
  const chars=side==='L'?[...part].slice(-24):[...part].slice(0,24);
  const local=side==='L'?chars.slice(-5).reverse():chars.slice(0,5);
  local.forEach((c,i)=>out.add(side+(i+1)+':'+c));
  for(let n=1;n<=3;n++)for(let i=0;i+n<=chars.length;i++){
   const g=chars.slice(i,i+n);
   if(g.every(c=>LETTER.test(c)))out.add(side+':'+g.join(''));
  }
 }
 return out;
}
// Python sorts by Unicode code point, not locale or UTF-16 order.
function compareId(a,b){
 const x=[...a],y=[...b];
 for(let i=0;i<Math.min(x.length,y.length);i++){
  const diff=x[i].codePointAt(0)-y[i].codePointAt(0);if(diff)return diff;
 }
 return x.length-y.length;
}
export function rankSidecar(model,word,text){
 const entry=model.words.get(word),fs=senseFeatures(word,text);
 if(!entry||!fs.size)return {inventory:model.inventory,candidates:[],assertion:null};
 const scores=Array.from(entry.prior);let matched=0;
 for(const f of fs){const w=entry.features.get(f);if(!w)continue;matched++;for(let i=0;i<w.length;i++)scores[i]+=w[i];}
 return {inventory:model.inventory,candidates:entry.ids.map((id,i)=>({id,score:scores[i]/model.scale})).sort((a,b)=>b.score-a.score||compareId(a.id,b.id)),matchedFeatures:matched,assertion:null};
}
