// v79: lazy, isolated research inference session. No fetch or reader writes.
import {researchLookup} from './research-lookup.mjs';
const KINDS=['joint','static'];
export function createResearchSession(readModel){
 if(typeof readModel!=='function')throw Error('Model reader required');
 let epoch=0,latest=0,cache=null,pending=null;
 function invalidate(){epoch++;latest++;cache=null;pending=null;}
 async function load(){
  if(cache)return cache;
  if(pending)return pending;
  const at=epoch;
  const p=Promise.all(KINDS.map(async kind=>{
   try{
    const row=await readModel(kind);
    return [kind,row?{status:'ready',row}:{status:'not-installed'}];
   }catch{return [kind,{status:'unavailable'}];}
  })).then(entries=>{
   const value=Object.fromEntries(entries);
   if(at===epoch)cache=value;
   return value;
  });
  pending=p;
  try{return await p;}finally{if(pending===p)pending=null;}
 }
 async function lookup(query){
  const at=epoch,ticket=++latest;
  const loaded=await load();
  if(at!==epoch||ticket!==latest)return null;
  const models=Object.fromEntries(KINDS.map(kind=>{
   const state=loaded[kind],row=state.row;
   return [kind,{status:state.status,...(row?{version:row.version,sha256:row.sha256}: {})}];
  }));
  const result=researchLookup({text:query.text,start:query.start,end:query.end,
   joint:loaded.joint.row?.model??null,staticModel:loaded.static.row?.model??null,
   normalization:query.normalization??null});
  if(at!==epoch||ticket!==latest)return null;
  return {result,models,assertion:null};
 }
 return {lookup,invalidate};
}
