// v99: isolated neural research lookups using the original UTF-16 selection.
import {selectedContext} from './research-lookup.mjs';
import {rankNeural} from './neural-rank-sidecar.mjs';

export function createNeuralResearchSession(readBundle){
 if(typeof readBundle!=='function')throw Error('Bundle reader required');
 let epoch=0,latest=0,cached=null,pending=null;
 function invalidate(){epoch++;latest++;cached=null;pending=null;}
 async function load(){
  if(cached)return cached;
  if(pending)return pending;
  const at=epoch;
  const promise=Promise.resolve().then(()=>readBundle()).then(row=>{
   if(!row)return {status:'not-installed'};
   if(row.assertionsEnabled!==false||!row.model||typeof row.version!=='string'||
    !/^[a-f0-9]{64}$/.test(row.encoderSha256)||!/^[a-f0-9]{64}$/.test(row.rankSha256))
    throw Error('Invalid research bundle');
   return {status:'ready',row};
  }).catch(()=>({status:'unavailable'})).then(state=>{
   if(at===epoch)cached=state;
   return state;
  });
  pending=promise;
  try{return await promise;}finally{if(pending===promise)pending=null;}
 }
 async function lookup(query){
  const at=epoch,ticket=++latest;
  const {text,start,end}=query;
  const selected=selectedContext(text,start,end);
  const loaded=await load();
  if(at!==epoch||ticket!==latest)return null;
  const row=loaded.row;
  const result={selection:{start,end,text:selected.target},offsetUnit:'UTF-16',
    semantic:row?rankNeural(row.model,selected.target,selected.marked):null,assertion:null};
  const bundle={status:loaded.status,...(row?{version:row.version,encoderSha256:row.encoderSha256,rankSha256:row.rankSha256}:{})};
  if(at!==epoch||ticket!==latest)return null;
  return {result,bundle,assertion:null};
 }
 return {lookup,invalidate};
}
