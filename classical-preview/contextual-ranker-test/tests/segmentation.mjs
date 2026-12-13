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

import fs from 'node:fs';
const modern=JSON.parse(fs.readFileSync(new URL('../packs/modern-context-evidence-1.0.1.json',import.meta.url),'utf8'));
const classical=JSON.parse(fs.readFileSync(new URL('../packs/classical-context-evidence-1.0.0.json',import.meta.url),'utf8'));
const tokenise=(text,parts,unknown=[])=>{let start=0;return parts.map(part=>{const t={start,end:start+part.length,text:part,kind:unknown.includes(part)?'unknown':'dictionary'};start=t.end;assert.equal(text.slice(t.start,t.end),part);return t;});};
const rel=(pack,text,parts,unknown)=>A.grammarRelations(A.grammarMatches(pack,text,{start:0,end:text.length},true),tokenise(text,parts,unknown));
const find=(rels,id)=>rels.find(g=>g.uses.some(u=>u.id===id));
const le='我买了三本书，天气冷了。';
let g=rel(modern,le,['我','买','了','三','本','书','，','天气','冷','了','。']);
assert.equal(find(g,'use-le-event').status,'aligned');assert.equal(find(g,'use-le-change').status,'aligned');
assert.notEqual(find(g,'use-le-event').uses[0].roles[1].start,find(g,'use-le-change').uses[0].roles[1].start);
g=rel(modern,le,['我','买了','三本书','，','天气','冷','了','。']);assert.equal(find(g,'use-le-event').status,'boundary-conflict');
g=rel(modern,le,['我','买','了','三本书','，','天气','冷','了','。'],['三本书']);assert.equal(find(g,'use-le-event').status,'incomplete');
g=rel(modern,'他走了。',['他','走','了','。']);assert.equal(g.length,1);assert.equal(g[0].status,'ambiguous');assert.equal(g[0].uses.length,2);
g=rel(modern,'请把窗户关上。',['请','把','窗户','关上','。']);assert.equal(find(g,'use-ba-result').status,'aligned');
g=rel(modern,'门被风吹开了。',['门','被','风','吹开','了','。']);assert.equal(find(g,'use-bei-agent').status,'aligned');
g=rel(modern,'他写得很慢。',['他','写','得','很','慢','。']);assert.equal(find(g,'use-de-degree').status,'aligned');
g=rel(classical,'北海之類',['北海','之','類']);assert.equal(find(g,'cl-zhi-link').status,'aligned');assert(!find(g,'use-de-noun'));
g=rel(classical,'陳涉少時嘗與人傭耕輟耕之壟上',['陳涉','少時','嘗','與','人','傭耕','輟耕','之','壟上']);assert.equal(find(g,'cl-actor-inferred').status,'editorial-inference');assert.equal(find(g,'cl-zhi-direction').status,'aligned');
g=rel(classical,'輟耕之壟上',['輟耕','之','壟上']);assert(!find(g,'cl-actor-inferred'));
const repeated=rel(classical,'知之爲知之',['知','之','爲','知','之']);assert.equal(repeated.filter(g=>g.uses.some(u=>u.id==='cl-zhi-object')).length,2);
const realIndex=A.indexEntries([...new Set(['我','买','了','三','本','书','三本书','买了','天气','冷','冷了'])].map(term=>({id:term,kind:'dictionary',term})));
const range={start:2,end:3},without=A.rank(realIndex,modern,le,range),withRelations=A.rank(realIndex,modern,le,range,{segmentation:true});
assert(withRelations.segmentation.paths.some(p=>p.grammarAligned>=1));delete without.segmentation;delete withRelations.segmentation;assert.deepEqual(withRelations,without);
console.log('GRAMMAR_RELATIONS 12 targeted checks passed; existing editorial evidence, not independent linguistic evaluation');

const jointData=JSON.parse(fs.readFileSync(new URL('../packs/joint-context-evidence-1.0.0.json',import.meta.url),'utf8'));
const jPack={...modern,joint:jointData.languages['modern-mandarin-reference']};
const jIndex=A.indexEntries([{id:'cn-15275',term:'开',meaning:'hold'},{id:'cn-15276',term:'开',meaning:'drive'},{id:'cn-3715',term:'开',meaning:'open'},{id:'cn-2240',term:'会',meaning:'meeting'},{id:'m-hui',term:'会',meaning:'ability'},{id:'cn-567',term:'会',meaning:'learned ability'},{id:'car',term:'车',meaning:'car'},{id:'door',term:'车门',meaning:'car door'},{id:'m-le-aspect',term:'了',meaning:'aspect'},{id:'m-le-change',term:'了',meaning:'change'},...['他','买','三','本','书','天气','冷'].map(term=>({id:term,term,meaning:term}))].map(e=>({...e,kind:'dictionary'})));
const joint=(text,term,pack=jPack)=>{const start=text.indexOf(term),range={start,end:start+term.length};const s=A.rank(jIndex,pack,text,range,{segmentation:true}),plain=A.rank(jIndex,pack,text,range);const paths=s.segmentation.paths;delete s.segmentation;delete plain.segmentation;assert.deepEqual(s,plain);return paths.flatMap(p=>p.joint?.hypotheses||[]);};
const meeting=joint('开会。','开');assert(meeting.some(h=>h.links.some(l=>l.id==='m-pair-hold-meeting')));assert(meeting.some(h=>h.assignments.some(a=>a.id==='cn-2240'&&a.score===0)));assert(!meeting.some(h=>h.links.some(l=>l.id==='m-pair-ability-drive')));
const drive=joint('他会开车。','会');assert(drive.some(h=>h.links.some(l=>l.id==='m-pair-ability-drive'||l.id==='m-pair-ability-drive-alt')));assert(!drive.some(h=>h.links.some(l=>l.id==='m-pair-hold-meeting')));
assert(!joint('开车门。','开').some(h=>h.links.length));
assert(!joint('开，会。','开').some(h=>h.links.length));
assert(!joint('会。','会').some(h=>h.assignments.length));
const jLe=joint(le,'了');assert(jLe.some(h=>h.assignments.some(a=>a.id==='m-le-aspect'&&a.start===2)&&h.assignments.some(a=>a.id==='m-le-change'&&a.start===10)));
assert(!joint('他走了。','了').some(h=>h.assignments.some(a=>a.id==='m-le-aspect'||a.id==='m-le-change')));
for(const h of [...meeting,...drive,...jLe])for(const a of h.assignments){assert(a.score>=0);assert(a.score>0||h.links.some(l=>l.left.start===a.start&&l.left.id===a.id||l.right.start===a.start&&l.right.id===a.id));}
assert.deepEqual(joint('他会开车。','会'),drive);
assert(!A.segmentation(jIndex,'开会。',{start:0,end:1},modern).paths.some(p=>p.joint));
console.log('JOINT_HYPOTHESES 10 targeted checks passed; constructed fixture; no assertion change');

 // Frequency priors affect candidate boundaries only, with a strict language gate.
const fIndex=A.indexEntries(['开','会','开会'].map(term=>({id:term,term,kind:'dictionary'})));
const fPack={packId:'modern-mandarin-reference',corpusFrequency:{format:'athenaeum-word-frequency',schema:1,language:'zh-Hans',maxCount:100,weight:.8,counts:{'开':100,'会':100}}};
const fText='开会。',fRange={start:0,end:1};
const fBase=A.segmentation(fIndex,fText,fRange,{packId:fPack.packId});
const fOn=A.segmentation(fIndex,fText,fRange,fPack);
assert.equal(fBase.paths[0].tokens[0].text,'开会');
assert.equal(fOn.paths[0].tokens[0].text,'开');
assert.deepEqual(A.rank(fIndex,fPack,fText,fRange),A.rank(fIndex,{packId:fPack.packId},fText,fRange));
assert.deepEqual(A.segmentation(fIndex,fText,fRange,{...fPack,packId:'classical-chinese-reference'}),fBase);
assert.deepEqual(A.segmentation(fIndex,fText,fRange,{...fPack,corpusFrequency:{...fPack.corpusFrequency,weight:2}}),fBase);
assert.deepEqual(A.segmentation(fIndex,fText,fRange,{...fPack,corpusFrequency:{...fPack.corpusFrequency,weight:0}}).paths,fBase.paths);
console.log('CORPUS_PRIOR 6 synthetic guardrail checks passed');

const oIndex=A.indexEntries(['火','车','站','到'].map(term=>({id:term,term,kind:'dictionary'})));
const oText='到火车站。',oRange={start:1,end:4};
const oPack={packId:'modern-mandarin-reference',corpusFrequency:{...fPack.corpusFrequency,minCorpusCount:3,counts:{'火车站':100,'火车':1,'到':10}}};
const oResult=A.segmentation(oIndex,oText,oRange,oPack);
const oToken=oResult.paths[0].tokens.find(t=>t.text==='火车站');
assert.equal(oToken?.kind,'corpus');assert.deepEqual(oToken.ids,[]);assert.equal(oToken.candidateCount,0);
assert.equal(A.rank(oIndex,oPack,oText,oRange).top,null);
assert(!A.segmentation(oIndex,oText,oRange,{...oPack,packId:'classical-chinese-reference'}).paths.some(p=>p.tokens.some(t=>t.kind==='corpus')));
assert(!oResult.paths.some(p=>p.tokens.some(t=>t.kind==='corpus'&&t.text==='火车')));
assert(!A.segmentation(oIndex,oText,oRange,{...oPack,corpusFrequency:{...oPack.corpusFrequency,minCorpusCount:0}}).paths.some(p=>p.tokens.some(t=>t.kind==='corpus')));
const gCorpus=A.grammarRelations([{use:{id:'example',name:'example'},spans:[{start:1,end:4}],confidence:'Contextual candidate'}],oResult.paths[0].tokens);
assert.equal(gCorpus[0].status,'incomplete');
console.log('CORPUS_ONLY_SPANS guardrails passed; no glosses, sense IDs or grammar assertions');

 // Synthetic equal-cost competing splits: observed adjacency can break the tie.
const bIndex=A.indexEntries(['甲','乙丙','甲乙','丙'].map(term=>({id:term,term,kind:'dictionary'})));
const bText='甲乙丙。',bRange={start:0,end:1};
const bBase={packId:'modern-mandarin-reference',corpusFrequency:{...fPack.corpusFrequency,counts:{'甲':100,'乙丙':100,'甲乙':100,'丙':100}}};
const bPair={format:'athenaeum-adjacent-forms',schema:1,counts:{'甲乙\t丙':100},weight:.4};
const bPack={...bBase,corpusFrequency:{...bBase.corpusFrequency,bigrams:bPair}};
const bPaths=A.segmentation(bIndex,bText,bRange,bPack).paths;
assert.equal(bPaths[0].tokens[0].text,'甲乙');
assert.deepEqual(A.rank(bIndex,bPack,bText,bRange),A.rank(bIndex,bBase,bText,bRange));
assert.deepEqual(A.segmentation(bIndex,bText,bRange,{...bPack,corpusFrequency:{...bPack.corpusFrequency,bigrams:{...bPair,weight:0}}}),A.segmentation(bIndex,bText,bRange,bBase));
const punctText='甲乙，丙。';
const punctPath=A.segmentation(bIndex,punctText,bRange,bPack).paths.find(p=>p.tokens[0].text==='甲乙');
const punctBase=A.segmentation(bIndex,punctText,bRange,bBase).paths.find(p=>p.tokens[0].text==='甲乙');
assert.equal(punctPath.cost,punctBase.cost,'pair evidence crosses punctuation');
const malformed={...bBase,corpusFrequency:{...bBase.corpusFrequency,bigrams:{...bPair,counts:{'甲乙\t丙':101}}}};
assert.equal(A.segmentation(bIndex,bText,bRange,malformed).paths[0].cost,A.segmentation(bIndex,bText,bRange,bBase).paths[0].cost);
assert.deepEqual(A.segmentation(bIndex,bText,bRange,{...bPack,packId:'classical-chinese-reference'}),A.segmentation(bIndex,bText,bRange,{packId:'classical-chinese-reference'}));
console.log('ADJACENT_FORM_PRIOR guardrails passed; no cross-punctuation, language or assertion leakage');

 // Synthetic UPOS ambiguity: contextual tags are hypotheses, not new dictionary senses.
const pModel={format:'athenaeum-upos-model',schema:1,language:'zh-Hans',weight:1,forms:{'研究':{NOUN:5,VERB:5},'历史':{NOUN:20},'罕':{ADJ:1}},transitions:{NOUN:{NOUN:1,VERB:99},VERB:{NOUN:99,VERB:1}},totals:{NOUN:100,VERB:100}};
const pTokens=[{start:0,end:2,text:'研究',kind:'dictionary'},{start:2,end:4,text:'历史',kind:'dictionary'}];
assert.equal(A.corpusTags(pTokens,{...pModel,weight:0}).assignments[0].tag,'NOUN');
assert.equal(A.corpusTags(pTokens,pModel).assignments[0].tag,'VERB');
assert.equal(A.corpusTags(pTokens,pModel).assignments[0].alternatives.length,2);
const pGap=[pTokens[0],{start:2,end:3,text:'，',kind:'literal'},{...pTokens[1],start:3,end:5}];
assert.equal(A.corpusTags(pGap,pModel).assignments[0].tag,'NOUN');
assert.equal(A.corpusTags([{start:0,end:1,text:'罕',kind:'dictionary'},{start:1,end:2,text:'龘',kind:'unknown'}],pModel).assignments.length,0);
assert.equal(A.corpusTags(pTokens,{...pModel,language:'lzh'}),undefined);
const pIndex=A.indexEntries(['研究','历史'].map(term=>({id:term,term,kind:'dictionary'})));
const pText='研究历史。',pRange={start:0,end:2};
const pBase={packId:'modern-mandarin-reference',corpusFrequency:{...fPack.corpusFrequency,counts:{'研究':10,'历史':20}}};
const pPack={...pBase,corpusFrequency:{...pBase.corpusFrequency,upos:pModel}};
assert.equal(A.segmentation(pIndex,pText,pRange,pPack).paths[0].corpusTags.assignments[0].tag,'VERB');
assert.deepEqual(A.rank(pIndex,pPack,pText,pRange),A.rank(pIndex,pBase,pText,pRange));
assert(!A.segmentation(pIndex,pText,pRange,{...pPack,packId:'classical-chinese-reference'}).paths.some(p=>p.corpusTags));
console.log('CORPUS_UPOS guardrails passed; contextual diagnostic, abstention and language isolation');

// v31: sense examples are occurrence-anchored and never activate an assertion.
const exIndex=A.indexEntries([
 {id:'ex-ability',kind:'dictionary',term:'会',meaning:'ability',example:'她会游泳。',collocations:'会游泳、会唱歌',source:'synthetic fixture'},
 {id:'ex-meeting',kind:'dictionary',term:'会',meaning:'meeting',example:'今天开会。',collocations:'开大会',source:'synthetic fixture'},
 {id:'ex-unsourced',kind:'dictionary',term:'会',meaning:'unsupported',example:'他会游泳。'},
 {id:'ex-bare',kind:'dictionary',term:'会',meaning:'bare',collocations:'会',source:'synthetic fixture'}
]);
const exPack={packId:'modern-mandarin-reference'},exText='他会游泳，他会。',exRange={start:1,end:2};
const exResult=A.rank(exIndex,exPack,exText,exRange,{senseExamples:true});
assert.deepEqual(exResult.senseExamples.map(x=>x.id),['ex-ability']);
assert.equal(exResult.senseExamples[0].evidence[0].spans[0].text,'游泳');
assert.equal(exResult.senseExamples[0].evidence[0].spans[0].start,2);
assert.equal(exResult.top,null);
const {senseExamples:exDiagnostic,...exOrdinary}=exResult;
assert.deepEqual(exOrdinary,A.rank(exIndex,exPack,exText,exRange));
assert.deepEqual(A.senseExamples(exIndex,exPack,exText,{start:6,end:7}),[]);
assert.deepEqual(A.senseExamples(exIndex,exPack,'他会，游泳。',{start:1,end:2}),[]);
assert.deepEqual(A.senseExamples(exIndex,{packId:'classical-chinese-reference'},exText,exRange),[]);
assert.deepEqual(A.senseExamples(exIndex,exPack,'他会唱。',{start:1,end:2}),[]);
console.log('SENSE_EXAMPLE guardrails passed; exact occurrence, no unsupported assertion, no Classical leakage');
