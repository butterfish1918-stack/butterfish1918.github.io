// v99: dedicated optional neural research worker, independent of the working reader.
import {readNeuralBundle} from './neural-bundle-store.mjs';
import {createNeuralResearchSession} from './neural-research-session.mjs';
const session=createNeuralResearchSession(readNeuralBundle);
let generation=0;
self.onmessage=async({data:q})=>{
 if(!q||typeof q!=='object')return;
 if(q.kind==='invalidate'){generation++;session.invalidate();return;}
 if(q.kind!=='rank'||!Number.isSafeInteger(q.id))return;
 const at=++generation;
 try{
  const result=await session.lookup(q);
  if(result&&at===generation)self.postMessage({id:q.id,...result});
 }catch{
  if(at===generation)self.postMessage({id:q.id,error:'Neural research lookup unavailable',assertion:null});
 }
};
