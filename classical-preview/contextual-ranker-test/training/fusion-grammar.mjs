// v82: reproduce the 87 training-time grammatical features in JavaScript.
import {UPOS,sequenceHeads,decodeSequence} from './sequence-sidecar.mjs';
import {selectedContext,constrainLabels} from './research-lookup.mjs';
export const GRAMMAR_KEYS=Object.freeze([...['target','L1','L2','R1','R2'].flatMap(p=>UPOS.map(t=>p+':'+t)),...['L1','L2','R1','R2'].map(p=>p+':missing'),'boundary:aligned','boundary:conflict','boundary:constraint-cost']);
const indices=new Map(GRAMMAR_KEYS.map((k,i)=>[k,i]));
function spans(labels){
 const out=[];let l=0;
 for(let i=0;i<labels.length;i++)if(labels[i]===2||labels[i]===3){out.push([l,i+1]);l=i+1;}
 if(l!==labels.length)throw Error('Unclosed boundary path');
 return out;
}
export function grammarVector(boundary,pos,start,end){
 if(!Number.isInteger(start)||!Number.isInteger(end)||start<0||start>=end||end>boundary.length||pos.length!==boundary.length)throw Error('Invalid grammatical span');
 const features=new Float32Array(GRAMMAR_KEYS.length);
 const set=(key,value)=>{features[indices.get(key)]=Math.fround(value);};
 const add=(prefix,l,r)=>{
  const scores=new Float64Array(UPOS.length);
  for(let i=l;i<r;i++)for(let k=0;k<scores.length;k++)scores[k]+=pos[i][k];
  for(let k=0;k<scores.length;k++)scores[k]/=r-l;
  const max=Math.max(...scores),exps=Array.from(scores,s=>Math.exp(s-max)),sum=exps.reduce((a,b)=>a+b,0);
  for(let k=0;k<UPOS.length;k++)set(prefix+':'+UPOS[k],exps[k]/sum);
 };
 add('target',start,end);
 const original=decodeSequence(boundary),constrained=constrainLabels(boundary,start,end);
 const aligned=spans(original).some(([l,r])=>l===start&&r===end);
 set(aligned?'boundary:aligned':'boundary:conflict',1);
 let delta=0;for(let i=0;i<original.length;i++)delta+=boundary[i][original[i]]-boundary[i][constrained[i]];
 set('boundary:constraint-cost',Math.min(1,Math.max(0,delta)/20));
 const path=spans(constrained);
 const left=path.filter(([,r])=>r<=start).slice(-2).reverse(),right=path.filter(([l])=>l>=end).slice(0,2);
 for(const [side,list] of [['L',left],['R',right]])for(let i=0;i<2;i++){
  const key=side+(i+1);
  if(list[i])add(key,...list[i]);else set(key+':missing',1);
 }
 return features;
}
export function predictGrammarVector(joint,normalization,word,marked){
 if(!joint?.joint||!(normalization instanceof Map))throw Error('Validated joint model and normalization required');
 const marker='<'+word+'>',at=marked.indexOf(marker);
 if(at<0||marked.indexOf(marker,at+marker.length)>=0||/[<>]/.test(marked.slice(0,at)+marked.slice(at+marker.length)))throw Error('Invalid marked occurrence');
 const text=marked.slice(0,at)+word+marked.slice(at+marker.length);
 const c=selectedContext(text,at,at+word.length);
 const run=c.run.map(ch=>normalization.get(ch)??ch).join('');
 const {boundary,pos}=sequenceHeads(joint,run);
 return grammarVector(boundary,pos,c.targetStart,c.targetEnd);
}
