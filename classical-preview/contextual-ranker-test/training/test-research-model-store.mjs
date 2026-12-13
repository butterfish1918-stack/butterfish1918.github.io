import {installResearchModel,readResearchModel,removeResearchModel} from './research-model-store.mjs';
import {rankJoint} from './sequence-sidecar.mjs';
import {rankStatic} from './static-sidecar.mjs';
const assert=(condition,message)=>{if(!condition)throw Error(message);};
async function rejects(fn){let failed=false;try{await fn();}catch{failed=true;}assert(failed,'Expected rejection');}
const H=64;
function joint(){
 const shapes={'embedding.weight':[3,H],'rnn.weight_ih_l0':[4*H,H],'rnn.weight_hh_l0':[4*H,H],'rnn.bias_ih_l0':[4*H],'rnn.bias_hh_l0':[4*H],'rnn.weight_ih_l0_reverse':[4*H,H],'rnn.weight_hh_l0_reverse':[4*H,H],'rnn.bias_ih_l0_reverse':[4*H],'rnn.bias_hh_l0_reverse':[4*H],'out.weight':[4,2*H],'out.bias':[4],'pos.weight':[16,2*H],'pos.bias':[16]};
 const tensors={};for(const [k,shape] of Object.entries(shapes)){
  const bytes=new Uint8Array(shape.reduce((a,b)=>a*b,1)*4);
  let binary='';for(let i=0;i<bytes.length;i+=8192)binary+=String.fromCharCode(...bytes.subarray(i,i+8192));
  tensors[k]={shape,data:btoa(binary)};
 }
 return {format:'athenaeum-joint-lstm-research',schema:1,hidden:64,embedding:64,assertionsEnabled:false,characters:['甲'],tags:'ADJ ADP ADV AUX CCONJ DET INTJ NOUN NUM PART PRON PROPN SCONJ SYM VERB X'.split(' '),tensors};
}
function staticModel(){
 return {format:'athenaeum-static-student-research',schema:1,inventory:'CWN 2.0',assertionsEnabled:false,lexicalCap:256,teacherMix:.25,denseScale:1,windows:[3,8,24],table:{characters:['甲'],dimensions:32,scale:.1,int8Base64:btoa('\0'.repeat(32))},words:[{word:'甲',classes:['sample'],features:[],rows:[]}]};
}
async function encode(raw,version){
 const bytes=new TextEncoder().encode(JSON.stringify(raw)).buffer;
 const hash=await crypto.subtle.digest('SHA-256',bytes);
 return {bytes,manifest:{version,bytes:bytes.byteLength,sha256:Array.from(new Uint8Array(hash),v=>v.toString(16).padStart(2,'0')).join('')}};
}
export async function setup(){
 await removeResearchModel('joint');await removeResearchModel('static');
 localStorage.setItem('unrelated-reader-note','preserve me');
 const a=await encode(joint(),'v1'),b=await encode(staticModel(),'v1');
 await installResearchModel('joint',a.bytes,a.manifest);await installResearchModel('static',b.bytes,b.manifest);
 await rejects(()=>installResearchModel('joint',a.bytes,{...a.manifest,version:'v2',sha256:'0'.repeat(64)}));
 const invalid=await encode({...joint(),assertionsEnabled:true},'v2');
 await rejects(()=>installResearchModel('joint',invalid.bytes,invalid.manifest));
 const controller=new AbortController();const installing=installResearchModel('joint',a.bytes,{...a.manifest,version:'v2'},{signal:controller.signal});controller.abort();await rejects(()=>installing);
 assert((await readResearchModel('joint')).version==='v1','Failed update damaged prior model');
 const replacement=await encode(joint(),'v2');
 const pending=installResearchModel('joint',replacement.bytes,replacement.manifest);
 replacement.manifest.version='mutated';replacement.manifest.sha256='0'.repeat(64);
 await pending;
 assert((await readResearchModel('joint')).version==='v2','Manifest mutation leaked');
 return true;
}
export async function offline(){
 assert(localStorage.getItem('unrelated-reader-note')==='preserve me','Reader note lost');
 const j=await readResearchModel('joint'),s=await readResearchModel('static');
 assert(j?.version==='v2'&&s?.version==='v1','Models not persisted');
 assert(rankJoint(j.model,'甲').words.length===1&&rankJoint(j.model,'甲').assertion===null,'Joint inference failed');
 assert(rankStatic(s.model,'甲','<甲>').candidates[0].id==='sample','Static inference failed');
 await removeResearchModel('joint');
 assert(await readResearchModel('joint')===null,'Removal failed');
 assert((await readResearchModel('static')).version==='v1','Unrelated model lost');
 assert(localStorage.getItem('unrelated-reader-note')==='preserve me','Reader data removed');
 return true;
}
