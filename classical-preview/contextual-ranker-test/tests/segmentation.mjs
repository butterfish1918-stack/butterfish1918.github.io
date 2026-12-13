import assert from 'node:assert/strict';
await import('../context-ranker.js');
const A=globalThis.AthenaRanker;
const words=['南京','南京市','市','市长','长江','江','大桥','长江大桥','银行','行','行长','银','长','今天','开会','开','会','工人','货车','送货','天','天气','冷','了','之','壟','壟上','輟耕','𠮷','车门','车','门'];
const entries=words.map(term=>({id:term,kind:'dictionary',term,meaning:term}));
const idx=A.indexEntries(entries);
const pack={profiles:[{key:'drive',term:'开',id:'开',right:'^车',weight:3}]};
function check(text,term,sourceStart=0){
 const start=text.indexOf(term,sourceStart),r={start,end:start+term.length},s=A.segmentation(idx,text,r,pack);
 assert.equal(s.status,'candidate-paths');assert(s.paths.length>0&&s.paths.length<=6);
 const keys=new Set();
 for(const p of s.paths){assert.equal(p.tokens.map(t=>t.text).join(''),text.slice(s.range.start,s.range.end));let cursor=s.range.start;
 for(const t of p.tokens){assert.equal(t.start,cursor);assert.equal(text.slice(t.start,t.end),t.text);cursor=t.end;if(t.kind==='dictionary')assert(t.ids.length);}
 assert.equal(cursor,s.range.end);const key=p.tokens.map(t=>t.end).join(',');assert(!keys.has(key));keys.add(key);}
 const base=A.rank(idx,pack,text,r),withLattice=A.rank(idx,pack,text,r,{segmentation:true});delete withLattice.segmentation;delete base.segmentation;
 assert.deepEqual(withLattice,base,'lattice changed assertion gate');
 return s;
}
const n=check('南京市长江大桥。','市');assert(n.paths.some(p=>p.selection==='exact'));assert(n.paths.some(p=>p.selection==='overlapping'));
const b=check('银行长今天开会。','行');assert(b.paths.some(p=>p.tokens.some(t=>t.text==='银行')));assert(b.paths.some(p=>p.tokens.some(t=>t.text==='行长')));
const c=check('工人开货车送货，天气冷了。','开');assert(c.paths[0].tokens.some(t=>t.text==='，'&&t.kind==='literal'));
const u=check('𠮷輟耕之壟上。','𠮷');assert.equal(u.paths[0].tokens[0].end,2);
const second=check('天冷了。天气冷了。','了',5);assert.equal(second.range.start,4);
const unknown=check('龘龘。','龘');assert.equal(unknown.paths[0].unknown,2);
const cue=check('开车门。','开');assert(cue.paths.some(p=>p.tokens.some(t=>t.text==='车门')&&p.compatible===0));assert(cue.paths.some(p=>p.tokens.some(t=>t.text==='车')&&p.compatible===1));
assert.equal(A.segmentation(idx,'天'.repeat(161),{start:0,end:1}).status,'unavailable');
assert.equal(A.segmentation(idx,'𠮷',{start:0,end:1}).status,'unavailable');
assert.deepEqual(A.segmentation(idx,'南京市长江大桥。',{start:2,end:3},pack),n);
console.log('SEGMENTATION_PILOT 10 targeted checks passed; synthetic dictionary; no linguistic accuracy claim');
