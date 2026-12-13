// v76: isolated offline research model store. No reader data, network, or production activation.
import {loadSequence} from './sequence-sidecar.mjs';
import {loadStatic} from './static-sidecar.mjs';
const DB='athenaeum-contextual-ranker-research-models-v1';
const STORE='models';
const KINDS=new Set(['joint','static']);
const MAX_BYTES=40*1024*1024;
const validKind=k=>{if(!KINDS.has(k))throw Error('Unknown research model kind');};
function openDB(){
 return new Promise((resolve,reject)=>{
  const req=indexedDB.open(DB,1);
  req.onupgradeneeded=()=>req.result.createObjectStore(STORE,{keyPath:'kind'});
  req.onsuccess=()=>resolve(req.result);req.onerror=()=>reject(req.error);
  req.onblocked=()=>reject(Error('Model database upgrade blocked'));
 });
}
async function transaction(mode,action){
 const db=await openDB();
 try{return await new Promise((resolve,reject)=>{
  const tx=db.transaction(STORE,mode);let result;
  tx.oncomplete=()=>resolve(result);tx.onerror=()=>reject(tx.error||Error('Model transaction failed'));
  tx.onabort=()=>reject(tx.error||Error('Model transaction aborted'));
  try{const req=action(tx.objectStore(STORE));req.onsuccess=()=>{result=req.result;};}
  catch(e){try{tx.abort();}catch{}reject(e);}
 });}finally{db.close();}
}
async function verify(kind,bytes,sha256){
 validKind(kind);
 if(!(bytes instanceof ArrayBuffer)||!bytes.byteLength||bytes.byteLength>MAX_BYTES||typeof sha256!=='string'||!/^[a-f0-9]{64}$/.test(sha256))throw Error('Invalid research model manifest');
 const digest=await crypto.subtle.digest('SHA-256',bytes);
 const actual=Array.from(new Uint8Array(digest),v=>v.toString(16).padStart(2,'0')).join('');
 if(actual!==sha256)throw Error('Research model integrity mismatch');
 const raw=JSON.parse(new TextDecoder('utf-8',{fatal:true}).decode(bytes));
 if(kind==='joint'){
  const model=loadSequence(raw);
  if(!model.joint)throw Error('Joint model required');
  return model;
 }
 return loadStatic(raw);
}
export async function installResearchModel(kind,bytes,manifest,{signal}={}){
 validKind(kind);
 if(!(bytes instanceof ArrayBuffer)||!bytes.byteLength||bytes.byteLength>MAX_BYTES)throw Error('Invalid model bytes');
 if(!manifest||typeof manifest.version!=='string'||!/^[A-Za-z0-9][A-Za-z0-9._-]{0,63}$/.test(manifest.version)||manifest.bytes!==bytes?.byteLength)throw Error('Invalid version or byte count');
 if(signal?.aborted)throw Error('Model installation cancelled');
 // Snapshot the input before asynchronous validation. Do not expose the stored buffer.
 const {version,sha256}=manifest;
 const copy=bytes.slice(0);
 const model=await verify(kind,copy,sha256);
 if(signal?.aborted)throw Error('Model installation cancelled');
 // Atomic replacement: a failed validation never touches the active record.
 // Abort is supported until the committing transaction has completed.
 const db=await openDB();
 try{
  if(signal?.aborted)throw Error('Model installation cancelled');
  await new Promise((resolve,reject)=>{
   const tx=db.transaction(STORE,'readwrite');
   const abort=()=>{try{tx.abort();}catch{}};
   const done=()=>signal?.removeEventListener('abort',abort);
   tx.oncomplete=()=>{done();resolve();};
   tx.onerror=()=>{done();reject(tx.error||Error('Model write failed'));};
   tx.onabort=()=>{done();reject(tx.error||Error('Model installation cancelled'));};
   signal?.addEventListener('abort',abort,{once:true});
   if(signal?.aborted){abort();return;}
   try{tx.objectStore(STORE).put({kind,version,sha256,byteLength:copy.byteLength,bytes:copy});}
   catch(e){abort();done();reject(e);}
  });
 }finally{db.close();}
 return {kind,version,model,assertionsEnabled:false};
}
export async function readResearchModel(kind){
 validKind(kind);
 const row=await transaction('readonly',s=>s.get(kind));
 if(!row)return null;
 if(row.byteLength!==row.bytes?.byteLength||typeof row.version!=='string')throw Error('Invalid saved research model');
 const model=await verify(kind,row.bytes,row.sha256);
 return {kind,version:row.version,sha256:row.sha256,byteLength:row.byteLength,model,assertionsEnabled:false};
}
export async function removeResearchModel(kind){
 validKind(kind);
 await transaction('readwrite',s=>s.delete(kind));
}
