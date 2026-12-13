// v26 research-only averaged perceptron for character-level word boundaries.
// No network, lexical senses, grammar assertions, or dependence on gold boundaries at inference.
const sep=/[\p{P}\p{Z}\s]/u;
const category=c=>c===undefined?'edge':/\p{Script=Han}/u.test(c)?'han':/\p{N}/u.test(c)?'number':/\p{Script=Latin}/u.test(c)?'latin':sep.test(c)?'separator':'other';
const normalize=s=>s.normalize('NFKC').toLowerCase().trim();
const bucket=n=>n>=100?'100+':n>=20?'20+':n>=5?'5+':n>=2?'2+':n?'1':'0';
// v28: lexical productivity features count distinct word forms, not occurrences.
// A character seen in many different compounds can generalise to unseen words.
const han=/^\p{Script=Han}+$/u;
function roleTable(words){
 const table=Object.create(null),seen=new Set();
 for(const raw of words){
  const word=normalize(raw);if(seen.has(word)||!han.test(word))continue;seen.add(word);
  const chars=[...word];if(chars.length>8)continue;
  for(let i=0;i<chars.length;i++){
   const row=table[chars[i]]??={single:0,initial:0,medial:0,final:0,total:0};
   row.total++;row[chars.length===1?'single':i===0?'initial':i===chars.length-1?'final':'medial']++;
  }
 }
 return table;
}
export function buildProductivity(counts,terms){
 return {dictionary:roleTable(terms.keys()),corpus:roleTable(Object.keys(counts).filter(k=>counts[k]>=2))};
}
const ratioBucket=(a,b)=>!b?'unknown':a===0?'0':a/b<.15?'low':a/b<.4?'medium':a/b<.7?'high':'very-high';
function productivityFeatures(chars,i,model){
 const out=[];
 for(const source of ['dictionary','corpus']){
  const table=model[source];if(!table)continue;
  const signature=[];
  for(let k=-2;k<=1;k++){
   const ch=chars[i+k],row=ch&&Object.hasOwn(table,ch)?table[ch]:null;
   if(!row){signature.push('unknown');continue;}
   const role=k<0?'final':'initial',r=ratioBucket(row[role],row.total);
   signature.push(r);
   out.push('prod:'+source+':'+k+':'+bucket(row.total));
   for(const label of ['single','initial','medial','final'])out.push('role:'+source+':'+k+':'+label+':'+ratioBucket(row[label],row.total));
  }
  out.push('rolepair:'+source+':'+signature[1]+':'+signature[2]);
 }
 return out;
}
// v33: raw corpus substrings are features, not word entries or pseudo-labels.
// Missing truncated-table counts are unobserved, not evidence of absence.
export function validateRawStatistics(raw){
 if(raw?.format!=='athenaeum-raw-ngram-research'||raw.schema!==1||raw.language!=='cmn'||raw.script!=='unconverted-mixed'||raw.purpose!=='research-only'||!raw.features||!raw.ngrams||!/^[a-f0-9]{64}$/.test(raw.source?.sha256||''))throw Error('Invalid raw corpus statistics');
 const features=Object.create(null);
 for(let n=1;n<=4;n++){
  const row=raw.features[n],summary=raw.ngrams[n];
  if(!row||typeof row!=='object'||Array.isArray(row)||!Number.isSafeInteger(summary?.occurrences)||summary.occurrences<1||Object.keys(row).length>50000)throw Error('Invalid raw count table');
  features[n]=Object.create(null);
  for(const [gram,count] of Object.entries(row)){
   if([...gram].length!==n||!han.test(gram)||!Number.isSafeInteger(count)||count<3||count>summary.occurrences)throw Error('Invalid raw ngram');
   features[n][gram]=count;
  }
 }
 return {features,source:raw.source.sha256,unigrams:raw.ngrams[1].occurrences};
}
const rawCount=(raw,n,k)=>Object.hasOwn(raw.features[n],k)?raw.features[n][k]:0;
const assocBucket=v=>v<0?'negative':v<2?'weak':v<5?'medium':v<8?'strong':'very-strong';
function rawFeatures(chars,i,raw){
 const out=[];
 for(let n=2;n<=4;n++)for(let left=0;left<=n;left++){
  const start=i-left,end=start+n;if(start<0||end>chars.length)continue;
  const gram=normalize(chars.slice(start,end).join('')),count=rawCount(raw,n,gram);
  if(!count)continue;
  out.push('raw:'+n+':'+left+':'+bucket(count));
  if(n===2){
   const [a,b]=[...gram],ca=rawCount(raw,1,a),cb=rawCount(raw,1,b);
   if(ca>=count&&cb>=count)out.push('rawassoc:'+left+':'+assocBucket(Math.log2(count*raw.unigrams/(ca*cb))));
  }
 }
 // Compare overlapping pairs on either side of a candidate gap only when both are observed.
 const pair=k=>k>=0&&k+2<=chars.length?rawCount(raw,2,normalize(chars.slice(k,k+2).join(''))):0;
 const middle=pair(i-1);
 if(middle)for(const [side,value] of [['left',pair(i-2)],['right',pair(i)]]){
  if(value)out.push('rawcontrast:'+side+':'+(middle>2*value?'higher':value>2*middle?'lower':'similar'));
 }
 return out;
}
function features(chars,i,counts,terms,productivity,raw){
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
 if(productivity)f.push(...productivityFeatures(chars,i,productivity));
 if(raw)f.push(...rawFeatures(chars,i,raw));
 return f;
}
function runs(text){
 const out=[];let chars=[],offsets=[],at=0;
 const flush=()=>{if(chars.length)out.push({chars,offsets:[...offsets,at]});chars=[];offsets=[];};
 for(const c of text){if(sep.test(c)){flush();at+=c.length;continue;}offsets.push(at);chars.push(c);at+=c.length;}flush();return out;
}
export function trainBoundaries(sentences,counts,terms,{epochs=8,productivity=false,rawStatistics=null,partialRows=[]}={}){
 const roleStats=productivity?buildProductivity(counts,terms):undefined;
 const raw=rawStatistics?validateRawStatistics(rawStatistics):undefined;
 const vocab=new Map(),samples=[];
 for(const sentence of sentences){
  if(sentence.multiword)continue;
  let text='',ends=new Set();
  for(const t of sentence.tokens){text+=t.form;ends.add(text.length);}
  // Match evaluation policy; punctuation within a token is outside this pilot.
  if(sentence.tokens.some(t=>[...t.form].some(c=>sep.test(c))&&!([...t.form].every(c=>sep.test(c)))))continue;
  for(const {chars,offsets} of runs(text))for(let i=1;i<chars.length;i++){
   const ids=features(chars,i,counts,terms,roleStats,raw).map(k=>{if(!vocab.has(k))vocab.set(k,vocab.size);return vocab.get(k);});
   samples.push({ids:Int32Array.from(ids),y:ends.has(offsets[i])?1:-1});
  }
 }
 // v41: partial rows retain full context but update only explicitly agreed gaps.
 const fullTrainingGaps=samples.length;
 for(const row of partialRows){
  if(typeof row.text!=='string'||!Array.isArray(row.labels)||[...row.text].length>256)throw Error('Invalid partial row');
  const offsets=[0];for(const ch of row.text)offsets.push(offsets.at(-1)+ch.length);
  const labels=new Map();
  for(const [i,y] of row.labels){
   if(!Number.isInteger(i)||i<=0||i>=offsets.length-1||![-1,1].includes(y)||labels.has(offsets[i]))throw Error('Invalid partial gap');
   labels.set(offsets[i],y);
  }
  let consumed=0;
  for(const {chars,offsets} of runs(row.text))for(let i=1;i<chars.length;i++){
   const y=labels.get(offsets[i]);if(y===undefined)continue;
   if(!han.test(chars[i-1])||!han.test(chars[i]))throw Error('Partial label crosses non-Han boundary');
   const ids=features(chars,i,counts,terms,roleStats,raw).map(k=>{if(!vocab.has(k))vocab.set(k,vocab.size);return vocab.get(k);});
   samples.push({ids:Int32Array.from(ids),y});consumed++;
  }
  if(consumed!==labels.size)throw Error('Unusable partial label');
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
 return {format:'athenaeum-character-boundary-research',schema:1,language:'zh-Hans',epochs,trainingGaps:samples.length,...(partialRows.length?{fullTrainingGaps,partialTrainingGaps:samples.length-fullTrainingGaps}:{}),weights,...(roleStats?{productivity:roleStats}:{}),...(raw?{rawStatistics:raw}:{})};
}
export function characterBoundaries(text,model,counts,terms){
 if(model?.format!=='athenaeum-character-boundary-research'||model.schema!==1||model.language!=='zh-Hans'||!model.weights)throw Error('Invalid boundary model');
 const spans=[];
 for(const {chars,offsets} of runs(text)){
  let start=0;
  for(let i=1;i<=chars.length;i++){
   let boundary=i===chars.length;
   if(!boundary){let score=0;for(const f of features(chars,i,counts,terms,model.productivity,model.rawStatistics)){const n=Object.hasOwn(model.weights,f)?model.weights[f]:0;if(Number.isFinite(n))score+=n;}boundary=score>=0;}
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
   let score=0;for(const f of features(chars,i,counts,terms,model.productivity,model.rawStatistics)){const v=Object.hasOwn(model.weights,f)?model.weights[f]:0;if(Number.isFinite(v))score+=v;}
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

// v30: joint semi-Markov segmentation + observed UPOS hypotheses.
// The state is (end offset, final tag), not just end offset. Unknown tags reset context.
// All scores are bounded heuristic evidence, not calibrated confidence.
const jointTags=['ADJ','ADP','ADV','AUX','CCONJ','DET','INTJ','NOUN','NUM','PART','PRON','PROPN','SCONJ','SYM','VERB','X'];
const positive=(row,k)=>row&&Object.hasOwn(row,k)&&Number.isSafeInteger(row[k])&&row[k]>0?row[k]:0;
export function decodeJoint(text,model,counts,terms,posModel,{bias=-2,lexicalWeight=2,maxSpan=24,tagWeight=.5}={}){
 if(model?.format!=='athenaeum-character-boundary-research'||model.schema!==1||model.language!=='zh-Hans'||!model.weights)throw Error('Invalid boundary model');
 if(posModel?.format!=='athenaeum-upos-model'||posModel.schema!==1||posModel.language!=='zh-Hans'||!posModel.forms||!posModel.transitions||!posModel.totals)throw Error('Invalid UPOS model');
 if(!Number.isFinite(bias)||Math.abs(bias)>4||!Number.isFinite(lexicalWeight)||lexicalWeight<0||lexicalWeight>2||!Number.isInteger(maxSpan)||maxSpan<2||maxSpan>64||!Number.isFinite(tagWeight)||tagWeight<0||tagWeight>2)throw Error('Invalid joint configuration');
 const spans=[],global=Object.create(null);let total=0;
 for(const a of jointTags)for(const b of jointTags){const n=positive(posModel.transitions[a],b);global[b]=(global[b]||0)+n;total+=n;}
 const choices=word=>{
  const row=Object.hasOwn(posModel.forms,word)?posModel.forms[word]:null;
  const obs=jointTags.reduce((s,t)=>s+positive(row,t),0);
  if(obs<2)return [{tag:null,score:0,observations:0}];
  return jointTags.filter(t=>positive(row,t)).map(tag=>{
   const n=positive(row,tag);
   return {tag,observations:n,score:Math.max(-2,Math.log(n/obs))*tagWeight};
  });
 };
 const transition=(a,b)=>{
  if(!a||!b||!total)return 0;
  const n=positive(posModel.transitions[a],b),den=positive(posModel.totals,a);
  if(!den||n>den)return 0;
  // Shrink sparse transition estimates toward the global tag distribution.
  const prior=((global[b]||0)+1)/(total+jointTags.length);
  const p=(n+20*prior)/(den+20);
  return tagWeight*Math.max(-1,Math.min(1,Math.log(p/prior)));
 };
 for(const {chars,offsets} of runs(text)){
  const n=chars.length,margins=new Float64Array(n+1);
  for(let i=1;i<n;i++){
   let score=0;for(const f of features(chars,i,counts,terms,model.productivity,model.rawStatistics)){const v=Object.hasOwn(model.weights,f)?model.weights[f]:0;if(Number.isFinite(v))score+=v;}
   margins[i]=score+bias;
  }
  const states=Array.from({length:n+1},()=>new Map());
  states[0].set(null,{score:0,tag:null,start:0,prev:null});
  for(let end=1;end<=n;end++){
   for(let start=Math.max(0,end-maxSpan);start<end;start++){
    const word=normalize(chars.slice(start,end).join('')),count=Object.hasOwn(counts,word)?counts[word]:0;
    const reward=end-start>1?lexicalWeight*((Number.isFinite(count)&&count>0?Math.min(1,Math.log1p(count)/Math.log(21)):0)+(terms.has(word)?.25:0)):0;
    const local=(end<n?margins[end]:0)+reward;
    for(const c of choices(word))for(const prev of states[start].values()){
     const score=prev.score+local+c.score+transition(prev.tag,c.tag),old=states[end].get(c.tag);
     if(!old||score>old.score||score===old.score&&start>old.start)states[end].set(c.tag,{score,tag:c.tag,observations:c.observations,start,end,prev});
    }
   }
  }
  const best=[...states[n].values()].sort((a,b)=>b.score-a.score||b.start-a.start||String(a.tag).localeCompare(String(b.tag)))[0],local=[];
  for(let p=best;p?.prev;p=p.prev)local.push({start:offsets[p.start],end:offsets[p.end],text:text.slice(offsets[p.start],offsets[p.end]),kind:'boundary-hypothesis',ids:[],tag:p.tag,observations:p.observations});
  spans.push(...local.reverse());
 }
 return spans;
}
