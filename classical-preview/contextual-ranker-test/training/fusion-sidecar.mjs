// v83: bind fusion ranking to the exact grammatical checkpoint and normalization bytes.
import {loadStatic,rankStatic} from './static-sidecar.mjs';
import {loadSequence} from './sequence-sidecar.mjs';
import {loadNormalization} from './normalization-sidecar.mjs';
import {GRAMMAR_KEYS,predictGrammarVector} from './fusion-grammar.mjs';
async function verifiedBytes(input,expected,limit,label){
 if(!(input instanceof ArrayBuffer)||!input.byteLength||input.byteLength>limit||typeof expected!=='string'||!/^[a-f0-9]{64}$/.test(expected))throw Error('Invalid '+label+' manifest');
 const bytes=input.slice(0);
 const digest=await crypto.subtle.digest('SHA-256',bytes);
 const hash=Array.from(new Uint8Array(digest),v=>v.toString(16).padStart(2,'0')).join('');
 if(hash!==expected)throw Error(label+' mismatch');
 return bytes;
}
export async function loadFusion(raw,jointBytes,normalizationBytes){
 const model=loadStatic(raw,{grammarKeys:GRAMMAR_KEYS});
 const normalizationSha256=raw.normalization.sha256;
 // Snapshot both input buffers before either asynchronous digest can yield.
 const [jointRaw,normRaw]=await Promise.all([
  verifiedBytes(jointBytes,model.jointSha256,40*1024*1024,'Fusion joint checkpoint'),
  verifiedBytes(normalizationBytes,normalizationSha256,1024*1024,'Fusion normalization table')
 ]);
 const decode=bytes=>JSON.parse(new TextDecoder('utf-8',{fatal:true}).decode(bytes));
 const joint=loadSequence(decode(jointRaw));
 if(!joint.joint)throw Error('Joint checkpoint required');
 const normalization=loadNormalization(decode(normRaw));
 return {model,joint,normalization};
}
export function rankFusion(bundle,word,marked){
 const empty={inventory:bundle.model.inventory,candidates:[],assertion:null};
 if(!bundle.model.words.has(word))return empty;
 let features;
 try{features=predictGrammarVector(bundle.joint,bundle.normalization,word,marked);}
 catch{return empty;}
 return rankStatic(bundle.model,word,marked,features);
}
