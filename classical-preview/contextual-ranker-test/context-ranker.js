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
  return {status,senses:senses.slice(0,32),candidateIds:senses.map(s=>s.id),top:status==='supported'?senses[0]:null,grammar,boundaries:boundaries.slice(0,16),fixedRange:{start:r.start,end:r.end},unresolvedActor:(pack.unresolvedActors||[]).some(a=>{const at=text.indexOf(a.text);return at>=0&&(!a.unless||!text.includes(a.unless))&&(opts.whole||at<r.end&&at+a.text.length>r.start);}),grammarUses:pack.grammar?.uses||[],ambiguousGrammar};
 }
 root.AthenaRanker={indexEntries,rank,grammarMatches,norm};
})(typeof self!=='undefined'?self:globalThis);
