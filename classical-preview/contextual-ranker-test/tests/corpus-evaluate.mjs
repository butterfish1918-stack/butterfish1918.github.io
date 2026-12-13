import fs from 'node:fs';
import {learnAssociations,rankContext,evaluateAssociations} from './context-associations.mjs';
import {importTraining,mergeTraining,signature} from './corpus-import.mjs';
import { trainBoundaries,characterBoundaries,decodeBoundaries,buildProductivity,decodeJoint,validateRawStatistics } from './character-boundaries.mjs';
import assert from 'node:assert/strict';
import { performance } from 'node:perf_hooks';
await import('../context-ranker.js');
const A=globalThis.AthenaRanker;
const root=new URL('../',import.meta.url);
const read=p=>fs.readFileSync(new URL(p,root),'utf8');
const parse=raw=>raw.trim().split(/\r?\n\s*\r?\n/).map(block=>{
  const rows=block.split(/\r?\n/),id=rows.find(l=>l.startsWith('# sent_id = '))?.slice(12);
  const tokens=rows.filter(l=>/^\d+\t/.test(l)).map(l=>{const f=l.split('\t');assert.equal(f.length,10);return {form:f[1],pos:f[3]};});
  assert(id&&tokens.length);
  return {id,tokens,multiword:rows.some(l=>/^\d+-\d+\t/.test(l))};
});
const dir=process.env.UD_CORPUS_DIR;
assert(dir&&process.env.CLASSICAL_DICTIONARY_TSV,'Missing corpus or dictionary path');
const split=name=>parse(fs.readFileSync(dir+'/zh_gsdsimp-ud-'+name+'.conllu','utf8'));
const train=split('train'),dev=split('dev'),test=split('test');
const punctuation=/^[\p{P}\p{Z}\s]+$/u, hard=/[。！？!?；;\r\n]/u;
const counts=Object.create(null);
for(const s of train)for(const t of s.tokens)if(t.pos!=='PUNCT'&&!punctuation.test(t.form)){const k=A.norm(t.form);if(k)counts[k]=(counts[k]||0)+1;}
// Learn adjacent forms from the training split alone; punctuation and sentence boundaries reset context.
const pairCounts=Object.create(null);
for(const s of train){let previous=null;for(const t of s.tokens){
  if(t.pos==='PUNCT'||punctuation.test(t.form)||[...t.form].some(c=>punctuation.test(c))){previous=null;continue;}
  const current=A.norm(t.form);if(!current){previous=null;continue;}
  if(previous){const k=previous+'\t'+current;pairCounts[k]=(pairCounts[k]||0)+1;}
  previous=current;
}}
for(const k of Object.keys(pairCounts))if(pairCounts[k]<2)delete pairCounts[k];
// UPOS model: training-only word/tag observations and adjacent tag counts.
const tags=new Set(['ADJ','ADP','ADV','AUX','CCONJ','DET','INTJ','NOUN','NUM','PART','PRON','PROPN','SCONJ','SYM','VERB','X']);
const forms=Object.create(null),transitions=Object.create(null),totals=Object.create(null);
const bump=(table,a,b)=>{const row=table[a]??=Object.create(null);row[b]=(row[b]||0)+1;};
for(const s of train){let previous=null;for(const t of s.tokens){
 if(!tags.has(t.pos)||[...t.form].some(c=>punctuation.test(c))){previous=null;continue;}
 const k=A.norm(t.form);if(!k){previous=null;continue;}
 bump(forms,k,t.pos);
 if(previous){bump(transitions,previous,t.pos);totals[previous]=(totals[previous]||0)+1;}
 previous=t.pos;
}}
const uposModel={format:'athenaeum-upos-model',schema:1,language:'zh-Hans',forms,transitions,totals};
const maxCount=Math.max(...Object.values(counts));
assert(maxCount>0);
const frequency={format:'athenaeum-word-frequency',schema:1,language:'zh-Hans',source:'UD Chinese GSDSimp r2.18 train only',maxCount,counts};
const app=read('../contextual-grammar-test/src/App.jsx');
const a=app.indexOf('const cnSenseSuffix='),b=app.indexOf('const packDownload=',a);
assert(a>=0&&b>a);
const dict=new Function(app.slice(a,b).replace(/CN_ATTRIBUTION/g,'"Chinese Notes"')+';return cnDictionaryEntries;')();
const pack=JSON.parse(read('packs/modern-context-evidence-1.0.1.json'));
assert.equal(pack.packId,'modern-mandarin-reference');
const base=JSON.parse(read('../contextual-grammar-test/packs/modern-mandarin-reference-1.0.0.json'));
const index=A.indexEntries([...base.entries,...dict(fs.readFileSync(process.env.CLASSICAL_DICTIONARY_TSV,'utf8'),true)]);
const cases=rows=>{
  const out=[],skips={multiword:0,crossing:0,empty:0,long:0,internalPunctuation:0};
  for(const s of rows){
    if(s.multiword){skips.multiword++;continue;}
    let text='',gold=[];
    for(const t of s.tokens){const start=text.length;text+=t.form;gold.push({...t,start,end:text.length});}
    if(gold.some(t=>!punctuation.test(t.form)&&[...t.form].some(c=>punctuation.test(c)))){skips.internalPunctuation++;continue;}
    if(gold.some(t=>[...t.form].some(h=>hard.test(h))&&[...t.form].length!==1)){skips.crossing++;continue;}
    let start=0;
    const add=end=>{
      const g=gold.filter(t=>t.start>=start&&t.end<=end&&!punctuation.test(t.form));
      const value=text.slice(start,end);
      if(!g.length){skips.empty++;start=end;return;}
      if([...value].length>160){skips.long++;start=end;return;}
      out.push({id:s.id,text:value,gold:g.map(t=>({...t,start:t.start-start,end:t.end-start})),range:{start:0,end:[...value][0].length}});
      start=end;
    };
    let at=0;for(const c of text){at+=c.length;if(hard.test(c))add(at);}if(start<text.length)add(text.length);
  }
  return {out,skips,sentences:rows.length};
};
const sets={dev:cases(dev),test:cases(test)};
const key=t=>t.start+':'+t.end;
function evaluate(set,weight,minCorpusCount=0,pairWeight=0){
  const cfg=weight?{...pack,corpusFrequency:{...frequency,weight,minCorpusCount,...(pairWeight?{bigrams:{format:'athenaeum-adjacent-forms',schema:1,counts:pairCounts,weight:pairWeight}}:{})}}:pack;
  let correct=0,predicted=0,gold=0,exact=0,oov=0,oovCorrect=0,oracle=0,unknown=0,corpusPredicted=0,corpusCorrect=0,seenOov=0,seenOovCorrect=0;
  const started=performance.now();
  for(const c of set.out){
    const wanted=new Set(c.gold.map(key));
    const result=A.segmentation(index,c.text,c.range,cfg);
    assert.equal(result.status,'candidate-paths',c.id);
    const spans=p=>p.tokens.filter(t=>t.kind!=='literal').map(key);
    const p=result.paths[0],got=new Set(spans(p));
    assert.equal(p.tokens.map(t=>t.text).join(''),c.text);
    const match=[...got].filter(k=>wanted.has(k)).length;
    predicted+=got.size;gold+=wanted.size;correct+=match;unknown+=p.unknown;
    for(const t of p.tokens)if(t.kind==='corpus'){corpusPredicted++;corpusCorrect+=Number(wanted.has(key(t)));assert.equal(t.ids.length,0);assert(!index.terms.has(A.norm(t.text)));}
    exact+=Number(match===wanted.size&&got.size===wanted.size);
    oracle+=Number(result.paths.some(p=>{const g=spans(p);return g.length===wanted.size&&g.every(k=>wanted.has(k));}));
    for(const t of c.gold)if(!index.terms.has(A.norm(t.form))){oov++;oovCorrect+=Number(got.has(key(t)));if((counts[A.norm(t.form)]||0)>=2){seenOov++;seenOovCorrect+=Number(got.has(key(t)));}}
    // The lexical assertion gate and grammar results must not depend on frequency.
    const original=A.rank(index,pack,c.text,c.range),experiment=A.rank(index,cfg,c.text,c.range);
    assert.deepEqual(experiment,original,c.id+' assertion changed');
  }
  assert(gold>0&&predicted>0);
  return {weight,minCorpusCount,pairWeight,corpusPredicted,corpusCorrect,seenOov,seenOovCorrect,segments:set.out.length,sentences:set.sentences,skips:set.skips,correct,predicted,gold,precision:correct/predicted,recall:correct/gold,f1:2*correct/(predicted+gold),exact,oracle,oov,oovCorrect,unknown,ms:Math.round(performance.now()-started)};
}
// Fixed candidate grid; the test set never participates in selection.
const devResults=[0,.25,.5,.8].map(w=>evaluate(sets.dev,w));
const best=[...devResults].sort((a,b)=>b.f1-a.f1||a.weight-b.weight)[0];
const heldoutBaseline=evaluate(sets.test,0);
const heldoutSelected=best.weight===0?heldoutBaseline:evaluate(sets.test,best.weight);
const report={source:frequency.source,trainingSentences:train.length,vocabulary:Object.keys(counts).length,maxCount,dev:devResults,selectedWeight:best.weight,test:{baseline:heldoutBaseline,selected:heldoutSelected},scope:'UD word boundaries on reconstructed token-form strings; punctuation excluded; long or incompatible segments reported; no lexical sense or grammar accuracy claim'};
// v23: use development data only. Previously inspected test results are not a new blind holdout.
const coverageDev=[2,3,5,10].map(n=>evaluate(sets.dev,.8,n));
report.coverageExperiment={scope:'development only; fresh independent held-out corpus required before activation',baseline:devResults.find(r=>r.weight===.8),candidates:coverageDev};
// v24 is exploratory development evaluation; freeze v23's chosen threshold.
const pairDev=[.1,.2,.4].map(w=>evaluate(sets.dev,.8,2,w));
report.adjacentExperiment={scope:'development only; no fresh held-out claims',pairVocabulary:Object.keys(pairCounts).length,baseline:coverageDev[0],candidates:pairDev};
// Evaluate word-class inference separately on fixed gold and predicted boundaries.
const posCfg={...pack,corpusFrequency:{...frequency,weight:.8,minCorpusCount:2,bigrams:{format:'athenaeum-adjacent-forms',schema:1,counts:pairCounts,weight:.4}}};
const predictedCases=sets.dev.out.map(c=>({c,tokens:A.segmentation(index,c.text,c.range,posCfg).paths[0].tokens}));
function evaluateTags(weight,goldBoundaries){
 const model={...uposModel,weight};
 let gold=0,covered=0,correct=0,ambiguous=0,ambiguousCorrect=0,emitted=0;
 for(const {c,tokens} of predictedCases){
  const spans=goldBoundaries?c.gold.map(t=>({...t,text:t.form,kind:index.terms.has(A.norm(t.form))?'dictionary':'corpus'})):tokens;
  const result=A.corpusTags(spans,model),bySpan=new Map(result.assignments.map(t=>[key(t),t]));
  emitted+=result.assignments.length;
  for(const g of c.gold){if(!tags.has(g.pos))continue;gold++;const t=bySpan.get(key(g));if(!t)continue;
   covered++;correct+=Number(t.tag===g.pos);
   if(t.alternatives.length>1){ambiguous++;ambiguousCorrect+=Number(t.tag===g.pos);}
  }
 }
 assert(gold>0&&covered>0);
 return {weight,goldBoundaries,gold,covered,correct,emitted,coverage:covered/gold,accuracy:correct/covered,jointRecall:correct/gold,ambiguous,ambiguousCorrect,ambiguousAccuracy:ambiguous?ambiguousCorrect/ambiguous:null};
}
const posWeights=[0,.25,.5,1];
report.uposExperiment={scope:'development only; word classes, not dependency or lexical sense accuracy',formVocabulary:Object.keys(forms).length,goldBoundaries:posWeights.map(w=>evaluateTags(w,true)),predictedBoundaries:posWeights.map(w=>evaluateTags(w,false))};
// Train only on the designated training split. Do not tune on the previously viewed test set.
const tiny=[{tokens:[{form:'研究'},{form:'历史'}]}];
const fixtureModel=trainBoundaries(tiny,{'研究':3,'历史':3},new Map(),{epochs:4});
assert.deepEqual(characterBoundaries('研究历史。',fixtureModel,{'研究':3,'历史':3},new Map()).map(t=>t.text),['研究','历史']);
const unicode=characterBoundaries('𠮷，龘。',fixtureModel,{},new Map());
assert.deepEqual(unicode.map(t=>[t.start,t.end]),[[0,2],[3,4]]);
assert(unicode.every(t=>t.ids.length===0));
const evaluateBoundaries=(model,set,decoder=null,trainingCounts=counts)=>{
 let correct=0,predicted=0,gold=0,exact=0,oov=0,oovCorrect=0;
 const breakdown=Object.create(null);
 const started=performance.now();
 for(const c of set.out){
  const spans=decoder?decodeBoundaries(c.text,model,trainingCounts,index.terms,decoder):characterBoundaries(c.text,model,trainingCounts,index.terms),wanted=new Set(c.gold.map(key)),got=new Set(spans.map(key));
  assert.equal(got.size,spans.length);
  assert(spans.every(t=>t.text===c.text.slice(t.start,t.end)&&!t.ids.length));
  const match=[...got].filter(k=>wanted.has(k)).length;
  correct+=match;predicted+=got.size;gold+=wanted.size;
  exact+=Number(match===wanted.size&&got.size===wanted.size);
  for(const t of c.gold){
  const known=index.terms.has(A.norm(t.form)),seen=!!counts[A.norm(t.form)],length=[...t.form].length;
  const group=(known?'dictionary':seen?'corpus-only':'unseen')+':'+(length>=4?'4+':length);
  const row=breakdown[group]??={gold:0,correct:0};row.gold++;row.correct+=Number(got.has(key(t)));
  if(!known){oov++;oovCorrect+=Number(got.has(key(t)));}
 }
 }
 assert(gold>0&&predicted>0);
 return {decoder,breakdown,epochs:model.epochs,trainingGaps:model.trainingGaps,features:Object.keys(model.weights).length,correct,predicted,gold,precision:correct/predicted,recall:correct/gold,f1:2*correct/(predicted+gold),exact,oov,oovCorrect,ms:Math.round(performance.now()-started)};
};
const characterResults=[];
for(const epochs of [4,8,12]){
 const model=trainBoundaries(train,counts,index.terms,{epochs});
 characterResults.push(evaluateBoundaries(model,sets.dev));
}
report.characterExperiment={scope:'development only; separate research model, no reader integration',baseline:pairDev[2],candidates:characterResults};
// Freeze v26 at eight epochs; tune only on development data.
const decoderModel=trainBoundaries(train,counts,index.terms,{epochs:8});
const baselineDecoder={bias:0,lexicalWeight:0,maxSpan:24};
const tinyDecoded=decodeBoundaries('研究历史。',fixtureModel,{'研究':3,'历史':3},new Map(),baselineDecoder);
assert.deepEqual(tinyDecoded,characterBoundaries('研究历史。',fixtureModel,{'研究':3,'历史':3},new Map()));
assert.deepEqual(decodeBoundaries('𠮷，龘。',fixtureModel,{},new Map(),baselineDecoder).map(t=>[t.start,t.end]),[[0,2],[3,4]]);
assert.throws(()=>decodeBoundaries('研究',fixtureModel,{},new Map(),{bias:NaN}));
const decoderCandidates=[];
for(const bias of [0,-.25,-.5,-1,-2])for(const lexicalWeight of [0,.5,1,2]){
 const cfg={bias,lexicalWeight,maxSpan:24};
 decoderCandidates.push(evaluateBoundaries(decoderModel,sets.dev,cfg));
}
const decoderBest=[...decoderCandidates].sort((a,b)=>b.f1-a.f1||Math.abs(a.decoder.bias)-Math.abs(b.decoder.bias)||a.decoder.lexicalWeight-b.decoder.lexicalWeight)[0];
report.structuredExperiment={scope:'development only; no deployment or new held-out claim',baseline:characterResults[1],selected:decoderBest,candidates:decoderCandidates};
// v28: learn positional productivity from the fixed dictionary and train-only types.
const roleFixture=buildProductivity({'研究':3,'研究所':1,'历史':2},new Map([['研究',[]],['研究所',[]],['研',[]]]));
assert.deepEqual(roleFixture.dictionary['研'],{single:1,initial:2,medial:0,final:0,total:3});
assert.equal(roleFixture.corpus['研'].initial,1);
assert.equal(roleFixture.corpus['所'],undefined);
const productivityCandidates=[];
for(const epochs of [4,8]){
 const model=trainBoundaries(train,counts,index.terms,{epochs,productivity:true});
 assert(model.productivity&&Object.keys(model.productivity.dictionary).length>0);
 for(const decoder of [null,decoderBest.decoder,{bias:-1,lexicalWeight:1,maxSpan:24}]){
  productivityCandidates.push(evaluateBoundaries(model,sets.dev,decoder));
 }
}
const productivityBest=[...productivityCandidates].sort((a,b)=>b.f1-a.f1||a.epochs-b.epochs)[0];
report.productivityExperiment={scope:'development only; fixed dictionary and train-only lexical types; not a claim of morphological parsing',baseline:decoderBest,selected:productivityBest,candidates:productivityCandidates};
// v29: freeze the selected v28 configuration before cross-source evaluation.
const frozenCfg={epochs:8,productivity:true},frozenDecoder={bias:-2,lexicalWeight:2,maxSpan:24};
const frozenModel=trainBoundaries(train,counts,index.terms,frozenCfg);
const fixture=(...words)=>({tokens:words.map(form=>({form}))});
const mergedFixture=mergeTraining([fixture('研究','历史')],[fixture('研究历史'),fixture('中国','历史'),fixture('中国历史'),fixture('学习','中文')],[fixture('学习中文')]);
assert.deepEqual(mergedFixture.stats,{supplied:4,accepted:1,overlap:1,duplicate:2,empty:0});
assert.equal(signature(fixture('研究','，','历史')),'研究历史');
const cflFile=process.env.UD_CFL_FILE;
if(cflFile){
 const reserved=parse(fs.readFileSync(cflFile,'utf8'));
 const primaryKeys=new Set([...train,...dev,...test].map(signature));
 const independent=reserved.filter(s=>!primaryKeys.has(signature(s)));
 report.crossSourceExperiment={scope:'frozen v28; learner essays, including potentially nonstandard forms; not a native Mandarin release test',source:'UD Chinese CFL r2.18 test',sourceSentences:reserved.length,excludedExactOverlap:reserved.length-independent.length,result:evaluateBoundaries(frozenModel,cases(independent),frozenDecoder)};
}
const extraManifest=process.env.ATHENAEUM_EXTRA_TRAINING_MANIFEST;
if(extraManifest){
 const imported=importTraining(extraManifest);
 const reserved=[...dev,...test,...(cflFile?parse(fs.readFileSync(cflFile,'utf8')):[])];
 const merged=mergeTraining(train,imported.rows,reserved);
 assert(merged.stats.accepted>0,'No eligible supplemental sentences');
 const augmentedCounts=Object.assign(Object.create(null),counts);
 for(const s of merged.accepted)for(const t of s.tokens){if(!punctuation.test(t.form)){const k=A.norm(t.form);if(k)augmentedCounts[k]=(augmentedCounts[k]||0)+1;}}
 const augmented=trainBoundaries(merged.rows,augmentedCounts,index.terms,frozenCfg);
 report.expansionExperiment={scope:'research only; development split, differing segmentation conventions may reduce comparability; exact normalised overlap screen is not near-duplicate clearance',metadata:imported.metadata,screen:merged.stats,trainingSentences:merged.rows.length,baseline:evaluateBoundaries(frozenModel,sets.dev,frozenDecoder),expanded:evaluateBoundaries(augmented,sets.dev,frozenDecoder,augmentedCounts)};
}else report.expansionExperiment={status:'not-run',reason:'No authorised supplemental training manifest supplied'};
// v30: compare fixed segmentation + UPOS tagging against joint inference.
// Use only the primary development split; CFL remains a frozen v28 stress test.
const jointFixture={format:'athenaeum-upos-model',schema:1,language:'zh-Hans',forms:{'研究':{VERB:5},'历史':{NOUN:5}},transitions:{VERB:{NOUN:5}},totals:{VERB:5}};
const jointTiny=decodeJoint('研究历史。',fixtureModel,{'研究':3,'历史':3},new Map(),jointFixture,{bias:0,lexicalWeight:0,maxSpan:24,tagWeight:0});
assert.deepEqual(jointTiny.map(t=>t.text),['研究','历史']);
assert.deepEqual(jointTiny.map(t=>t.tag),['VERB','NOUN']);
const jointUnicode=decodeJoint('𠮷，龘。',fixtureModel,{},new Map(),jointFixture);
assert.deepEqual(jointUnicode.map(t=>[t.start,t.end,t.tag]),[[0,2,null],[3,4,null]]);
assert(jointUnicode.every(t=>!t.ids.length));
assert.throws(()=>decodeJoint('研究',fixtureModel,{},new Map(),{...jointFixture,language:'lzh'}));
function evaluateJoint(weight){
 let predicted=0,gold=0,correct=0,tagged=0,tagCovered=0,tagCorrect=0,exact=0;
 const started=performance.now();
 for(const c of sets.dev.out){
  const spans=weight===null?decodeBoundaries(c.text,frozenModel,counts,index.terms,frozenDecoder):decodeJoint(c.text,frozenModel,counts,index.terms,uposModel,{...frozenDecoder,tagWeight:weight});
  const bySpan=new Map(c.gold.map(t=>[key(t),t]));
  const diagnostic=weight===null?A.corpusTags(spans.map(t=>({...t,kind:index.terms.has(A.norm(t.text))?'dictionary':'corpus'})),{...uposModel,weight:.5}).assignments:spans.filter(t=>t.tag);
  predicted+=spans.length;gold+=c.gold.length;
  const matched=spans.filter(t=>bySpan.has(key(t))).length;correct+=matched;
  exact+=Number(matched===spans.length&&matched===c.gold.length);
  for(const t of diagnostic){
   tagged++;const g=bySpan.get(key(t));if(!g)continue;
   tagCovered++;tagCorrect+=Number(t.tag===g.pos);
  }
  assert(spans.every(t=>t.text===c.text.slice(t.start,t.end)&&!t.ids.length));
 }
 return {weight,predicted,gold,correct,exact,segmentationPrecision:correct/predicted,segmentationRecall:correct/gold,segmentationF1:2*correct/(predicted+gold),tagged,tagCovered,tagCorrect,tagAccuracyOnMatched:tagCovered?tagCorrect/tagCovered:null,jointPrecision:tagged?tagCorrect/tagged:0,jointRecall:tagCorrect/gold,jointF1:2*tagCorrect/(tagged+gold),ms:Math.round(performance.now()-started)};
}
const jointBaseline=evaluateJoint(null);
const jointCandidates=[0,.25,.5,1,2].map(evaluateJoint);
assert.equal(jointCandidates[0].correct,jointBaseline.correct,'zero weight changed correct spans');
assert.equal(jointCandidates[0].predicted,jointBaseline.predicted,'zero weight changed span count');
report.jointSegmentationExperiment={scope:'development only; observed UPOS categories, not sense or dependency accuracy',baseline:jointBaseline,candidates:jointCandidates};
// v33: compare raw-corpus features at frozen settings; do not tune on reserved test data.
const rawPath=process.env.ATHENAEUM_RAW_STATISTICS;
if(rawPath){
 const raw=JSON.parse(fs.readFileSync(rawPath,'utf8'));
 const checked=validateRawStatistics(raw);
 assert.equal(checked.source,raw.source.sha256);
 assert.throws(()=>validateRawStatistics({...raw,language:'lzh'}));
 assert.throws(()=>validateRawStatistics({...raw,features:{...raw.features,2:{'字':3}}}));
 const rawModel=trainBoundaries(train,counts,index.terms,{...frozenCfg,rawStatistics:raw});
 assert.equal(rawModel.trainingGaps,frozenModel.trainingGaps);
 assert(Object.keys(rawModel.weights).some(k=>k.startsWith('raw:')));
 const base=evaluateBoundaries(frozenModel,sets.dev,frozenDecoder);
 const augmented=evaluateBoundaries(rawModel,sets.dev,frozenDecoder);
 report.rawCorpusExperiment={scope:'development only; unlabeled character evidence, not additional annotated examples; exact overlap exclusions only',source:raw.source,sourceStats:raw.stats,baseline:base,augmented,deltaF1:augmented.f1-base.f1};
}else report.rawCorpusExperiment={status:'not-run',reason:'No bulk statistics report supplied'};
// v36: teacher-generated boundary labels are an optional research input, never gold.
// Keep original word counts and decoder configuration fixed for a matched comparison.
const teacherPath=process.env.ATHENAEUM_TEACHER_LABELS;
if(teacherPath){
 const teacherReport=JSON.parse(fs.readFileSync(process.env.ATHENAEUM_TEACHER_REPORT,'utf8'));
 assert.equal(teacherReport.format,'athenaeum-teacher-annotation-research');
 assert.equal(teacherReport.schema,1);
 assert.equal(teacherReport.teachers.model,'zh_core_web_sm 3.8.0');
 assert.equal(teacherReport.teachers.jieba,'0.42.1');
 assert.equal(teacherReport.source.license,'CC BY 2.0 FR');
 const rawRows=fs.readFileSync(teacherPath,'utf8').trim().split(/\r?\n/).map(JSON.parse);
 assert.equal(rawRows.length,teacherReport.stats.accepted);
 assert(rawRows.length>0&&rawRows.length<=100000);
 const ids=new Set();
 const extra=rawRows.map(row=>{
  assert.equal(row.source,'tatoeba');
  assert.equal(row.boundaryEvidence,'exact-span agreement: spacy+ jieba');
  assert.equal(row.offsetUnit,'Unicode code point');
  assert(/^\d+$/.test(row.sourceId)&&!ids.has(row.sourceId));ids.add(row.sourceId);
  assert(Array.isArray(row.tokens)&&row.tokens.length>0);
  let at=0;
  const tokens=row.tokens.map(t=>{
   assert(typeof t.form==='string'&&t.form.length>0);
   assert.equal(t.start,at);at+=[...t.form].length;assert.equal(t.end,at);
   return {form:t.form,pos:tags.has(t.upos)?t.upos:null};
  });
  return {id:'teacher-'+row.sourceId,tokens,multiword:false};
 });
 const reserved=[...dev,...test,...(cflFile?parse(fs.readFileSync(cflFile,'utf8')):[])];
 for(const name of ['benchmark.json','cue-guardrails.json']){
  for(const c of JSON.parse(read('tests/'+name)).cases)reserved.push({tokens:[{form:c.text}]});
 }
 const merged=mergeTraining(train,extra,reserved);
 assert(merged.stats.accepted>0,'No eligible teacher labels');
 // Deterministic sample by content hash, not input ordering; no label-quality claim.
 const {createHash}=await import('node:crypto');
 const digest=s=>createHash('sha256').update(signature(s)).digest('hex');
 const ordered=merged.accepted.map(s=>({s,key:digest(s)})).sort((a,b)=>a.key.localeCompare(b.key)).map(x=>x.s);
 // v37: reconstruct original modulus-8 subset before scaling to larger nested samples.
 const originalPilot=ordered.filter(s=>BigInt('0x'+digest(s).slice(0,16))%8n===0n);
 const expanded=ordered.filter(s=>BigInt('0x'+digest(s).slice(0,16))%8n!==0n);
 const nested=[...originalPilot,...expanded];
 const baseline=evaluateBoundaries(frozenModel,sets.dev,frozenDecoder);
 const candidates=[];
 for(const cap of [1000,4000,8000,16000]){
  if(cap>nested.length&&cap!==1000&&cap!==4000)continue;
  // Retain the original v36 ordering for its 1k/4k comparisons.
  const pseudo=nested.slice(0,cap);
  // Gold repeated twice to reduce the influence of noisy pseudo-labels.
  // Fixed decoder and count tables isolate supervision from lexical frequency expansion.
  const student=trainBoundaries([...train,...train,...pseudo],counts,index.terms,frozenCfg);
  candidates.push({cap,pseudoSentences:pseudo.length,goldSentences:train.length,goldRepetitions:2,result:evaluateBoundaries(student,sets.dev,frozenDecoder)});
 }
 // v39: learn UPOS observations separately from segmentation. Teacher tags are single-source hypotheses.
 const fixedStudent=trainBoundaries([...train,...train,...nested.slice(0,16000)],counts,index.terms,frozenCfg);
 const fixedCases=sets.dev.out.map(c=>({c,spans:decodeBoundaries(c.text,fixedStudent,counts,index.terms,frozenDecoder)}));
 function learnTags(pseudo,goldWeight){
  const f=Object.create(null),tr=Object.create(null),tot=Object.create(null);
  function add(rows,w){
   for(const s of rows){let previous=null;for(const t of s.tokens){
    if(!tags.has(t.pos)||[...t.form].some(c=>punctuation.test(c))){previous=null;continue;}
    const k=A.norm(t.form);if(!k){previous=null;continue;}
    const row=f[k]??=Object.create(null);row[t.pos]=(row[t.pos]||0)+w;
    if(previous){const r=tr[previous]??=Object.create(null);r[t.pos]=(r[t.pos]||0)+w;tot[previous]=(tot[previous]||0)+w;}
    previous=t.pos;
   }}
  }
  add(train,goldWeight);add(pseudo,1);
  return {...uposModel,forms:f,transitions:tr,totals:tot,weight:.5};
 }
 function assessTags(model,goldBoundaries){
  let gold=0,emitted=0,aligned=0,correct=0,ambiguous=0,ambiguousCorrect=0;
  for(const {c,spans} of fixedCases){
   const valid=c.gold.filter(t=>tags.has(t.pos)),wanted=new Map(valid.map(t=>[key(t),t]));gold+=valid.length;
   const input=(goldBoundaries?c.gold.map(t=>({...t,text:t.form})):spans).map(t=>({...t,kind:'corpus'}));
   const assignments=A.corpusTags(input,model).assignments;emitted+=assignments.length;
   for(const t of assignments){const g=wanted.get(key(t));if(!g)continue;aligned++;correct+=Number(t.tag===g.pos);if(t.alternatives.length>1){ambiguous++;ambiguousCorrect+=Number(t.tag===g.pos);}}
  }
  return {goldBoundaries,gold,emitted,aligned,correct,coverage:aligned/gold,accuracyOnAligned:aligned?correct/aligned:null,jointRecall:correct/gold,jointF1:2*correct/(gold+emitted),ambiguous,ambiguousCorrect};
 }
 const grammatical=[];
 for(const n of [0,4000,16000]){
  if(n>nested.length)continue;
  for(const weight of n?[4,8]:[1]){
   const model=learnTags(nested.slice(0,n),weight);
   grammatical.push({pseudoSentences:n,goldWeight:weight,vocabulary:Object.keys(model.forms).length,goldBoundaries:assessTags(model,true),predictedBoundaries:assessTags(model,false)});
  }
 }
 report.bulkGrammarExperiment={scope:'development only; UPOS categories from one teacher, not verified dependencies or lexical senses; fixed segmentation across candidates',fixedSegmentation:evaluateBoundaries(fixedStudent,sets.dev,frozenDecoder),candidates:grammatical};
 // v40: fixed gold-boundary cloze diagnostic, separate from sense selection.
 const associationFixture=learnAssociations(Array.from({length:8},()=>({tokens:[{form:'研究'},{form:'历史'}]})).concat(Array.from({length:8},()=>({tokens:[{form:'购买'},{form:'食品'}]}))));
 assert.equal(rankContext(associationFixture,[{form:'研究'},{form:'遮蔽'}],1,['食品','历史'])[0].word,'历史');
 assert.deepEqual(rankContext(associationFixture,[{form:'研究'},{form:'。'},{form:'遮蔽'}],2,['食品','历史']).map(t=>t.score),[0,0]);
 const associationBase=learnAssociations(train);
 const associationConversation=learnAssociations([...train,...nested]);
 const clozeRows=dev.filter(s=>!s.multiword);
 report.contextAssociationExperiment={scope:'development-only artificial word recovery; gold boundaries and gold POS restrict candidates; not word-sense disambiguation',baseline:{vocabulary:associationBase.forms.size,...evaluateAssociations(associationBase,clozeRows)},conversation:{vocabulary:associationConversation.forms.size,...evaluateAssociations(associationConversation,clozeRows),matchedBaselinePool:evaluateAssociations(associationConversation,clozeRows,{candidateModel:associationBase})}};
 const matchedControl=trainBoundaries([...train,...train],counts,index.terms,frozenCfg);
 // v38: independently validate news provenance and deduplicate against all conversational rows.
 const newsPath=process.env.ATHENAEUM_NEWS_LABELS;
 if(newsPath){
  const nr=JSON.parse(fs.readFileSync(process.env.ATHENAEUM_NEWS_REPORT,'utf8'));
  assert.equal(nr.format,'athenaeum-teacher-annotation-research');
  assert.equal(nr.schema,1);assert.equal(nr.sourceKind,'wikinews');
  assert.equal(nr.source.originalSha256,'70ce7a0b130f78fa81ce996c7189b6a3a923d4c7977a2cee24e565239468ba59');
  assert.equal(nr.teachers.model,teacherReport.teachers.model);assert.equal(nr.teachers.jieba,teacherReport.teachers.jieba);
  const rawNews=fs.readFileSync(newsPath,'utf8').trim().split(/\r?\n/).map(JSON.parse);
  assert.equal(rawNews.length,nr.stats.accepted);assert(rawNews.length>0&&rawNews.length<=100000);
  const newsIds=new Set();
  const news=rawNews.map(row=>{
   assert.equal(row.source,'wikinews');assert.equal(row.boundaryEvidence,'exact-span agreement: spacy+ jieba');
   assert.equal(row.offsetUnit,'Unicode code point');
   assert(/^\d+$/.test(row.sourceId)&&!newsIds.has(row.sourceId));newsIds.add(row.sourceId);
   assert(/^\d+$/.test(row.articleId)&&/^\d+$/.test(row.revision));
   assert.equal(row.sourceUrl,'https://zh.wikinews.org/wiki/Special:PermanentLink/'+row.revision);
   assert(Array.isArray(row.tokens)&&row.tokens.length>0);
   let at=0;
   const tokens=row.tokens.map(t=>{
    assert(typeof t.form==='string'&&t.form.length>0);assert.equal(t.start,at);at+=[...t.form].length;assert.equal(t.end,at);
    return {form:t.form,pos:tags.has(t.upos)?t.upos:null};
   });
   return {id:'news-'+row.sourceId,article:row.articleId,tokens,multiword:false};
  });
  const cleanNews=mergeTraining([...train,...merged.accepted],news,reserved);
  const newsOrdered=cleanNews.accepted.map(s=>({s,key:digest(s)})).sort((a,b)=>a.key.localeCompare(b.key)).map(x=>x.s);
  // Cap each article's influence; avoid one long story supplying most supervision.
  const articleCounts=new Map();
  const diverse=newsOrdered.filter(s=>{const n=articleCounts.get(s.article)||0;if(n>=8)return false;articleCounts.set(s.article,n+1);return true;});
  const associationMixed=learnAssociations([...train,...nested,...diverse]);
  report.contextAssociationExperiment.mixed={vocabulary:associationMixed.forms.size,...evaluateAssociations(associationMixed,clozeRows),matchedBaselinePool:evaluateAssociations(associationMixed,clozeRows,{candidateModel:associationBase})};
  const comparisons=[];
  for(const size of [2000,4000]){
   if(diverse.length<size||nested.length<2*size)continue;
   const conversation=nested.slice(0,2*size),mixed=[...nested.slice(0,size),...diverse.slice(0,size)];
   for(const [kind,pseudo] of [['conversation-only',conversation],['mixed',mixed]]){
    const student=trainBoundaries([...train,...train,...pseudo],counts,index.terms,frozenCfg);
    comparisons.push({kind,totalPseudo:pseudo.length,news:kind==='mixed'?size:0,result:evaluateBoundaries(student,sets.dev,frozenDecoder)});
   }
  }
  // v41: reuse locally agreed gaps, never fabricate complete tokenizations.
  const partialPaths=[process.env.ATHENAEUM_PARTIAL_LABELS,process.env.ATHENAEUM_NEWS_PARTIAL_LABELS];
  if(partialPaths.every(Boolean)){
   const deny=new Set([...train,...reserved,...merged.accepted,...cleanNews.accepted].map(signature));
   const pool=[];const screen={supplied:0,overlap:0,accepted:0};
   for(let sourceIndex=0;sourceIndex<2;sourceIndex++){
    const rows=fs.readFileSync(partialPaths[sourceIndex],'utf8').trim().split(/\r?\n/).filter(Boolean).map(JSON.parse);
    const expected=sourceIndex?nr:teacherReport;
    assert.equal(rows.length,expected.stats.partialSentences||0);
    assert.equal(rows.reduce((n,r)=>n+r.labels.length,0),expected.stats.partialGaps||0);
    for(const row of rows){
     screen.supplied++;assert.equal(row.source,sourceIndex?'wikinews':'tatoeba');assert.equal(row.offsetUnit,'Unicode code point');
     assert.equal(row.boundaryEvidence,'local shared spans: spacy+ jieba');
     assert(typeof row.text==='string'&&Array.isArray(row.labels)&&row.labels.length);
     const sig=signature({tokens:[{form:row.text}]});if(deny.has(sig)){screen.overlap++;continue;}deny.add(sig);screen.accepted++;
     pool.push({text:row.text,labels:row.labels,source:row.source,key:digest({tokens:[{form:row.text}]})});
    }
   }
   pool.sort((a,b)=>a.key.localeCompare(b.key));
   const full=[...train,...train,...nested.slice(0,2000),...diverse.slice(0,2000)];
   const control=trainBoundaries(full,counts,index.terms,frozenCfg);
   const partialCandidates=[];
   const caps=process.env.ATHENAEUM_EXPANDED_PARTIAL==='1'?[10000,30000,100000,300000]:[10000,30000];
   for(const cap of caps){
    let gaps=0;const sample=[];
    for(const row of pool){if(gaps+row.labels.length>cap)continue;sample.push(row);gaps+=row.labels.length;if(gaps===cap)break;}
    if(!gaps)continue;
    const student=trainBoundaries(full,counts,index.terms,{...frozenCfg,partialRows:sample});
    assert.equal(student.partialTrainingGaps,gaps);assert.equal(student.fullTrainingGaps,control.trainingGaps);
    const sourceGaps=Object.create(null),sourceSentences=Object.create(null);
    let positive=0;
    for(const row of sample){
     sourceGaps[row.source]=(sourceGaps[row.source]||0)+row.labels.length;
     sourceSentences[row.source]=(sourceSentences[row.source]||0)+1;
     positive+=row.labels.filter(([,y])=>y===1).length;
    }
    partialCandidates.push({cap,gaps,sentences:sample.length,sourceGaps,sourceSentences,positiveGaps:positive,negativeGaps:gaps-positive,result:evaluateBoundaries(student,sets.dev,frozenDecoder)});
   }
   // v49: balance partial supervision by source; keep the full training foundation frozen.
   // Use whole rows, never invent labels, and report realized quotas rather than assuming equality.
   if(process.env.ATHENAEUM_BALANCED_PARTIAL==='1'){
    const balanced=[];
    for(const cap of [30000,100000]){
     const selected=[];let gaps=0;
     const sourceGaps=Object.create(null);
     for(const source of ['tatoeba','wikinews']){
      let used=0;
      for(const row of pool){
       if(row.source!==source||used+row.labels.length>cap/2)continue;
       selected.push(row);used+=row.labels.length;
       if(used===cap/2)break;
      }
      sourceGaps[source]=used;gaps+=used;
     }
     selected.sort((a,b)=>a.key.localeCompare(b.key));
     assert(gaps>0&&gaps<=cap);
     const student=trainBoundaries(full,counts,index.terms,{...frozenCfg,partialRows:selected});
     assert.equal(student.partialTrainingGaps,gaps);
     assert.equal(student.fullTrainingGaps,control.trainingGaps);
     const positive=selected.reduce((n,r)=>n+r.labels.filter(([,y])=>y===1).length,0);
     // Decoder grid uses development only, and identical grid is evaluated on control.
     const decoderGrid=[-2,-1.5,-1,-.5,0].map(bias=>({bias,result:evaluateBoundaries(student,sets.dev,{...frozenDecoder,bias})}));
     balanced.push({cap,gaps,sourceGaps,sentences:selected.length,positive,negative:gaps-positive,frozen:evaluateBoundaries(student,sets.dev,frozenDecoder),decoderGrid});
    }
    report.balancedPartialExperiment={scope:'development only; source quotas by gap count; fixed complete training; decoder grid also evaluated on control; no independent accuracy claim',controlGrid:[-2,-1.5,-1,-.5,0].map(bias=>({bias,result:evaluateBoundaries(control,sets.dev,{...frozenDecoder,bias})})),candidates:balanced};
   }
   report.partialAgreementExperiment={scope:'development only; partial boundary labels, no grammar or senses; same complete supervision and decoder',screen,availableGaps:pool.reduce((n,r)=>n+r.labels.length,0),caps,control:evaluateBoundaries(control,sets.dev,frozenDecoder),candidates:partialCandidates};
  }
  report.multiSourceTeacherExperiment={scope:'development only; exact overlap screening, not near-duplicate clearance; matched number of pseudo sentences, not character gaps; no grammar or sense claims',newsSource:nr.source,screen:cleanNews.stats,eligibleAfterArticleCap:diverse.length,articleCount:articleCounts.size,comparisons};
 }
 report.teacherStudentExperiment={scope:'development only; research pseudo-labels; no additional sense or grammar supervision; no release or independent accuracy claim',source:teacherReport.source,teachers:teacherReport.teachers,screen:merged.stats,sampling:{originalPilot:originalPilot.length,additional:expanded.length,nested:true},baseline,matchedGoldRepetitionControl:evaluateBoundaries(matchedControl,sets.dev,frozenDecoder),candidates};
}else report.teacherStudentExperiment={status:'not-run',reason:'No teacher annotation artifact supplied'};
report.targets={segmentationF1:.95,contextualSensePrecision:.95,contextualSenseCoverageFloor:.9,independentEvaluationRequired:true};
console.log('CORPUS_EVALUATION '+JSON.stringify(report));
if(process.env.CORPUS_REPORT)fs.writeFileSync(process.env.CORPUS_REPORT,JSON.stringify(report,null,2)+'\n');
