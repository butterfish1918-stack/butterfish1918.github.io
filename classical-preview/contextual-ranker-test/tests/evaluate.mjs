import fs from 'node:fs';import assert from 'node:assert/strict';import {performance} from 'node:perf_hooks';
const root='classical-preview/contextual-ranker-test/';
const baseline=fs.readFileSync('classical-preview/contextual-grammar-test/src/App.jsx','utf8');
const fixture=JSON.parse(fs.readFileSync(root+'tests/benchmark.json','utf8'));
const raw=fs.readFileSync(process.env.CLASSICAL_DICTIONARY_TSV,'utf8');
const original=JSON.parse(fs.readFileSync('classical-preview/contextual-grammar-test/packs/modern-mandarin-reference-1.0.0.json','utf8'));
const section=(a,b)=>baseline.slice(baseline.indexOf(a),baseline.indexOf(b,baseline.indexOf(a)));
const dict=new Function(section('const cnSenseSuffix=','const packDownload=') .replace('const cnDictionaryEntries','const cnDictionaryEntries') .replace(/CN_ATTRIBUTION/g,'"Chinese Notes"')+';return cnDictionaryEntries;')();
const entries=[...original.entries,...dict(raw,true)];
const old=new Function(section('const lookupNormalize=','const useReferenceEntries=')+section('const GRAMMAR_USES=','const LOOKUP_CONTRASTS=')+section('const lookupContextCue=','const CompareLookup=')+';return {lookupRank,grammarMatches,lookupContextCue};')();
const allIds=new Set(entries.map(e=>e.id));const familySplit=new Map();
for(const c of fixture.cases){assert.equal(c.text.slice(c.range.start,c.range.end),c.range.text);for(const e of c.evidence)assert.equal(c.text.slice(e.start,e.end),e.text);assert(!familySplit.has(c.family)||familySplit.get(c.family)===c.split,c.family);familySplit.set(c.family,c.split);if(c.type==='sense')for(const id of c.acceptable)assert(allIds.has(id),c.id+' missing ID '+id);}
function base(c){const t=performance.now();if(c.type==='grammar'){const m=old.grammarMatches(c.text,c.range,!!c.whole);return {ids:m.map(x=>x.use.id),top:m[0]?.use.id||null,claim:!!m.length&&!m[0].confidence.startsWith('Ambiguous'),evidence:m[0]?.spans||[],ms:performance.now()-t};}
const exact=entries.filter(e=>e.kind==='dictionary').map(e=>({e,m:old.lookupRank(e,c.range.text)})).filter(x=>x.m&&x.m.rank<=2).sort((a,b)=>a.m.rank-b.m.rank);
const cue=old.lookupContextCue('modern-mandarin-reference',c.text,c.range);const top=exact.find(x=>x.e.id===cue?.id)||exact[0];return {ids:exact.map(x=>x.e.id),top:top?.e.id||null,claim:!!top,evidence:[],ms:performance.now()-t};}
function summarize(rows){const out={};for(const {c,r} of rows){const k=c.type;const x=out[k]??={n:0,eligible:0,recall:0,answered:0,wrong:0,abstainCases:0,wrongAssertion:0,evidenceExact:0,evidenceCases:0,ms:[]};x.n++;if(c.acceptable.length){x.eligible++;if(c.policy==='compatible'?c.acceptable.every(id=>r.ids.includes(id)):c.acceptable.some(id=>r.ids.includes(id)))x.recall++;}if(c.policy==='abstain'||c.policy==='ambiguous'){x.abstainCases++;if(r.claim)x.wrongAssertion++;}else if(r.claim){x.answered++;if(c.policy==='compatible'?!c.acceptable.every(id=>r.ids.includes(id)):!c.acceptable.includes(r.top))x.wrong++;}if(c.evidence.length&&r.claim){x.evidenceCases++;if(c.evidence.every(e=>r.evidence.some(s=>s.start===e.start&&s.end===e.end)))x.evidenceExact++;}x.ms.push(r.ms);}
for(const x of Object.values(out)){x.ms.sort((a,b)=>a-b);x.medianMs=+x.ms[Math.floor(x.ms.length/2)].toFixed(2);delete x.ms;}return out;}

await import('../context-ranker.js');
const pack=JSON.parse(fs.readFileSync(root+'packs/modern-context-evidence-1.0.0.json','utf8'));
for(const p of pack.profiles)assert(allIds.has(p.id),'profile id absent '+p.id);
let t=performance.now();const index=globalThis.AthenaRanker.indexEntries(entries);const indexMs=performance.now()-t;
const run=(c,opts={})=>{const t=performance.now();const result=globalThis.AthenaRanker.rank(index,pack,c.text,c.range,{whole:!!c.whole,...opts});const ms=performance.now()-t;
 if(c.type==='grammar'){const m=result.grammar;return {ids:m.map(x=>x.use.id),top:m[0]?.use.id||null,claim:!!m.length&&!m.some(x=>x.confidence.startsWith('Ambiguous')),evidence:c.whole?m.flatMap(x=>x.spans):m[0]?.spans||[],ms,result};}
 if(c.type==='boundary'){return {ids:[...result.candidateIds,...result.boundaries.flatMap(b=>b.ids)],top:result.top?.id||null,claim:!!result.top,evidence:result.top?.evidence||[],ms,result};}
 return {ids:result.candidateIds,top:result.top?.id||null,claim:!!result.top,evidence:result.top?.evidence||[],ms,result};};
const held=fixture.cases.filter(c=>c.split==='heldout');
const b=held.map(c=>({c,r:base(c)})),n=held.map(c=>({c,r:run(c)}));
const matched={};for(let i=0;i<n.length;i++){const {c,r}=n[i],old=b[i].r;if(!r.claim||!old.claim||!['supported','compatible'].includes(c.policy))continue;const v=matched[c.type]??={n:0,baselineWrong:0,newWrong:0};v.n++;const wrong=x=>c.policy==='compatible'?!c.acceptable.every(id=>x.ids.includes(id)):!c.acceptable.includes(x.top);v.baselineWrong+=Number(wrong(old));v.newWrong+=Number(wrong(r));}
const policy={};for(const {c,r} of n){const k=c.type+':'+c.policy,v=policy[k]??={n:0,claims:0,wrong:0};v.n++;if(r.claim){v.claims++;if(['abstain','ambiguous'].includes(c.policy)||!(c.policy==='compatible'?c.acceptable.every(id=>r.ids.includes(id)):c.acceptable.includes(r.top)))v.wrong++;}}
for(const {c,r} of n){assert.deepEqual(r.result.fixedRange,{start:c.range.start,end:c.range.end});for(const span of [...r.evidence,...r.result.boundaries])if(!span.segment)assert.equal(c.text.slice(span.start,span.end),span.text,c.id);}
const critical=n.filter(({c,r})=>c.type==='grammar'&&(['abstain','ambiguous'].includes(c.policy)?r.claim:!c.acceptable.every(id=>r.ids.includes(id)))||c.type==='sense'&&['s-missing','s-unknown','s-amb'].includes(c.id)&&r.claim).map(x=>x.c.id);
assert.equal(critical.length,0,'critical regression '+critical.join(','));
assert(n.find(x=>x.c.id==='b-bank').r.ids.includes('cn-935'));assert(n.find(x=>x.c.id==='b-bank').r.ids.includes('cn-17472'));
assert(!n.find(x=>x.c.id==='b-bank').r.claim);
// Replay is separate from the frozen held-out corpus. Correct two distinct passages with the same cue family.
const term='会',profile=pack.profiles.find(p=>p.id==='cn-567'&&p.term===term).key;
const replay=[{sourceKey:'replay-diary-1',text:'小李会唱歌。',packId:pack.packId,term,kind:'sense',status:'corrected',replacement:'cn-567',profiles:[profile]},{sourceKey:'replay-letter-2',text:'我妹妹会弹琴。',packId:pack.packId,term,kind:'sense',status:'corrected',replacement:'cn-567',profiles:[profile]}];
const later=[{id:'transfer-ability',text:'新同事会游泳。',term:'会',acceptable:['cn-567','m-hui']},{id:'unrelated-meeting',text:'今天的会延期了。',term:'会',acceptable:['cn-2240']},{id:'unrelated-lexical',text:'你得赶紧走。',term:'得',acceptable:['cn-9459','cn-1460']},{id:'unresolved',text:'他会。',term:'会',acceptable:[]}];
const replayResults=later.map(c=>{const start=c.text.indexOf(c.term),r={start,end:start+c.term.length};const off=globalThis.AthenaRanker.rank(index,pack,c.text,r),on=globalThis.AthenaRanker.rank(index,pack,c.text,r,{adaptation:true,feedback:replay}),dup=globalThis.AthenaRanker.rank(index,pack,c.text,r,{adaptation:true,feedback:[replay[0],replay[0]]}),conflict=globalThis.AthenaRanker.rank(index,pack,c.text,r,{adaptation:true,feedback:[...replay,{...replay[0],sourceKey:'third-distinct',replacement:'m-hui'}]});assert.equal(on.status,off.status,'confidence gate changed');assert.equal(dup.senses.some(s=>s.adjustment),false,'repeated tap counted twice');assert.equal(conflict.senses.some(s=>s.adjustment),false,'conflicting corrections counted');return {id:c.id,off:off.senses[0]?.id||null,on:on.senses[0]?.id||null,offClaim:off.top?.id||null,onClaim:on.top?.id||null,adjusted:on.senses.some(s=>s.adjustment),offCorrect:c.acceptable.includes(off.senses[0]?.id),onCorrect:c.acceptable.includes(on.senses[0]?.id)};});
assert(replayResults.some(r=>r.adjusted),'replay did not exercise adjustment');
const replayReport={corrections:replay.map(({text,...f})=>({...f,text})),later:replayResults,offCorrect:replayResults.filter(x=>x.offCorrect).length,onCorrect:replayResults.filter(x=>x.onCorrect).length,enabledInPreview:false};
const adj=globalThis.AthenaRanker.rank(index,pack,'行。',{start:0,end:1},{adjacent:{previous:{text:'明天来可以吗？',documentId:'previous'}}});assert(!adj.top);assert(adj.senses.some(s=>s.evidence.some(e=>e.segment==='previous'&&e.text.includes('可以吗'))));
console.log('PILOT_COMPARISON '+JSON.stringify({baseline:fixture.baseline,heldout:held.length,indexMs:+indexMs.toFixed(2),baselineResults:summarize(b),rankerResults:summarize(n),matched,policy,critical,replay:replayReport,cases:n.map(({c,r})=>({id:c.id,top:r.top,claim:r.claim,expected:c.acceptable,policy:c.policy,first:r.result.senses[0]?.id||null,evidence:r.evidence.map(s=>s.text)}))}));
