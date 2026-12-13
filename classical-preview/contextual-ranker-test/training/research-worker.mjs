// v79: optional module worker; deliberately separate from the working reader worker.
import {readResearchModel} from './research-model-store.mjs';
import {createResearchSession} from './research-session.mjs';
const session=createResearchSession(readResearchModel);
let generation=0;
self.onmessage=async ({data:q})=>{
 if(!q||typeof q!=='object')return;
 if(q.kind==='invalidate'){generation++;session.invalidate();return;}
 if(q.kind!=='rank'||!Number.isSafeInteger(q.id))return;
 const at=++generation;
 try{
  const response=await session.lookup(q);
  if(response&&at===generation)self.postMessage({id:q.id,...response});
 }catch{
  // No selected passages, notes or internal storage details in error messages.
  if(at===generation)self.postMessage({id:q.id,error:'Research lookup unavailable',assertion:null});
 }
};
