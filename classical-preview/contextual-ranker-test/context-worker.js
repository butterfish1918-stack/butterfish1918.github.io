/* Pilot worker; no network service or external inference. */
importScripts('./context-ranker.js');
const indexes=new Map(),inflight=new Map();
let epoch=0;
const dbName='contextual-ranker-test-language-packs-v1';
const descriptors={'modern-mandarin-reference':'./packs/modern-context-evidence-1.0.1.json','classical-chinese-reference':'./packs/classical-context-evidence-1.0.0.json'};
const read=async id=>{const db=await new Promise((resolve,reject)=>{const q=indexedDB.open(dbName,1);q.onupgradeneeded=()=>q.result.createObjectStore('downloads',{keyPath:'id'});q.onsuccess=()=>resolve(q.result);q.onerror=()=>reject(q.error);});try{return await new Promise((resolve,reject)=>{const q=db.transaction('downloads','readonly').objectStore('downloads').get(id);q.onsuccess=()=>resolve(q.result);q.onerror=()=>reject(q.error);});}finally{db.close();}};
const hex=bytes=>Array.from(new Uint8Array(bytes),b=>b.toString(16).padStart(2,'0')).join('');
async function load(id,at){
 if(indexes.has(id))return indexes.get(id);
 if(inflight.has(id))return inflight.get(id);
 const promise=(async()=>{const row=await read(id);if(!row?.raw||!row.sha256)throw Error('Installed full pack unavailable');
  const bytes=new TextEncoder().encode(row.raw);if(bytes.length!==row.bytes||hex(await crypto.subtle.digest('SHA-256',bytes))!==row.sha256)throw Error('Pack checksum mismatch');
  const data=JSON.parse(row.raw),url=descriptors[id];if(!url)throw Error('No pilot evidence for this language');
  const response=await fetch(url);if(!response.ok)throw Error('Evidence unavailable');const pack=await response.json();
  if(pack.format!=='athenaeum-context-evidence'||pack.schema!==1||pack.packId!==id||pack.dictionaryVersion!==data.version)throw Error('Evidence and dictionary versions differ');
  // Optional diagnostic evidence: unavailable or mismatched sidecar never breaks ordinary ranking.
  try{const res=await fetch('./packs/joint-context-evidence-1.0.0.json');if(res.ok){const joint=await res.json(),cfg=joint.languages?.[id];if(joint.format==='athenaeum-joint-evidence'&&joint.schema===1&&joint.version==='1.0.0'&&cfg?.evidenceVersion===pack.version&&Array.isArray(cfg.pairs)&&cfg.grammarLinks)pack.joint=cfg;}}catch{}
  const privateRow=await read(id+':private');let local=[];if(privateRow?.raw&&privateRow.sha256){const b=new TextEncoder().encode(privateRow.raw);if(b.length===privateRow.bytes&&hex(await crypto.subtle.digest('SHA-256',b))===privateRow.sha256)local=JSON.parse(privateRow.raw).entries||[];}
  const v={index:AthenaRanker.indexEntries([...data.entries,...local]),pack,revision:row.sha256+':'+pack.version+':'+(privateRow?.sha256||'no-private')};if(at===epoch)indexes.set(id,v);return v;})();
 inflight.set(id,promise);try{return await promise;}finally{if(inflight.get(id)===promise)inflight.delete(id);}
}
self.onmessage=async e=>{const q=e.data;if(q.kind==='invalidate'){epoch++;indexes.clear();inflight.clear();return;}if(q.kind!=='rank')return;const at=epoch,t=performance.now();try{const v=await load(q.packId,at);if(at!==epoch)return;const result=AthenaRanker.rank(v.index,v.pack,q.source,q.range,{whole:q.whole,adjacent:q.adjacent,adaptation:false,segmentation:true});if(at!==epoch)return;postMessage({id:q.id,result,revision:v.revision,ms:performance.now()-t});}catch(err){postMessage({id:q.id,error:String(err.message||err)});}};
