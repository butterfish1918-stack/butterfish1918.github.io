import fs from 'node:fs';
import assert from 'node:assert/strict';
import {loadNormalization,normalizeCharacters} from './normalization-sidecar.mjs';
import {researchLookup} from './research-lookup.mjs';
const data={format:'athenaeum-single-character-normalization-research',schema:1,converter:'opencc-python-reimplemented',version:'0.1.7',configuration:'t2s',assertionsEnabled:false,pairs:[['學','学'],['銀','银']]};
const map=loadNormalization(data);
assert.equal(normalizeCharacters('𠀀學習銀行。',map),'𠀀学習银行。');
assert.equal(researchLookup({text:'𠀀銀行',start:2,end:4,normalization:map}).selection.text,'銀行');
for(const pairs of [[['銀','银行']],[['銀','。']],[['銀','銀']],[['銀','银'],['銀','银']],[['銀','银'],['學','学']],[['A','甲']],[['銀','\ud800']]]){
 assert.throws(()=>loadNormalization({...data,pairs}));
}
assert.throws(()=>loadNormalization({...data,assertionsEnabled:true}));
const [model,fixtures,reportPath]=process.argv.slice(2);
if(model){
 const raw=JSON.parse(fs.readFileSync(model,'utf8')),map=loadNormalization(raw);
 const cases=JSON.parse(fs.readFileSync(fixtures,'utf8'));let chars=0;
 for(const c of cases){
  const out=normalizeCharacters(c.source,map);
  assert.equal(out,c.expected);
  assert.equal([...out].length,[...c.source].length);
  chars+=[...c.source].length;
 }
 const report={format:'athenaeum-normalization-parity-report',schema:1,pairs:map.size,cases:cases.length,characters:chars,agreement:1,codePointLengthPreserved:true,assertionsEnabled:false};
 fs.writeFileSync(reportPath,JSON.stringify(report)+'\n');console.log('NORMALIZATION_PARITY '+JSON.stringify(report));
}
