// v80: validated research normalization data, not a full-script converter.
const RANGES=[[0x3400,0x4dbf],[0x4e00,0x9fff],[0xf900,0xfaff],[0x20000,0x2ffff],[0x30000,0x323af]];
const one=c=>typeof c==='string'&&[...c].length===1&&!/[\uD800-\uDFFF]/u.test(c);
const inRange=c=>RANGES.some(([lo,hi])=>c.codePointAt(0)>=lo&&c.codePointAt(0)<=hi);
export function loadNormalization(data){
 if(data?.format!=='athenaeum-single-character-normalization-research'||data.schema!==1||data.converter!=='opencc-python-reimplemented'||data.version!=='0.1.7'||data.configuration!=='t2s'||data.assertionsEnabled!==false||!Array.isArray(data.pairs)||data.pairs.length>20000)throw Error('Invalid normalization package');
 const map=new Map();let previous=-1;
 for(const p of data.pairs){
  if(!Array.isArray(p)||p.length!==2||!one(p[0])||!one(p[1])||!inRange(p[0])||p[0]===p[1]||/[\p{P}\p{Z}\s]/u.test(p[1])||p[0].codePointAt(0)<=previous)throw Error('Invalid normalization pair');
  previous=p[0].codePointAt(0);map.set(p[0],p[1]);
 }
 return map;
}
export function normalizeCharacters(text,map){
 if(typeof text!=='string'||!(map instanceof Map))throw Error('Invalid normalization input');
 return [...text].map(c=>map.get(c)??c).join('');
}
