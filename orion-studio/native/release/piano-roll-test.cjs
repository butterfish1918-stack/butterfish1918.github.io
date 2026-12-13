const assert=require('node:assert/strict');const fs=require('node:fs');const vm=require('node:vm');const path=require('node:path');
const html=fs.readFileSync(path.join(__dirname,'../../index.html'),'utf8');const scripts=[...html.matchAll(/<script(?:\s[^>]*)?>([\s\S]*?)<\/script>/g)];for(const m of scripts)new vm.Script(m[1]);
const code=html.split('// ROLL_EDIT_BEGIN')[1].split('// ROLL_EDIT_END')[0];const edit=vm.runInNewContext(code+'\nplanRollEdit');
const notes=[{step:1,pitch:60,dur:2,vel:90,cents:12},{step:3,pitch:64,dur:1,vel:100,cents:0}];const run=(ix,op)=>edit(notes,ix,16,op);
assert.equal(run([0,1],{kind:'move',steps:1,pitch:2}).selection[0].cents,12);
assert.equal(run([0],{kind:'resize',steps:3}).selection[0].dur,5);
assert.equal(run([0],{kind:'quantize',grid:4}).selection[0].step,0);
assert.equal(run([0],{kind:'velocity',delta:90}).selection[0].vel,127);
assert.equal(run([0],{kind:'duplicate',steps:4}).notes.length,3);
assert.equal(run([0],{kind:'delete'}).notes.length,1);
assert.throws(()=>run([0],{kind:'move',steps:2,pitch:4}),/collide/);
assert.throws(()=>run([0],{kind:'move',steps:-2,pitch:0}),/bounds/);
assert.throws(()=>run([0],{kind:'resize',steps:-2}),/bounds/);
assert.equal(notes[0].step,1);assert.equal(notes[0].dur,2);assert.equal(notes[0].vel,90);
console.log('Piano roll script syntax and atomic edit model fixtures passed');

const extra=vm.runInNewContext(code+'\n({copyRollNotes,pasteRollNotes,boxRollNotes,rollVelocityDelta})');
const copied=extra.copyRollNotes(notes,[0,1]);assert.equal(copied[0].step,0);assert.equal(copied[1].step,2);assert.equal(copied[0].cents,12);
const pasted=extra.pasteRollNotes(notes,copied,16,8);assert.equal(pasted.notes.length,4);assert.equal(pasted.selection[1].step,10);
assert.throws(()=>extra.pasteRollNotes(notes,copied,16,1),/collide/);assert.throws(()=>extra.pasteRollNotes(notes,copied,16,15),/bounds/);
assert.equal(extra.boxRollNotes(notes,16,2,3,60,60).join(','),'0');
const h=run([0,1],{kind:'humanize',seed:1977,amount:8});assert.equal(JSON.stringify(h),JSON.stringify(run([0,1],{kind:'humanize',seed:1977,amount:8})));assert.ok(Math.abs(h.selection[0].vel-90)<=8);assert.equal(h.selection[0].step,1);
assert.equal(run([0,1],{kind:'accent',grid:1,amount:12}).selection[0].vel,102);assert.equal(notes[0].vel,90);
console.log('Clipboard, rectangle selection, deterministic velocity humanisation and accents passed');

const same=vm.runInNewContext(code+'\nsameRollNotes');assert.ok(same(notes,run([0],{kind:'move',steps:0,pitch:0}).notes));assert.equal(run([0],{kind:'velocity',delta:1}).notes[0].pitch,60);assert.equal(extra.boxRollNotes(notes,16,2,2,60,60).length,0);assert.equal(extra.boxRollNotes(notes,16,1,3,61,60).length,0);console.log('Stable order, zero-area rectangle and no-op comparisons passed');
