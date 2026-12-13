// v64: data-only inference, no network or dictionary assertions.
const H=64;
export const UPOS=Object.freeze("ADJ ADP ADV AUX CCONJ DET INTJ NOUN NUM PART PRON PROPN SCONJ SYM VERB X".split(" "));
const shapes=n=>({'embedding.weight':[n+2,H],'rnn.weight_ih_l0':[4*H,H],'rnn.weight_hh_l0':[4*H,H],'rnn.bias_ih_l0':[4*H],'rnn.bias_hh_l0':[4*H],'rnn.weight_ih_l0_reverse':[4*H,H],'rnn.weight_hh_l0_reverse':[4*H,H],'rnn.bias_ih_l0_reverse':[4*H],'rnn.bias_hh_l0_reverse':[4*H],'out.weight':[4,2*H],'out.bias':[4]});
export function loadSequence(raw){
 const joint=raw?.format==='athenaeum-joint-lstm-research';
 if((!joint&&raw?.format!=='athenaeum-bmes-lstm-research')||raw.schema!==1||raw.hidden!==H||raw.embedding!==H||raw.assertionsEnabled!==false||!Array.isArray(raw.characters)||raw.characters.length>20000||raw.characters.some(c=>typeof c!=='string'||[...c].length!==1)||new Set(raw.characters).size!==raw.characters.length)throw Error('Invalid sequence sidecar');
 const expected=shapes(raw.characters.length),t={};
 if(joint){if(JSON.stringify(raw.tags)!==JSON.stringify(UPOS))throw Error('Invalid UPOS inventory');expected['pos.weight']=[UPOS.length,2*H];expected['pos.bias']=[UPOS.length];}
 if(Object.keys(raw.tensors||{}).length!==Object.keys(expected).length)throw Error('Unexpected tensors');
 for(const [name,shape] of Object.entries(expected)){
  const row=raw.tensors[name],n=shape.reduce((a,b)=>a*b,1);
  if(!row||JSON.stringify(row.shape)!==JSON.stringify(shape)||typeof row.data!=='string'||row.data.length!==4*Math.ceil(n*4/3))throw Error('Invalid tensor shape');
  const binary=atob(row.data);if(binary.length!==n*4)throw Error('Invalid tensor bytes');
  const bytes=Uint8Array.from(binary,c=>c.charCodeAt(0)),view=new DataView(bytes.buffer),f=new Float32Array(n);
  for(let i=0;i<n;i++){f[i]=view.getFloat32(i*4,true);if(!Number.isFinite(f[i])||Math.abs(f[i])>1000)throw Error('Invalid tensor value');}
  t[name]=f;
 }
 return {ids:new Map(raw.characters.map((c,i)=>[c,i+2])),t,joint};
}
const sig=x=>1/(1+Math.exp(-x));
function direction(ids,t,reverse){
 const suffix=reverse?'_reverse':'',wi=t['rnn.weight_ih_l0'+suffix],wh=t['rnn.weight_hh_l0'+suffix],bi=t['rnn.bias_ih_l0'+suffix],bh=t['rnn.bias_hh_l0'+suffix],embedding=t['embedding.weight'];
 const output=new Array(ids.length),h=new Float32Array(H),c=new Float32Array(H),gates=new Float64Array(H*4);
 for(let step=0;step<ids.length;step++){
  const j=reverse?ids.length-1-step:step,x=ids[j]*H;
  for(let k=0;k<4*H;k++){
   let sum=bi[k]+bh[k],offset=k*H;
   for(let i=0;i<H;i++)sum+=wi[offset+i]*embedding[x+i]+wh[offset+i]*h[i];
   gates[k]=sum;
  }
  for(let k=0;k<H;k++){
   c[k]=sig(gates[H+k])*c[k]+sig(gates[k])*Math.tanh(gates[2*H+k]);
   h[k]=sig(gates[3*H+k])*Math.tanh(c[k]);
  }
  output[j]=h.slice();
 }
 return output;
}
export function sequenceHeads(model,text){
 if(typeof text!=='string'||[...text].length>160||/[\p{P}\p{Z}\s]/u.test(text))throw Error('Expected one punctuation-free run');
 const ids=[...text].map(c=>model.ids.get(c)??1),t=model.t;
 const a=direction(ids,t,false),b=direction(ids,t,true);
 const head=(name,size)=>ids.map((_,j)=>Array.from({length:size},(_,k)=>{
  let s=t[name+'.bias'][k],offset=k*H*2;
  for(let i=0;i<H;i++)s+=t[name+'.weight'][offset+i]*a[j][i]+t[name+'.weight'][offset+H+i]*b[j][i];
  return s;
 }));
 return {boundary:head('out',4),pos:model.joint?head('pos',UPOS.length):null};
}
export function sequenceLogits(model,text){return sequenceHeads(model,text).boundary;}
const prev=[[2,3],[0,1],[0,1],[2,3]];
export function decodeSequence(logits){
 if(!logits.length)return [];
 let scores=[logits[0][0],-Infinity,-Infinity,logits[0][3]],parents=[];
 for(const row of logits.slice(1)){
  const p=prev.map(([a,b])=>scores[a]>=scores[b]?a:b);
  scores=p.map((v,i)=>scores[v]+row[i]);parents.push(p);
 }
 const path=[scores[2]>=scores[3]?2:3];
 for(let i=parents.length-1;i>=0;i--)path.push(parents[i][path.at(-1)]);
 return path.reverse();
}
export function rankSequence(model,text){return {labels:decodeSequence(sequenceLogits(model,text)),assertion:null};}

export function tagSpans(labels,pos){
 if(!Array.isArray(pos)||pos.length!==labels.length)throw Error('Missing POS logits');
 const words=[];let start=0;
 for(let i=0;i<labels.length;i++)if(labels[i]===2||labels[i]===3){
  const sums=new Array(UPOS.length).fill(0);
  for(let j=start;j<=i;j++)for(let k=0;k<sums.length;k++)sums[k]+=pos[j][k];
  let best=0;for(let k=1;k<sums.length;k++)if(sums[k]>sums[best])best=k;
  words.push({start,end:i+1,tag:UPOS[best]});start=i+1;
 }
 if(start!==labels.length)throw Error('Unclosed word');
 return words;
}
export function rankJoint(model,text){
 if(!model.joint)throw Error('Joint model required');
 const {boundary,pos}=sequenceHeads(model,text),labels=decodeSequence(boundary);
 return {labels,words:tagSpans(labels,pos),offsetUnit:'Unicode code point',assertion:null};
}
