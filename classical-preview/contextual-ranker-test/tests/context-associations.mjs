// v40: distributional contextual word associations, NOT sense labels or probabilities.
// Train on approved research rows only; stop context at punctuation and missing words.
const han=/\p{Script=Han}/u,sep=/[\p{P}\p{Z}\s]/u;
const norm=s=>s.normalize('NFKC').toLowerCase();
const word=t=>typeof t?.form==='string'&&han.test(t.form)&&!sep.test(t.form)?norm(t.form):null;
const context=(tokens,i)=>{
 const out=[];
 for(const dir of [-1,1])for(let distance=1;distance<=2;distance++){
  const w=word(tokens[i+dir*distance]);if(!w)break;
  out.push((dir*distance)+':'+w);
 }
 return out;
};
export function learnAssociations(rows){
 const forms=new Map(),marginals=new Map();let occurrences=0;
 for(const row of rows)for(let i=0;i<row.tokens.length;i++){
  const w=word(row.tokens[i]);if(!w)continue;
  const e=forms.get(w)||{count:0,contexts:new Map(),tags:new Map()};
  forms.set(w,e);e.count++;occurrences++;
  const pos=row.tokens[i].pos;if(pos)e.tags.set(pos,(e.tags.get(pos)||0)+1);
  for(const cue of context(row.tokens,i)){
   e.contexts.set(cue,(e.contexts.get(cue)||0)+1);
   marginals.set(cue,(marginals.get(cue)||0)+1);
  }
 }
 return {forms,marginals,occurrences};
}
export function rankContext(model,tokens,i,candidates){
 const cues=context(tokens,i);
 return candidates.filter(w=>model.forms.has(w)).map(w=>{
  const e=model.forms.get(w);let score=0,matched=0;
  for(const cue of cues){
   const global=model.marginals.get(cue)||0;if(global<2)continue;
   const n=e.contexts.get(cue)||0,prior=global/model.occurrences;
   // Shrink sparse observations toward the overall directional-context rate.
   const ratio=(n+8*prior)/(e.count+8)/prior;
   score+=Math.max(-3,Math.min(3,Math.log(ratio)));
   if(n>=2)matched++;
  }
  return {word:w,count:e.count,score,matched};
 }).sort((a,b)=>b.score-a.score||b.count-a.count||a.word.localeCompare(b.word));
}
export function evaluateAssociations(model,rows,{limit=3000,candidateModel=model}={}){
 const byTag=new Map();
 for(const [w,e] of candidateModel.forms)if(e.count>=3)for(const [tag,n] of e.tags){
  if(n<2)continue;const a=byTag.get(tag)||[];a.push({w,count:e.count});byTag.set(tag,a);
 }
 for(const a of byTag.values())a.sort((a,b)=>a.count-b.count||a.w.localeCompare(b.w));
 let eligible=0,evaluated=0,frequencyCorrect=0,contextCorrect=0,contextTop3=0,withRepeatedCue=0,reciprocalRank=0;
 for(const row of rows)for(let i=0;i<row.tokens.length;i++){
  if(evaluated>=limit)break;
  const w=word(row.tokens[i]),e=candidateModel.forms.get(w),tag=row.tokens[i].pos;
  if(!w||!e||e.count<3||!context(row.tokens,i).length)continue;
  eligible++;
  // Oracle gold POS restricts the distractors. This is a cloze diagnostic, not real lookup.
  const pool=(byTag.get(tag)||[]).filter(x=>x.w!==w&&x.count>=e.count/2&&x.count<=e.count*2);
  if(pool.length<9)continue;
  // Spread deterministic distractors over the frequency-sorted pool.
  const alternatives=Array.from({length:9},(_,j)=>pool[Math.floor(j*pool.length/9)].w);
  const candidates=[w,...alternatives];
  const ranked=rankContext(model,row.tokens,i,candidates);
  if(ranked.length!==10)throw Error('Candidate missing from evaluation model');
  const freq=[...ranked].sort((a,b)=>b.count-a.count||a.word.localeCompare(b.word));
  const r=ranked.findIndex(x=>x.word===w);
  evaluated++;frequencyCorrect+=Number(freq[0].word===w);contextCorrect+=Number(r===0);contextTop3+=Number(r<3);reciprocalRank+=1/(r+1);withRepeatedCue+=Number(ranked[0].matched>0);
 }
 return {eligible,evaluated,frequencyCorrect,contextCorrect,contextTop3,withRepeatedCue,frequencyAccuracy:evaluated?frequencyCorrect/evaluated:null,contextAccuracy:evaluated?contextCorrect/evaluated:null,mrr:evaluated?reciprocalRank/evaluated:null,candidateVocabulary:candidateModel.forms.size,scope:'10-way artificial word cloze; gold segmentation and POS; no dictionary sense labels'};
}
