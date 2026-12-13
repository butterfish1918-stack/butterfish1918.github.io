// v26 research-only averaged perceptron for character-level word boundaries.
// No network, lexical senses, grammar assertions, or dependence on gold boundaries at inference.
const sep=/[\p{P}\p{Z}\s]/u;
const category=c=>c===undefined?'edge':/\p{Script=Han}/u.test(c)?'han':/\p{N}/u.test(c)?'number':/\p{Script=Latin}/u.test(c)?'latin':sep.test(c)?'separator':'other';
const normalize=s=>s.normalize('NFKC').toLowerCase().trim();
const bucket=n=>n>=100?'100+':n>=20?'20+':n>=5?'5+':n>=2?'2+':n?'1':'0';
function features(chars,i,counts,terms){
 const c=k=>chars[i+k]??'\u0000',f=['bias'];
 for(let k=-3;k<=2;k++){f.push('c'+k+':'+c(k));f.push('t'+k+':'+category(chars[i+k]));}
 for(let k=-3;k<=1;k++)f.push('b'+k+':'+c(k)+c(k+1));
 for(let k=-3;k<=0;k++)f.push('tri'+k+':'+c(k)+c(k+1)+c(k+2));
 f.push('types:'+category(chars[i-1])+':'+category(chars[i]));
 // Word-form observations at/around the gap. No annotation from the evaluated passage.
 for(let len=2;len<=4;len++)for(let left=0;left<=len;left++){
  const start=i-left,end=start+len;
  if(start<0||end>chars.length)continue;
  const word=normalize(chars.slice(start,end).join('')),n=Object.hasOwn(counts,word)?counts[word]:0;
  if(n)f.push('freq:'+len+':'+left+':'+bucket(n));
  if(terms.has(word))f.push('dict:'+len+':'+left);
 }
 return f;
}
function runs(text){
 const out=[];let chars=[],offsets=[],at=0;
 const flush=()=>{if(chars.length)out.push({chars,offsets:[...offsets,at]});chars=[];offsets=[];};
 for(const c of text){if(sep.test(c)){flush();at+=c.length;continue;}offsets.push(at);chars.push(c);at+=c.length;}flush();return out;
}
export function trainBoundaries(sentences,counts,terms,{epochs=8}={}){
 const vocab=new Map(),samples=[];
 for(const sentence of sentences){
  if(sentence.multiword)continue;
  let text='',ends=new Set();
  for(const t of sentence.tokens){text+=t.form;ends.add(text.length);}
  // Match evaluation policy; punctuation within a token is outside this pilot.
  if(sentence.tokens.some(t=>[...t.form].some(c=>sep.test(c))&&!([...t.form].every(c=>sep.test(c)))))continue;
  for(const {chars,offsets} of runs(text))for(let i=1;i<chars.length;i++){
   const ids=features(chars,i,counts,terms).map(k=>{if(!vocab.has(k))vocab.set(k,vocab.size);return vocab.get(k);});
   samples.push({ids:Int32Array.from(ids),y:ends.has(offsets[i])?1:-1});
  }
 }
 if(!samples.length)throw Error('No training gaps');
 const w=new Float64Array(vocab.size),total=new Float64Array(vocab.size),last=new Float64Array(vocab.size);
 let step=0,seed=20261213;
 const order=Int32Array.from(samples.keys());
 for(let epoch=0;epoch<epochs;epoch++){
  for(let i=order.length-1;i>0;i--){seed=(Math.imul(seed,1664525)+1013904223)>>>0;const j=seed%(i+1),a=order[i];order[i]=order[j];order[j]=a;}
  for(const n of order){
   step++;const {ids,y}=samples[n];let score=0;for(const id of ids)score+=w[id];
   if(y*score<=0)for(const id of ids){total[id]+=(step-last[id])*w[id];last[id]=step;w[id]+=y;}
  }
 }
 const weights=Object.create(null);
 for(const [key,id] of vocab){const value=(total[id]+(step+1-last[id])*w[id])/(step+1);if(value!==0)weights[key]=value;}
 return {format:'athenaeum-character-boundary-research',schema:1,language:'zh-Hans',epochs,trainingGaps:samples.length,weights};
}
export function characterBoundaries(text,model,counts,terms){
 if(model?.format!=='athenaeum-character-boundary-research'||model.schema!==1||model.language!=='zh-Hans'||!model.weights)throw Error('Invalid boundary model');
 const spans=[];
 for(const {chars,offsets} of runs(text)){
  let start=0;
  for(let i=1;i<=chars.length;i++){
   let boundary=i===chars.length;
   if(!boundary){let score=0;for(const f of features(chars,i,counts,terms)){const n=Object.hasOwn(model.weights,f)?model.weights[f]:0;if(Number.isFinite(n))score+=n;}boundary=score>=0;}
   if(boundary){spans.push({start:offsets[start],end:offsets[i],text:text.slice(offsets[start],offsets[i]),kind:'boundary-hypothesis',ids:[]});start=i;}
  }
 }
 return spans;
}

// v27 semi-Markov decoder. Preserve v26 as the frozen independent-gap baseline.
// Scores are uncalibrated ranking margins, not probabilities or lexical assertions.
export function decodeBoundaries(text,model,counts,terms,{bias=0,lexicalWeight=0,maxSpan=24}={}){
 if(model?.format!=='athenaeum-character-boundary-research'||model.schema!==1||model.language!=='zh-Hans'||!model.weights)throw Error('Invalid boundary model');
 if(!Number.isFinite(bias)||Math.abs(bias)>4||!Number.isFinite(lexicalWeight)||lexicalWeight<0||lexicalWeight>2||!Number.isInteger(maxSpan)||maxSpan<2||maxSpan>64)throw Error('Invalid decoder configuration');
 const spans=[];
 for(const {chars,offsets} of runs(text)){
  const n=chars.length,margins=new Float64Array(n+1);
  for(let i=1;i<n;i++){
   let score=0;for(const f of features(chars,i,counts,terms)){const v=Object.hasOwn(model.weights,f)?model.weights[f]:0;if(Number.isFinite(v))score+=v;}
   margins[i]=score+bias;
  }
  const best=new Float64Array(n+1).fill(-Infinity),back=new Int32Array(n+1).fill(-1);
  best[0]=0;
  for(let end=1;end<=n;end++){
   for(let start=Math.max(0,end-maxSpan);start<end;start++){
    const word=normalize(chars.slice(start,end).join('')),count=Object.hasOwn(counts,word)?counts[word]:0;
    // Only attested multi-character forms receive a bounded reward.
    // Novel forms remain possible, including those absent from the dictionary.
    const reward=end-start>1?lexicalWeight*((Number.isFinite(count)&&count>0?Math.min(1,Math.log1p(count)/Math.log(21)):0)+(terms.has(word)?.25:0)):0;
    const score=best[start]+(end<n?margins[end]:0)+reward;
    // Prefer shorter final spans on exact ties, matching independent gaps at zero.
    if(score>best[end]||score===best[end]&&start>back[end]){best[end]=score;back[end]=start;}
   }
  }
  const local=[];for(let end=n;end>0;){const start=back[end];if(start<0)throw Error('Incomplete boundary path');local.push({start:offsets[start],end:offsets[end],text:text.slice(offsets[start],offsets[end]),kind:'boundary-hypothesis',ids:[]});end=start;}
  spans.push(...local.reverse());
 }
 return spans;
}
