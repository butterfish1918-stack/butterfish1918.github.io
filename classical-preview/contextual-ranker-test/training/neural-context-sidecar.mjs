// v95: exact target-aware character inference, research only.
const H=64,D=64,R=8,I=H+R;
const shapes=n=>({'embedding.weight':[n+2,H],'region.weight':[3,R],
 'rnn.weight_ih_l0':[4*H,I],'rnn.weight_hh_l0':[4*H,H],'rnn.bias_ih_l0':[4*H],'rnn.bias_hh_l0':[4*H],
 'rnn.weight_ih_l0_reverse':[4*H,I],'rnn.weight_hh_l0_reverse':[4*H,H],'rnn.bias_ih_l0_reverse':[4*H],'rnn.bias_hh_l0_reverse':[4*H],
 'out.weight':[D,2*H],'out.bias':[D]});
const scalar=c=>typeof c==='string'&&[...c].length===1&&!(c.codePointAt(0)>=0xd800&&c.codePointAt(0)<=0xdfff);
export function loadNeuralContext(raw){
 if(raw?.format!=='athenaeum-neural-context-research'||raw.schema!==1||raw.embedding!==H||raw.hidden!==H||
 raw.regionDimensions!==R||raw.representationDimensions!==D||raw.contextWindow!==24||raw.assertionsEnabled!==false||
 !Array.isArray(raw.characters)||raw.characters.length>20000||!raw.characters.every(scalar)||
 new Set(raw.characters).size!==raw.characters.length)throw Error('Invalid neural context metadata');
 const expected=shapes(raw.characters.length),t={};
 if(Object.keys(raw.tensors||{}).length!==Object.keys(expected).length)throw Error('Unexpected neural tensors');
 for(const [name,shape] of Object.entries(expected)){
  const row=raw.tensors[name],n=shape.reduce((a,b)=>a*b,1);
  if(!row||JSON.stringify(row.shape)!==JSON.stringify(shape)||typeof row.data!=='string'||row.data.length!==4*Math.ceil(n*4/3))throw Error('Invalid neural tensor shape');
  const bytes=Uint8Array.from(atob(row.data),c=>c.charCodeAt(0));
  if(bytes.length!==n*4)throw Error('Invalid neural tensor bytes');
  const view=new DataView(bytes.buffer),f=new Float32Array(n);
  for(let i=0;i<n;i++){f[i]=view.getFloat32(i*4,true);if(!Number.isFinite(f[i])||Math.abs(f[i])>1000)throw Error('Invalid neural tensor value');}
  t[name]=f;
 }
 return {ids:new Map(raw.characters.map((c,i)=>[c,i+2])),t};
}
export function neuralInput(word,marked){
 if(typeof word!=='string'||!word||typeof marked!=='string'||marked.length>1000000||/[<>]/u.test(word))throw Error('Invalid selected word');
 const parts=marked.split('<'+word+'>');
 if(parts.length!==2||/[<>]/u.test(parts[0]+parts[1]))throw Error('Invalid marked occurrence');
 const left=[...parts[0]].slice(-24),target=[...word],right=[...parts[1]].slice(0,24),chars=[...left,...target,...right];
 if(chars.length>160||!chars.every(scalar))throw Error('Invalid neural context span');
 return {chars,start:left.length,end:left.length+target.length,
  regions:[...left.map(()=>0),...target.map(()=>1),...right.map(()=>2)]};
}
const sig=x=>1/(1+Math.exp(-x));
function direction(ids,regions,t,reverse){
 const suffix=reverse?'_reverse':'',wi=t['rnn.weight_ih_l0'+suffix],wh=t['rnn.weight_hh_l0'+suffix],
 bi=t['rnn.bias_ih_l0'+suffix],bh=t['rnn.bias_hh_l0'+suffix],embedding=t['embedding.weight'],region=t['region.weight'];
 const output=new Array(ids.length),h=new Float32Array(H),c=new Float32Array(H),gates=new Float64Array(4*H);
 for(let step=0;step<ids.length;step++){
  const j=reverse?ids.length-1-step:step,x=ids[j]*H,r=regions[j]*R;
  for(let k=0;k<4*H;k++){
   let sum=bi[k]+bh[k];
   for(let i=0;i<H;i++)sum+=wi[k*I+i]*embedding[x+i]+wh[k*H+i]*h[i];
   for(let i=0;i<R;i++)sum+=wi[k*I+H+i]*region[r+i];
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
export function neuralVector(model,word,marked){
 const {chars,regions,start,end}=neuralInput(word,marked),t=model.t,ids=chars.map(c=>model.ids.get(c)??1);
 const a=direction(ids,regions,t,false),b=direction(ids,regions,t,true);
 const pooled=new Float32Array(2*H);
 for(let k=0;k<H;k++){
  let x=0,y=0;
  for(let j=start;j<end;j++){x+=a[j][k];y+=b[j][k];}
  pooled[k]=x/(end-start);pooled[H+k]=y/(end-start);
 }
 return Float32Array.from({length:D},(_,k)=>{
  let s=t['out.bias'][k];for(let i=0;i<2*H;i++)s+=t['out.weight'][k*2*H+i]*pooled[i];return s;
 });
}
