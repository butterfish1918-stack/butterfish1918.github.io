// Research-only import of explicitly authorised, pre-segmented UTF-8 training text.
// No external corpus is redistributed or silently incorporated.
import fs from 'node:fs';
import {createHash} from 'node:crypto';
import assert from 'node:assert/strict';
import path from 'node:path';
const hash=raw=>createHash('sha256').update(raw).digest('hex');
export const signature=s=>s.tokens.map(t=>t.form).join('').normalize('NFKC').replace(/[\p{P}\p{Z}\s]/gu,'').toLowerCase();
export function mergeTraining(base,additional,reserved){
 const protectedKeys=new Set(reserved.map(signature).filter(Boolean));
 const seen=new Set(base.map(signature).filter(Boolean));
 const accepted=[],stats={supplied:additional.length,accepted:0,overlap:0,duplicate:0,empty:0};
 for(const s of additional){
  const key=signature(s);if(!key){stats.empty++;continue;}
  if(protectedKeys.has(key)){stats.overlap++;continue;}
  if(seen.has(key)){stats.duplicate++;continue;}
  seen.add(key);accepted.push(s);stats.accepted++;
 }
 return {rows:[...base,...accepted],accepted,stats};
}
export function importTraining(manifestPath){
 const manifest=JSON.parse(fs.readFileSync(manifestPath,'utf8'));
 assert.equal(manifest.schema,1);assert.equal(manifest.purpose,'research-only');
 assert(manifest.source&&manifest.version&&manifest.license&&manifest.segmentationStandard);
 assert.equal(manifest.split,'train');assert.equal(manifest.format,'segmented-utf8-lines');
 assert.equal(manifest.authorisedResearchUse,true,'Research-use authorisation must be recorded');
 assert.equal(typeof manifest.file,'string');
 assert(/^[a-f0-9]{64}$/.test(manifest.sha256));
 const raw=fs.readFileSync(path.resolve(path.dirname(manifestPath),manifest.file));
 assert.equal(hash(raw),manifest.sha256,'External corpus checksum mismatch');
 const text=new TextDecoder('utf-8',{fatal:true}).decode(raw);
 const rows=text.split(/\r?\n/).map((line,i)=>({line:line.trim(),i})).filter(x=>x.line).map(({line,i})=>{
  const words=line.split(/\s+/u);
  assert(words.length>=2&&words.every(w=>w.length<=256),'Expected whitespace-separated annotated word forms at line '+(i+1));
  return {id:'external-'+(i+1),tokens:words.map(form=>({form})),multiword:false};
 });
 assert(rows.length>0);
 return {rows,metadata:{source:manifest.source,version:manifest.version,license:manifest.license,segmentationStandard:manifest.segmentationStandard,sha256:manifest.sha256,supplied:rows.length}};
}
