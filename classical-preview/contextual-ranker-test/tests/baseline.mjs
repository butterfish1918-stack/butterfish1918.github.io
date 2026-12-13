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
const rows=fixture.cases.map(c=>({c,r:base(c)}));console.log('FROZEN_BASELINE '+JSON.stringify({revision:fixture.baseline,headwords:new Set(fixture.cases.filter(c=>c.type==='sense'&&c.family.startsWith('lex-')).map(c=>c.family)).size,all:summaryRows(rows),heldout:summarize(rows.filter(x=>x.c.split==='heldout')),cases:rows.map(({c,r})=>({id:c.id,split:c.split,policy:c.policy,top:r.top,claim:r.claim,recall:c.acceptable.some(id=>r.ids.includes(id))}))}));
function summaryRows(r){return summarize(r);}
