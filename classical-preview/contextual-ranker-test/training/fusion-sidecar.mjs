// v82: bind fusion ranking to its validated grammatical checkpoint.
import {loadStatic,rankStatic} from './static-sidecar.mjs';
import {loadSequence} from './sequence-sidecar.mjs';
import {loadNormalization} from './normalization-sidecar.mjs';
import {GRAMMAR_KEYS,predictGrammarVector} from './fusion-grammar.mjs';
export async function loadFusion(raw,jointBytes,normalizationRaw){
 const model=loadStatic(raw,{grammarKeys:GRAMMAR_KEYS});
 if(!(jointBytes instanceof ArrayBuffer)||!jointBytes.byteLength||jointBytes.byteLength>40*1024*1024)throw Error('Invalid joint checkpoint bytes');
 const bytes=jointBytes.slice(0);
 const digest=await crypto.subtle.digest('SHA-256',bytes);
 const hash=Array.from(new Uint8Array(digest),v=>v.toString(16).padStart(2,'0')).join('');
 if(hash!==model.jointSha256)throw Error('Fusion joint checkpoint mismatch');
 const joint=loadSequence(JSON.parse(new TextDecoder('utf-8',{fatal:true}).decode(bytes)));
 if(!joint.joint)throw Error('Joint checkpoint required');
 const normalization=loadNormalization(normalizationRaw);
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
