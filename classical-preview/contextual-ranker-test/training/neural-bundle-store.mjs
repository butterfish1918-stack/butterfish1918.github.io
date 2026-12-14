// v98: independent atomic neural bundle storage; no reader data or production activation.
import {loadNeuralRank} from './neural-rank-sidecar.mjs';
const DB='athenaeum-neural-research-bundle-v1',STORE='bundles',KEY='active';
const LIMITS={encoder:10*1024*1024,rank:40*1024*1024};
const validVersion=v=>typeof v==='string'&&/^[A-Za-z0-9][A-Za-z0-9._-]{0,63}$/.test(v);
function open(){
 return new Promise((resolve,reject)=>{
  const req=indexedDB.open(DB,1);
  req.onupgradeneeded=()=>req.result.createObjectStore(STORE);
  req.onsuccess=()=>resolve(req.result);
  req.onerror=()=>reject(req.error);req.onblocked=()=>reject(Error('Neural bundle database blocked'));
 });
}
async function transact(mode,action,signal){
 if(signal?.aborted)throw Error('Neural bundle installation cancelled');
 const db=await open();
 try{
  if(signal?.aborted)throw Error('Neural bundle installation cancelled');
  return await new Promise((resolve,reject)=>{
   const tx=db.transaction(STORE,mode);let value;
   const abort=()=>{try{tx.abort();}catch{}};
   const cleanup=()=>signal?.removeEventListener('abort',abort);
   tx.oncomplete=()=>{cleanup();resolve(value);};
   tx.onerror=()=>{cleanup();reject(tx.error||Error('Neural bundle transaction failed'));};
   tx.onabort=()=>{cleanup();reject(tx.error||Error('Neural bundle transaction aborted'));};
   signal?.addEventListener('abort',abort,{once:true});
   if(signal?.aborted){abort();return;}
   try{const req=action(tx.objectStore(STORE));req.onsuccess=()=>{value=req.result;};}
   catch(e){abort();cleanup();reject(e);}
  });
 }finally{db.close();}
}
function snapshot(bytes,manifest,kind){
 if(!(bytes instanceof ArrayBuffer)||!bytes.byteLength||bytes.byteLength>LIMITS[kind]||
 !manifest||manifest.bytes!==bytes.byteLength||typeof manifest.sha256!=='string'||!/^[a-f0-9]{64}$/.test(manifest.sha256))
  throw Error('Invalid '+kind+' manifest');
 return {bytes:bytes.slice(0),byteLength:bytes.byteLength,sha256:manifest.sha256};
}
async function verifyPart(part,kind){
 if(!(part?.bytes instanceof ArrayBuffer)||!part.bytes.byteLength||part.bytes.byteLength>LIMITS[kind]||
 part.byteLength!==part.bytes.byteLength||typeof part.sha256!=='string'||!/^[a-f0-9]{64}$/.test(part.sha256))throw Error('Invalid saved '+kind);
 const hash=Array.from(new Uint8Array(await crypto.subtle.digest('SHA-256',part.bytes)),v=>v.toString(16).padStart(2,'0')).join('');
 if(hash!==part.sha256)throw Error(kind+' integrity mismatch');
}
async function verify(row){
 if(!validVersion(row?.version))throw Error('Invalid bundle version');
 await Promise.all([verifyPart(row.encoder,'encoder'),verifyPart(row.rank,'rank')]);
 const raw=JSON.parse(new TextDecoder('utf-8',{fatal:true}).decode(row.rank.bytes));
 if(raw.encoderSha256!==row.encoder.sha256)throw Error('Incompatible bundle dependency');
 return loadNeuralRank(raw,row.encoder.bytes);
}
function result(row,model){
 return {version:row.version,encoderSha256:row.encoder.sha256,rankSha256:row.rank.sha256,
 byteLength:row.encoder.byteLength+row.rank.byteLength,model,assertionsEnabled:false};
}
export async function installNeuralBundle(encoderBytes,rankBytes,manifest,{signal}={}){
 if(!validVersion(manifest?.version)||signal?.aborted)throw Error('Invalid or cancelled bundle installation');
 // Snapshot both parts and metadata before the first asynchronous operation.
 const row={version:manifest.version,encoder:snapshot(encoderBytes,manifest.encoder,'encoder'),
 rank:snapshot(rankBytes,manifest.rank,'rank')};
 const model=await verify(row);
 if(signal?.aborted)throw Error('Neural bundle installation cancelled');
 // Single record, single transaction; neither dependency can be updated alone.
 await transact('readwrite',s=>s.put(row,KEY),signal);
 return result(row,model);
}
export async function readNeuralBundle(){
 const row=await transact('readonly',s=>s.get(KEY));
 return row?result(row,await verify(row)):null;
}
export async function removeNeuralBundle(){
 await transact('readwrite',s=>s.delete(KEY));
}
