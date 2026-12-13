import fs from 'node:fs';
import assert from 'node:assert/strict';
const src=fs.readFileSync('classical-preview/contextual-ranker-test/src/App.jsx','utf8');
const block=src.slice(src.indexOf('const GRAMMAR_USES='),src.indexOf('const LOOKUP_CONTRASTS='));
const {uses,match}=new Function(block+';return {uses:GRAMMAR_USES,match:grammarMatches};')();
assert.equal(uses.length,10);
assert.equal(new Set(uses.map(u=>u.id)).size,10);
for(const u of uses){assert(match(u.example,null,true).some(m=>m.use.id===u.id),u.id+' example');}
const a='我买了三本书，天气冷了。';
assert.deepEqual(match(a,{start:2,end:3}).map(m=>m.use.id),['use-le-event']);
assert.deepEqual(match(a,{start:10,end:11}).map(m=>m.use.id),['use-le-change']);
const c='因为路太滑，所以我们走得很慢。';
const at=c.indexOf('所以');
for(const r of [{start:0,end:2},{start:at,end:at+2}]){const m=match(c,r).find(m=>m.use.id==='use-cause-pair');assert(m);assert.deepEqual(m.spans.map(s=>s.text),['因为','路太滑','所以','我们走得很慢']);assert(m.spans.every(s=>c.slice(s.start,s.end)===s.text));}
for(const str of ['他在了解情况。','这把手坏了。','被子在床上。','她走过桥。','因为天气不好。所以上班。','再见。']){assert.equal(match(str,null,true).length,0,str);}
const markerless=match('这份报告，我已经读过。',null,true).find(m=>m.use.id==='use-topic-object');
assert(markerless);assert.equal(markerless.confidence,'Annotated occurrence');
const amb=match('他走了。',null,true);
assert.deepEqual(amb.map(m=>m.use.id),['use-le-event','use-le-change']);
assert(amb.every(m=>m.confidence.startsWith('Ambiguous')));
console.log('Ten grammar uses, exact spans, repeated le, paired markers, false positives, markerless annotation and ambiguity passed.');
