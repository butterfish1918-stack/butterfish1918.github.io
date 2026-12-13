/* Local, deterministic pilot; no external models. */
(function(root){
 const norm=s=>String(s||'').normalize('NFKC').toLowerCase().trim();
 const exactSpan=(text,start,end,label)=>({start,end,text:text.slice(start,end),label});
 const delimiter=/[。！？；，,!?;\n]/;
 function indexEntries(entries){
  const terms=new Map(),ids=new Map(),prefix=new Set();
  for(const e of entries){ids.set(e.id,e);if(e.kind!=='dictionary')continue;for(const term of new Set([norm(e.term),norm(e.aliases)].filter(Boolean))){if(!terms.has(term))terms.set(term,[]);terms.get(term).push(e);for(let i=1;i<term.length&&i<=12;i++)prefix.add(term.slice(0,i));}}
  return {terms,ids,prefix};
 }
 function clause(text,range){let start=range.start,end=range.end;while(start>0&&!delimiter.test(text[start-1]))start--;while(end<text.length&&!delimiter.test(text[end]))end++;return {start,end};}
 function profileMatch(p,text,r,opts={}){
  const c=clause(text,r),left=text.slice(c.start,r.start),right=text.slice(r.end,c.end+(c.end<text.length?1:0));
  const l=p.left?left.match(new RegExp(p.left,'u')):null,rr=p.right?right.match(new RegExp(p.right,'u')):null;
  if(p.left&&!l||p.right&&!rr)return null;
  const spans=[];if(l?.[0])spans.push(exactSpan(text,c.start+l.index,c.start+l.index+l[0].length,'preceding cue'));if(rr?.[0])spans.push(exactSpan(text,r.end+rr.index,r.end+rr.index+rr[0].length,'following cue'));
  if(p.adjacent){const neighbor=opts.adjacent?.[p.adjacent.side];if(!neighbor?.text)return null;const hit=neighbor.text.match(new RegExp(p.adjacent.pattern,'u'));if(!hit?.[0])return null;spans.push({...exactSpan(neighbor.text,hit.index,hit.index+hit[0].length,'adjacent '+p.adjacent.side+' cue'),segment:p.adjacent.side,documentId:neighbor.documentId||''});}
  if(!spans.length)return null;
  return {key:p.key,weight:p.weight,evidence:spans,source:p.source,kind:p.kind};
 }
 function grammarMatches(pack,text,r,whole){
  const out=[],uses=new Map((pack.grammar?.uses||[]).map(u=>[u.id,u]));
  const add=(id,spans,confidence)=>{const use=uses.get(id);if(!use||!spans.length||!whole&&!spans.some(s=>s.start<r.end&&s.end>r.start))return;out.push({use,spans,confidence});};
  for(const rule of pack.grammar?.rules||[]){for(const m of text.matchAll(new RegExp(rule.pattern,'dgu'))){const spans=m.indices.slice(1).map(([a,b],i)=>exactSpan(text,a,b,rule.labels[i]));if(rule.excludeRight&&new RegExp(rule.excludeRight,'u').test(text.slice(spans[1].end)))continue;add(rule.id,spans,'Contextual candidate');}}
  for(const ann of pack.grammar?.annotations||[]){let at=0;while((at=text.indexOf(ann.text,at))>=0){let cursor=at;const spans=ann.parts.map(([t,label])=>{let i=text.indexOf(t,cursor);cursor=i+t.length;return exactSpan(text,i,cursor,label);});add(ann.id,spans,'Annotated occurrence');at+=ann.text.length;}}
  const amb=pack.grammar?.ambiguous;if(amb)for(const m of text.matchAll(new RegExp(amb.pattern,'dgu'))){const spans=m.indices.slice(1).map(([a,b],i)=>exactSpan(text,a,b,amb.labels[i]));for(const id of amb.ids)add(id,spans,'Ambiguous — context needed');}
  return out.sort((a,b)=>a.spans[0].start-b.spans[0].start);
 }


 // Project existing source-linked grammar matches onto a candidate token path.
 // Dictionary coverage alone never introduces new syntactic labels or actors.
 function grammarRelations(matches,tokens){
  const bounds=new Set(tokens.flatMap(t=>[t.start,t.end])),groups=new Map();
  for(const m of matches){
   const key=m.spans.map(s=>s.start+':'+s.end).join(',');
   if(!groups.has(key))groups.set(key,[]);
   const group=groups.get(key);if(!group.some(g=>g.use.id===m.use.id))group.push(m);
  }
  return [...groups.values()].map(group=>{
   const m=group[0],aligned=m.spans.every(s=>bounds.has(s.start)&&bounds.has(s.end));
   const unknown=m.spans.some(s=>tokens.some(t=>(t.kind==='unknown'||t.kind==='corpus')&&t.start<s.end&&t.end>s.start));
   const ambiguous=group.length>1||group.some(g=>g.confidence.startsWith('Ambiguous'));
   const inferred=group.some(g=>g.use.id==='cl-actor-inferred');
   const status=!aligned?'boundary-conflict':unknown?'incomplete':ambiguous?'ambiguous':inferred?'editorial-inference':'aligned';
   return {status,uses:group.map(g=>({id:g.use.id,name:g.use.name,source:g.use.source,roles:g.spans})),aligned,unknown,ambiguous,inferred};
  });
 }


 // Joint hypotheses are diagnostics only. The bounded beam ranks unary evidence
 // first, then adjacent sense compatibility; no probabilities or assertion changes.
 function jointHypotheses(index,tokens,relations,evidence,config){
  if(!config)return undefined;
  const bounds=new Set(tokens.flatMap(t=>[t.start,t.end])),pairs=config.pairs||[],links=config.grammarLinks||{};
  const exact=(s,t)=>s.start===t.start&&s.end===t.end;
  const candidates=tokens.map((t,i)=>{
   if(t.kind!=='dictionary')return [{id:null,score:0,clues:[]}];
   const entries=index.terms.get(norm(t.text))||[],byId=new Map(entries.map(e=>[e.id,e])),choices=new Map();
   const add=id=>{if(!byId.has(id))return null;if(!choices.has(id)){const e=byId.get(id);choices.set(id,{id,meaning:e.meaning,reading:e.reading,score:0,clues:[],keys:new Set()});}return choices.get(id);};
   for(const h of evidence(t)){if(!h.evidence.every(s=>!s.segment&&bounds.has(s.start)&&bounds.has(s.end)))continue;
    const c=add(h.id);if(!c)continue;const k=h.evidence.map(s=>s.start+':'+s.end).join(',');
    if(!c.keys.has(k)){c.keys.add(k);c.score+=h.weight;c.clues.push({kind:'lexical',spans:h.evidence,source:h.source});}}
   for(const g of relations)if(g.status==='aligned')for(const u of g.uses){
    const id=links[u.id];if(!id||!u.roles.some(s=>exact(s,t)))continue;
    const c=add(id);if(!c)continue;
    // The same construction may already supply lexical support; never add it twice.
    c.score=Math.max(c.score,3);c.clues.push({kind:'grammar',use:u.id,spans:u.roles,source:u.source});
   }
   for(const pair of pairs){if(i+1<tokens.length&&tokens[i+1].kind==='dictionary'&&norm(t.text)===norm(pair.leftTerm)&&norm(tokens[i+1].text)===norm(pair.rightTerm))add(pair.left);
    if(i>0&&tokens[i-1].kind==='dictionary'&&norm(tokens[i-1].text)===norm(pair.leftTerm)&&norm(t.text)===norm(pair.rightTerm))add(pair.right);}
   const ranked=[...choices.values()].sort((a,b)=>b.score-a.score||a.id.localeCompare(b.id));
   return [{id:null,score:0,clues:[]},...ranked.slice(0,6).map(({keys,...c})=>c)];
  });
  const compare=(a,b)=>b.score-a.score||b.links.length-a.links.length||a.unsupported-b.unsupported||a.key.localeCompare(b.key);
  let beam=[{score:0,links:[],unsupported:0,assignments:[],key:''}];
  for(let i=0;i<tokens.length;i++){
   const next=[];
   for(const h of beam)for(const c of candidates[i]){
    const prev=h.assignments.at(-1),t=tokens[i],left=tokens[i-1];
    const pair=prev?.id&&c.id&&left?.kind==='dictionary'&&t.kind==='dictionary'&&prev.end===t.start&&(prev.score>0||c.score>0)?pairs.find(p=>p.left===prev.id&&p.right===c.id&&norm(left.text)===norm(p.leftTerm)&&norm(t.text)===norm(p.rightTerm)):null;
    const assignment={...c,start:t.start,end:t.end,text:t.text};
    const links=pair?[...h.links,{id:pair.id,label:pair.label,source:pair.source,left:{start:prev.start,end:prev.end,id:prev.id},right:{start:t.start,end:t.end,id:c.id}}]:h.links;
    next.push({score:h.score+c.score,links,unsupported:h.unsupported+Number(!!c.id&&!c.score),assignments:[...h.assignments,assignment],key:h.key+'|'+(c.id||'~')});
   }
   // Preserve alternatives by final sense so a promising next-token pair is not pruned early.
   const groups=new Map();for(const h of next.sort(compare)){const k=h.assignments.at(-1).id||'~',g=groups.get(k)||[];if(g.length<3){g.push(h);groups.set(k,g);}}
   beam=[...groups.values()].flat().sort(compare).slice(0,24);
  }
  const valid=beam.filter(h=>h.assignments.every(a=>!a.id||a.score>0||h.links.some(l=>l.left.start===a.start&&l.left.id===a.id||l.right.start===a.start&&l.right.id===a.id)));
  const result=valid.sort(compare).slice(0,4).map(h=>({score:h.score,links:h.links,assignments:h.assignments.filter(a=>a.id),unresolved:tokens.filter((t,i)=>t.kind!=='literal'&&!h.assignments[i].id).length}));
  return {method:'bounded joint hypotheses; adjacent pair compatibility breaks ties only',hypotheses:result};
 }


 // Experimental UPOS sequence hypotheses. Observed word/tag counts and smoothed
 // adjacent tag transitions only; not a dependency parse or a dictionary sense.
 function corpusTags(tokens,model){
  if(model?.format!=='athenaeum-upos-model'||model.schema!==1||model.language!=='zh-Hans'||!model.forms||!model.transitions||!model.totals||!Number.isFinite(model.weight)||model.weight<0||model.weight>1)return undefined;
  const tags=['ADJ','ADP','ADV','AUX','CCONJ','DET','INTJ','NOUN','NUM','PART','PRON','PROPN','SCONJ','SYM','VERB','X'];
  const count=(obj,k)=>obj&&Object.hasOwn(obj,k)&&Number.isSafeInteger(obj[k])&&obj[k]>0?obj[k]:0;
  const choices=t=>{
   if(t.kind!=='dictionary'&&t.kind!=='corpus')return [];
   const key=norm(t.text),row=Object.hasOwn(model.forms,key)?model.forms[key]:null;
   const total=tags.reduce((s,k)=>s+count(row,k),0);
   if(total<2)return [];
   return tags.filter(k=>count(row,k)>0).map(tag=>({tag,observations:count(row,tag),score:Math.log(count(row,tag)/total)}));
  };
  const transition=(a,b)=>{
   const row=Object.hasOwn(model.transitions,a)?model.transitions[a]:null;
   const total=count(model.totals,a),n=count(row,b);
   if(!total||n>total)return 0;
   return model.weight*Math.log((n+1)/(total+tags.length));
  };
  const assignments=[];let beam=[],run=[];
  const flush=()=>{
   if(!run.length)return;
   const best=beam[0];
   for(let i=0;i<run.length;i++){const {t,c}=run[i],tag=best.sequence[i];assignments.push({start:t.start,end:t.end,text:t.text,tag,observations:c.find(x=>x.tag===tag).observations,alternatives:c.map(x=>({tag:x.tag,observations:x.observations})).sort((a,b)=>b.observations-a.observations||a.tag.localeCompare(b.tag))});}
   beam=[];run=[];
  };
  const order=(a,b)=>b.score-a.score||a.sequence.join(',').localeCompare(b.sequence.join(','));
  for(const t of tokens){
   const c=choices(t);
   if(!c.length){flush();continue;}
   const prev=run.at(-1)?.t;if(prev&&prev.end!==t.start)flush();
   const next=new Map();
   for(const x of c){
    const candidates=beam.length?beam.map(p=>({score:p.score+x.score+transition(p.sequence.at(-1),x.tag),sequence:[...p.sequence,x.tag]})):[{score:x.score,sequence:[x.tag]}];
    next.set(x.tag,candidates.sort(order)[0]);
   }
   beam=[...next.values()].sort(order);run.push({t,c});
  }
  flush();return {method:'training-corpus word/tag observations and smoothed adjacent UPOS transitions; diagnostic only',assignments};
 }

 // Bounded k-best dictionary lattice. Costs are search heuristics, not probabilities.
 // UTF-16 offsets always refer to the immutable original source.
 function segmentation(index,text,r,pack={}){
  const hard=/[。！？!?；;\r\n]/u,separator=/[\p{P}\p{Z}\s]/u;
  const offsets=[0];for(const ch of text)offsets.push(offsets.at(-1)+ch.length);
  if(!r||!Number.isInteger(r.start)||!Number.isInteger(r.end)||r.start>=r.end||!offsets.includes(r.start)||!offsets.includes(r.end))return {status:'unavailable',reason:'selection splits a Unicode character or is invalid',paths:[]};
  let start=r.start,end=r.end;
  while(start>0&&!hard.test(text[start-1]))start--;
  while(end<text.length&&!hard.test(text[end]))end++;
  if(end<text.length&&hard.test(text[end]))end++;
  const pos=offsets.filter(n=>n>=start&&n<=end);
  if(pos.length>161)return {status:'unavailable',reason:'sentence exceeds 160 Unicode characters',paths:[]};
  // Experimental Mandarin-only word-form prior. Never supplies senses or new entries.
  const freq=pack.packId==='modern-mandarin-reference'?pack.corpusFrequency:null;
  const usable=freq?.format==='athenaeum-word-frequency'&&freq.schema===1&&freq.language==='zh-Hans'&&Number.isFinite(freq.maxCount)&&freq.maxCount>0&&Number.isFinite(freq.weight)&&freq.weight>=0&&freq.weight<=0.8&&freq.counts&&typeof freq.counts==='object';
  const wordCost=term=>{if(!usable)return 1;const n=Object.hasOwn(freq.counts,term)?freq.counts[term]:0;return 1-freq.weight*Math.log1p(Number.isFinite(n)?Math.max(0,Math.min(n,freq.maxCount)):0)/Math.log1p(freq.maxCount);};
  // Corpus-only spans are unglossed hypotheses, never dictionary entries.
  const minCount=usable&&Number.isInteger(freq.minCorpusCount)&&freq.minCorpusCount>=2&&freq.minCorpusCount<=100?freq.minCorpusCount:0;
  const corpusCount=term=>Object.hasOwn(freq.counts,term)&&Number.isSafeInteger(freq.counts[term])&&freq.counts[term]<=freq.maxCount?freq.counts[term]:0;
  // Bounded adjacent word-form evidence, not a semantic or dependency relation.
  const bigram=usable?freq.bigrams:null;
  const pairEnabled=bigram?.format==='athenaeum-adjacent-forms'&&bigram.schema===1&&bigram.counts&&typeof bigram.counts==='object'&&Number.isFinite(bigram.weight)&&bigram.weight>0&&bigram.weight<=.4;
  const lexical=t=>t?.kind==='dictionary'||t?.kind==='corpus';
  const pairBonus=(left,right)=>{
   if(!pairEnabled||!lexical(left)||!lexical(right)||left.end!==right.start)return 0;
   const a=norm(left.text),b=norm(right.text),k=a+'\t'+b;
   const n=Object.hasOwn(bigram.counts,k)?bigram.counts[k]:0,ca=corpusCount(a),cb=corpusCount(b);
   if(!Number.isSafeInteger(n)||n<2||n>Math.min(ca,cb))return 0;
   return bigram.weight*(n/(n+5))*(n/Math.sqrt(ca*cb));
  };
  const last=pos.length-1,states=Array.from({length:pos.length},()=>new Map());
  const order=(a,b)=>a.cost-b.cost||a.unknown-b.unknown||a.key.localeCompare(b.key);
  const insert=(i,flags,path)=>{const list=states[i].get(flags)||[];list.push(path);list.sort(order);if(pairEnabled){
    // Future pair costs depend on the final word. Retain diverse endings before global pruning.
    const seen=new Map(),kept=[];for(const p of list){const last=p.tokens.at(-1),k=lexical(last)?norm(last.text):'';const n=seen.get(k)||0;if(n>=3)continue;seen.set(k,n+1);kept.push(p);if(kept.length>=24)break;}states[i].set(flags,kept);
   }else{if(list.length>6)list.pop();states[i].set(flags,list);}};
  insert(0,0,{cost:0,unknown:0,tokens:[],key:''});
  for(let i=0;i<last;i++){
   const a=pos[i],ch=text.slice(a,pos[i+1]),edges=[];
   if(separator.test(ch))edges.push({j:i+1,kind:'literal',cost:0,ids:[]});
   else{
    for(let j=i+1;j<=last&&pos[j]-a<=12;j++){
     const unit=text.slice(pos[j-1],pos[j]);if(separator.test(unit))break;
     const term=norm(text.slice(a,pos[j])),entries=index.terms.get(term);
     if(entries?.length)edges.push({j,kind:'dictionary',cost:wordCost(term),ids:entries.slice(0,8).map(e=>e.id),candidateCount:entries.length});
     else if(minCount&&corpusCount(term)>=minCount)edges.push({j,kind:'corpus',cost:wordCost(term)+0.75,ids:[]});
     if(!minCount&&!index.prefix.has(term))break;
    }
    if(!edges.some(e=>e.j===i+1))edges.push({j:i+1,kind:'unknown',cost:6,ids:[]});
   }
   for(const [flags,paths] of states[i])for(const path of paths)for(const e of edges){
    const b=pos[e.j],exact=a===r.start&&b===r.end,overlap=a<r.end&&b>r.start,cross=overlap&&(a<r.start||b>r.end);
    const token={...exactSpan(text,a,b,e.kind),kind:e.kind,ids:e.ids,candidateCount:e.candidateCount||0};
    insert(e.j,flags|(exact?1:0)|(cross?2:0),{cost:path.cost+e.cost-pairBonus(path.tokens.at(-1),token),unknown:path.unknown+Number(e.kind==='unknown'),tokens:[...path.tokens,token],key:path.key+','+b});
   }
  }
  // A contextual profile is compatible only when its nonempty cue spans align
  // with boundaries in the same candidate path. Use only as a tie-breaker.
  const profiles=new Map(),hits=new Map();
  for(const p of pack.profiles||[]){const k=norm(p.term);if(!profiles.has(k))profiles.set(k,[]);profiles.get(k).push(p);}
  function evidence(t){
   const key=t.start+':'+t.end;if(hits.has(key))return hits.get(key);
   const entries=index.terms.get(norm(t.text))||[],ids=new Set(entries.map(e=>e.id));
   const h=(profiles.get(norm(t.text))||[]).filter(p=>p.weight>=3&&ids.has(p.id)&&!p.adjacent).map(p=>{const h=profileMatch(p,text,t);return h?{...h,id:p.id}:null;}).filter(Boolean);
   hits.set(key,h);return h;
  }
  const matches=grammarMatches(pack,text,{start,end},true).filter(m=>m.spans.every(s=>s.start>=start&&s.end<=end));
  const all=[...states[last].values()].flat().map(x=>{
   const bounds=new Set([start,...x.tokens.map(t=>t.end)]);
   const compatible=x.tokens.filter(t=>t.kind==='dictionary'&&evidence(t).some(h=>h.evidence.every(s=>!s.segment&&bounds.has(s.start)&&bounds.has(s.end)))).length;
   const selection=x.tokens.some(t=>t.start===r.start&&t.end===r.end)?'exact':x.tokens.some(t=>t.start<r.end&&t.end>r.start&&(t.start<r.start||t.end>r.end))?'overlapping':'split';
   const relations=grammarRelations(matches,x.tokens),grammarAligned=relations.filter(g=>g.status==='aligned').length;
   return {...x,compatible,selection,relations,grammarAligned};
  }).sort((a,b)=>a.cost-b.cost||a.unknown-b.unknown||b.grammarAligned-a.grammarAligned||b.compatible-a.compatible||a.key.localeCompare(b.key));
  const chosen=[];const add=x=>{if(x&&!chosen.some(y=>y.key===x.key))chosen.push(x);};
  add(all[0]);for(const kind of ['exact','overlapping','split'])add(all.find(x=>x.selection===kind));
  for(const x of all){if(chosen.length>=6)break;add(x);}
  return {status:'candidate-paths',range:{start,end},method:pairEnabled?'dictionary lattice with bounded adjacent word-form evidence; diagnostic only':minCount?'dictionary and unglossed corpus-only spans; diagnostic only':usable?'dictionary lattice with bounded Mandarin corpus-frequency discount; diagnostic only':'dictionary coverage and token count; boundary-aligned grammar and editorial cues break ties; no probability or verified parse',
   paths:chosen.map(({cost,unknown,tokens,selection,compatible,relations,grammarAligned})=>({cost,unknown,tokens,selection,compatible,relations,grammarAligned,joint:jointHypotheses(index,tokens,relations,evidence,pack.joint),...(usable&&freq.upos?{corpusTags:corpusTags(tokens,freq.upos)}:{})}))};
 }

 // v31: source-linked sense-specific collocation/example retrieval, diagnostic only.
 // Match literal, immediately adjacent context at the exact selected occurrence.
 // A generic character overlap, a different occurrence, or a bare headword is not evidence.
 function senseExamples(index,pack,text,r){
  if(pack.packId!=='modern-mandarin-reference'||!r||!Number.isInteger(r.start)||!Number.isInteger(r.end)||r.start<0||r.end>text.length||r.start>=r.end)return [];
  const term=text.slice(r.start,r.end),entries=index.terms.get(norm(term))||[];
  if(!term||[...term].length>12)return [];
  const c=clause(text,r),left=text.slice(c.start,r.start),right=text.slice(r.end,c.end);
  const han=/^\p{Script=Han}+$/u,results=[];
  for(const e of entries){
   if(!e.source)continue;
   const candidates=new Map();
   const add=(phrase,kind)=>{
    if(typeof phrase!=='string'||!phrase||[...phrase].length>100)return;
    const at=phrase.indexOf(term);
    if(at<0||phrase.indexOf(term,at+term.length)>=0)return;
    const a=phrase.slice(0,at).match(/\p{Script=Han}+$/u)?.[0]||'',b=phrase.slice(at+term.length).match(/^\p{Script=Han}+/u)?.[0]||'';
    const l=[...a].slice(-6),rr=[...b].slice(0,6);
    let lmatch='',rmatch='';
    for(let n=1;n<=l.length;n++){const x=l.slice(-n).join('');if(left.endsWith(x))lmatch=x;}
    for(let n=1;n<=rr.length;n++){const x=rr.slice(0,n).join('');if(right.startsWith(x))rmatch=x;}
    const length=[...lmatch+rmatch].length;
    if(length<2||!han.test(lmatch+rmatch))return;
    // Collocations must match their complete adjacent context, not just a fragment.
    if(kind==='collocation'&&(lmatch!==a||rmatch!==b))return;
    const spans=[];if(lmatch)spans.push(exactSpan(text,r.start-lmatch.length,r.start,'example preceding context'));
    if(rmatch)spans.push(exactSpan(text,r.end,r.end+rmatch.length,'example following context'));
    const key=spans.map(s=>s.start+':'+s.end).join(',');
    const hit={kind,phrase,source:e.source,spans,matchedCharacters:length};
    const previous=candidates.get(key);if(!previous||kind==='collocation'&&previous.kind!=='collocation')candidates.set(key,hit);
   };
   for(const phrase of String(e.collocations||'').split(/[、，,；;|]/u))add(phrase.trim(),'collocation');
   if(e.example)add(e.example,'example');
   const hits=[...candidates.values()].sort((a,b)=>b.matchedCharacters-a.matchedCharacters||Number(b.kind==='collocation')-Number(a.kind==='collocation'));
   if(hits.length)results.push({id:e.id,score:hits[0].matchedCharacters,evidence:hits.slice(0,3)});
  }
  return results.sort((a,b)=>b.score-a.score||a.id.localeCompare(b.id));
 }

 function rank(index,pack,text,r,opts={}){
  if(!r||!Number.isInteger(r.start)||!Number.isInteger(r.end)||r.start<0||r.end>text.length||r.start>=r.end)return {status:'ordinary',senses:[],grammar:[],boundaries:[]};
  const term=norm(text.slice(r.start,r.end)),c=clause(text,r),exact=index.terms.get(term)||[],grammar=grammarMatches(pack,text,r,!!opts.whole);
  const profiles=(pack.profiles||[]).filter(p=>norm(p.term)===term);
  const senses=exact.map((e,i)=>{const hits=profiles.filter(p=>p.id===e.id).map(p=>profileMatch(p,text,r,opts)).filter(Boolean);let score=0;const keys=new Set(),spans=[];for(const h of hits){const signature=h.evidence.map(s=>(s.segment||'current')+':'+s.start+':'+s.end).join(',');if(keys.has(signature))continue;keys.add(signature);score+=h.weight;spans.push(...h.evidence);}
   // Grammar-to-sense support: only already installed IDs and same selected occurrence.
   const link={'use-le-event':'m-le-aspect','use-le-change':'m-le-change','use-ba-result':'m-ba','use-bei-agent':'m-bei','use-de-noun':'m-de-noun','use-de-degree':'m-de-degree','use-guo-experience':'cn-1970','use-zai-repeat':'m-zai'};
   const gm=grammar.find(m=>link[m.use.id]===e.id&&!m.confidence.startsWith('Ambiguous')&&m.spans.some(s=>s.start===r.start&&s.end===r.end));
   if(gm&&score===0){score=3;spans.push(...gm.spans.filter(s=>s.start!==r.start||s.end!==r.end));}
   return {id:e.id,term:e.term,reading:e.reading,meaning:e.meaning,source:e.source,score,evidence:spans,profiles:hits.map(h=>h.key),order:i,exactScript:norm(e.term)===term};});
  senses.sort((a,b)=>b.score-a.score||Number(b.exactScript)-Number(a.exactScript)||a.order-b.order);
  // Adaptation may reorder already supported alternatives only, never change the decision gate.
  const supported=senses.filter(x=>x.score>=3),baseTop=senses[0],baseSecond=senses[1];
  const baseGate=!!baseTop&&baseTop.score>=3&&baseTop.score-(baseSecond?.score||0)>=2;
  if(opts.adaptation){for(const s of supported){const comparable=(opts.feedback||[]).filter(f=>f.packId===pack.packId&&f.term===term&&f.kind==='sense'&&f.status==='corrected'&&f.replacement===s.id&&s.profiles.some(p=>f.profiles?.includes(p)));const unique=new Set(comparable.map(f=>f.sourceKey));const conflicts=(opts.feedback||[]).some(f=>f.packId===pack.packId&&f.term===term&&f.kind==='sense'&&f.status==='corrected'&&f.replacement!==s.id&&s.profiles.some(p=>f.profiles?.includes(p)));if(unique.size>=2&&!conflicts)s.adjustment=.25;}senses.sort((a,b)=>(b.score+(b.adjustment||0))-(a.score+(a.adjustment||0))||a.order-b.order);}
  const boundaries=[];
  for(let start=Math.max(c.start,r.start-6);start<=r.start;start++){for(let end=start+1;end<=Math.min(c.end,start+12,r.end+6);end++){const t=norm(text.slice(start,end));if(!index.prefix.has(t)&&!index.terms.has(t))break;if(end<r.end||start===r.start&&end===r.end||!index.terms.has(t))continue;const es=index.terms.get(t);boundaries.push({...exactSpan(text,start,end,'Possible word boundary'),ids:es.slice(0,12).map(e=>e.id),count:es.length});}}
  boundaries.sort((a,b)=>(b.end-b.start)-(a.end-a.start)||a.start-b.start);
  const ambiguousGrammar=grammar.some(m=>m.confidence.startsWith('Ambiguous'));
  const status=ambiguousGrammar&&!opts.whole?'ambiguous':baseGate&&senses[0]?.id===baseTop?.id?'supported':supported.length>1?'alternatives':exact.length?'ordinary':'missing';
  return {status,...(opts.senseExamples?{senseExamples:senseExamples(index,pack,text,r)}:{}),segmentation:opts.segmentation?segmentation(index,text,r,pack):undefined,senses:senses.slice(0,32),candidateIds:senses.map(s=>s.id),top:status==='supported'?senses[0]:null,grammar,boundaries:boundaries.slice(0,16),fixedRange:{start:r.start,end:r.end},unresolvedActor:(pack.unresolvedActors||[]).some(a=>{const at=text.indexOf(a.text);return at>=0&&(!a.unless||!text.includes(a.unless))&&(opts.whole||at<r.end&&at+a.text.length>r.start);}),grammarUses:pack.grammar?.uses||[],ambiguousGrammar};
 }
 root.AthenaRanker={indexEntries,rank,grammarMatches,norm,segmentation,grammarRelations,jointHypotheses,corpusTags,senseExamples};
})(typeof self!=='undefined'?self:globalThis);
