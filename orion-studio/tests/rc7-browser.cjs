const assert=require('node:assert/strict');
const http=require('node:http');
const fs=require('node:fs');
const path=require('node:path');
const {chromium}=require('playwright');
const root=path.resolve(__dirname,'..');
const server=http.createServer((req,res)=>{
 const name=new URL(req.url,'http://localhost').pathname;
 const file={'/':'index.html','/index.html':'index.html','/icon.svg':'icon.svg','/manifest.webmanifest':'manifest.webmanifest'}[name];
 if(!file){res.writeHead(404);res.end();return}
 res.setHeader('Content-Type',file.endsWith('.html')?'text/html; charset=utf-8':file.endsWith('.svg')?'image/svg+xml':'application/manifest+json');
 res.end(fs.readFileSync(path.join(root,file)));
});
(async()=>{
 await new Promise(resolve=>server.listen(0,'127.0.0.1',resolve));
 let browser;
 try{
  browser=await chromium.launch({headless:true});
  const page=await browser.newPage({viewport:{width:1600,height:1100}});
  const errors=[];page.on('pageerror',e=>errors.push(e.message));page.on('dialog',d=>d.accept());
  const origin='http://127.0.0.1:'+server.address().port;
  await page.goto(origin);await page.locator('#new').click();await page.locator('[data-view="Composition"]').click();
  const state=()=>page.evaluate(()=>JSON.parse(localStorage.getItem('orion-studio-v1')));
  const notes=async()=>{const t=(await state()).tracks[0];return t.patterns[t.activePattern].notes};
  const note=(s,p)=>page.locator('[data-rowpitch="'+p+'"] [data-noteindex]').filter({hasText:/./});
  const cell=(s,p)=>page.locator('[data-rowpitch="'+p+'"] [data-step="'+s+'"]');
  async function drag(locator,dx,dy,edge=false){
   await locator.scrollIntoViewIfNeeded();const b=await locator.boundingBox();assert.ok(b);
   const x=edge?b.x+b.width-4:b.x+Math.min(5,b.width/2),y=b.y+b.height/2;
   await page.mouse.move(x,y);await page.mouse.down();await page.mouse.move(x+dx,y+dy,{steps:8});await page.mouse.up();
  }
  await cell(1,64).click();await cell(3,67).click();assert.equal((await notes()).length,2);
  await drag(note(1,64),30,-25);let ns=await notes();assert.ok(ns.some(n=>n.step===2&&n.pitch===65));
  await drag(note(2,65),30,0,true);ns=await notes();assert.equal(ns.find(n=>n.pitch===65).dur,2);
  await page.locator('#undo').click();assert.equal((await notes()).find(n=>n.pitch===65).dur,1);
  await page.locator('#redo').click();assert.equal((await notes()).find(n=>n.pitch===65).dur,2);
  // Select a box enclosing both note bodies, starting on an empty cell.
  await page.locator('#rollTool').selectOption('Select');await cell(1,68).scrollIntoViewIfNeeded();
  const start=await cell(1,68).boundingBox(),end=await cell(5,64).boundingBox();
  await page.mouse.move(start.x+2,start.y+2);await page.mouse.down();await page.mouse.move(end.x+2,end.y+end.height-2,{steps:10});await page.mouse.up();
  assert.equal(await page.locator('.roll-note.sel').count(),2);
  // A cancelled non-additive marquee restores the original selection.
  await page.mouse.move(start.x+2,start.y+2);await page.mouse.down();await page.mouse.move(end.x+2,start.y+8,{steps:5});await page.locator('#pianoRoll').dispatchEvent('pointercancel');await page.mouse.up();assert.equal(await page.locator('.roll-note.sel').count(),2);
  await page.locator('#rollCopy').click();await page.locator('.roll-head [data-step="8"]').click();await page.locator('#rollPaste').click();
  ns=await notes();assert.equal(ns.length,4);assert.ok(ns.some(n=>n.step===8&&n.pitch===65&&n.dur===2));
  const before=JSON.stringify(ns);await page.locator('#rollPaste').click();assert.equal(JSON.stringify(await notes()),before);assert.match(await page.locator('#status').innerText(),/collide/);
  // Edit the selected pasted notes together by dragging a visible velocity bar.
  const bar=page.locator('.vel-bar.sel').first();await drag(bar,0,-8);ns=await notes();assert.ok(ns.filter(n=>n.step>=8).every(n=>n.vel>90));assert.ok(ns.filter(n=>n.step<8).every(n=>n.vel===90));
  await page.locator('#rollCut').click();assert.equal((await notes()).length,2);await page.locator('#undo').click();assert.equal((await notes()).length,4);
  const original=(await state()).tracks[0];await page.locator('#rollVariation').click();const variation=(await state()).tracks[0];assert.equal(variation.patterns.length,2);assert.equal(variation.activePattern,1);assert.deepEqual(variation.patterns[0],original.patterns[0]);assert.deepEqual(variation.clips,original.clips);
  await page.locator('#patternSelect').selectOption('0');assert.equal(await page.locator('.roll-note.sel').count(),0);
  await page.reload();await page.locator('[data-view="Composition"]').click();assert.equal((await notes()).length,4);assert.equal(await page.locator('.roll-note.sel').count(),0);
  assert.deepEqual(errors,[]);console.log('PASS: graphical draw, drag, resize, undo/redo, marquee, copy/paste collision, velocity drag, cut, variation and reload');
 }finally{if(browser)await browser.close();server.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
