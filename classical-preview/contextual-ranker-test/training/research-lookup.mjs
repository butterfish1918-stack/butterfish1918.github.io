// v77: reader-facing, pure research lookup. Source offsets are UTF-16.
// Never maps CWN IDs to dictionary IDs or changes the working reader.
import {sequenceHeads,decodeSequence,tagSpans} from './sequence-sidecar.mjs';
import {rankStatic} from './static-sidecar.mjs';
const separator=c=>/[\p{P}\p{Z}\s]/u.test(c);
export function selectedContext(text,start,end){
 if(typeof text!=='string'||text.length>1000000||!Number.isSafeInteger(start)||!Number.isSafeInteger(end)||start<0||end>text.length||start>=end)throw Error('Invalid source selection');
 // Reject selections that split supplementary-plane characters.
 const split=i=>i>0&&i<text.length&&/[\uD800-\uDBFF]/.test(text[i-1])&&/[\uDC00-\uDFFF]/.test(text[i]);
 if(split(start)||split(end))throw Error('Selection splits a Unicode character');
 const target=text.slice(start,end),chars=[...target];
 if(chars.length>64||chars.some(separator))throw Error('Unsupported selected word');
 const left=[...text.slice(Math.max(0,start-50),start)].slice(-24);
 const right=[...text.slice(end,Math.min(text.length,end+50))].slice(0,24);
 // Preserve original lexical context, including punctuation.
 const marked=left.join('')+'<'+target+'>'+right.join('');
 const l=[];for(let i=left.length-1;i>=0&&!separator(left[i]);i--)l.unshift(left[i]);
 const r=[];for(let i=0;i<right.length&&!separator(right[i]);i++)r.push(right[i]);
 const run=[...l,...chars,...r];
 const offsets=[start-l.join('').length];
 for(const c of run)offsets.push(offsets.at(-1)+c.length);
 return {target,marked,run,offsets,targetStart:l.length,targetEnd:l.length+chars.length};
}
export function constrainLabels(boundary,start,end){
 if(!Number.isInteger(start)||!Number.isInteger(end)||start<0||start>=end||end>boundary.length)throw Error('Invalid constraint');
 const width=end-start,target=width===1?[3]:[0,...Array(width-2).fill(1),2];
 return [...decodeSequence(boundary.slice(0,start)),...target,...decodeSequence(boundary.slice(end))];
}
export function researchLookup({text,start,end,joint=null,staticModel=null,normalization=null}){
 const c=selectedContext(text,start,end);
 // Conversion map is optional and externally supplied. Never changes the source.
 if(normalization!==null&&!(normalization instanceof Map))throw Error('Invalid normalization map');
 const normalized=c.run.map(ch=>{
  const mapped=normalization?.get(ch);
  return typeof mapped==='string'&&[...mapped].length===1&&!separator(mapped)?mapped:ch;
 }).join('');
 const out={selection:{start,end,text:c.target},offsetUnit:'UTF-16',grammar:null,semantic:null,assertion:null};
 if(joint){
  const {boundary,pos}=sequenceHeads(joint,normalized);
  if(!pos)throw Error('Joint model required');
  const independent=decodeSequence(boundary),constrained=constrainLabels(boundary,c.targetStart,c.targetEnd);
  const map=labels=>tagSpans(labels,pos).map(w=>({start:c.offsets[w.start],end:c.offsets[w.end],text:text.slice(c.offsets[w.start],c.offsets[w.end]),tag:w.tag}));
  const original=map(independent);
  const aligned=original.some(w=>w.start===start&&w.end===end);
  let cost=0;for(let i=0;i<independent.length;i++)cost+=boundary[i][independent[i]]-boundary[i][constrained[i]];
  out.grammar={independent:original,selected:map(constrained),boundaryConflict:!aligned,constraintCost:Math.max(0,cost),unknownCharacters:[...normalized].filter(ch=>!joint.ids.has(ch)).length,normalized:normalized!==c.run.join('')};
 }
 if(staticModel){
  // Original word spelling and context are mandatory for the CWN student.
  out.semantic=rankStatic(staticModel,c.target,c.marked);
 }
 return out;
}
