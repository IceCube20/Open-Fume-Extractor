'use strict';
const assert=require('node:assert/strict'),fs=require('node:fs'),path=require('node:path');
const {pathToFileURL}=require('node:url');
const E=require('../sound-editor/engine.js');
const out=path.join(__dirname,'build-checks/sound-editor');fs.mkdirSync(out,{recursive:true});
function checkWave(buffer,frames){
 const b=Buffer.from(buffer);assert.equal(b.toString('ascii',0,4),'RIFF');assert.equal(b.readUInt32LE(4),b.length-8);
 assert.equal(b.toString('ascii',8,16),'WAVEfmt ');assert.equal(b.readUInt32LE(16),16);
 assert.equal(b.readUInt16LE(20),1);assert.equal(b.readUInt16LE(22),1);assert.equal(b.readUInt32LE(24),16000);
 assert.equal(b.readUInt32LE(28),32000);assert.equal(b.readUInt16LE(32),2);assert.equal(b.readUInt16LE(34),16);
 assert.equal(b.toString('ascii',36,40),'data');assert.equal(b.readUInt32LE(40),frames*2);
 assert.equal(b.length,44+frames*2);assert(b.length<=320044);
}
for(const p of E.presets){
 const project=E.preset(p.id),samples=E.render(project);assert.equal(samples.length,E.duration(project)*16);
 assert(samples.every(v=>Number.isFinite(v)&&Math.abs(v)<=.821));assert.equal(Math.abs(samples[0]),0);assert.equal(Math.abs(samples.at(-1)),0);
 assert(samples.some(v=>Math.abs(v)>.01));checkWave(E.wav(project),samples.length);
}
let p=E.preset('beep');
for(const wave of E.WAVES)for(const hz of [40,440,1175,6000]){
 p.steps[0].wave=wave;p.steps[0].hz=hz;assert(E.render(p).every(v=>Number.isFinite(v)&&Math.abs(v)<=.821));
}
p.steps=[{type:'pause',ms:5000},{type:'pause',ms:5000}];
assert(E.render(p).every(v=>v===0));checkWave(E.wav(p),160000);fs.writeFileSync(path.join(out,'ten-seconds.wav'),Buffer.from(E.wav(p)));
for(const change of [p=>p.steps.push({type:'pause',ms:10}),p=>p.volume=101,p=>p.attack=0,p=>p.steps[0].ms=1,p=>p.schema=2,p=>p.steps=Array(65).fill({type:'pause',ms:10})]){
 const bad=structuredClone(p);change(bad);assert.throws(()=>E.validate(bad));
}
for(const hz of [NaN,Infinity,-1,0,8000]){const bad=E.preset('beep');bad.steps[0].hz=hz;assert.throws(()=>E.render(bad));}
assert.throws(()=>E.wav({...p,steps:[]}));assert.equal(E.note(440),'A4');assert.equal(E.note(523),'C5');
assert.equal(E.filename('../../evil<>'),'evil');
console.log('PASS: all presets, four waveforms, sample bounds, canonical MCU WAV header, 10s limit, silence, invalid projects and safe filenames');

async function browser(){
 const modules=process.env.OFE_NODE_MODULES||'C:/Program Files/WindowsApps/OpenAI.CodexPrimaryRuntime.v26-1204-27-0_26.1204.27.0_x64__3k8sg7r9htsxt/dependencies/node/node_modules';
 const {chromium}=require(path.join(modules,'playwright'));
 const browser=await chromium.launch({channel:'msedge',headless:true});
 try{
  for(const width of [1440,820,390,320]){
   const page=await browser.newPage({viewport:{width,height:width>600?1000:844},acceptDownloads:true});
   const errors=[],remote=[];page.on('pageerror',e=>errors.push(e.message));page.on('request',r=>{if(/^https?:/.test(r.url()))remote.push(r.url());});
   await page.goto(pathToFileURL(path.resolve(__dirname,'../sound-editor/index.html')).href);
   await page.waitForFunction(()=>document.querySelectorAll('.step').length===4);
   assert.equal(await page.locator('.preset').count(),11);assert.equal(await page.locator('#play svg').count(),1);
   assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth),'No horizontal overflow '+width);
   assert(await page.locator('.brand img').evaluate(img=>img.complete&&img.naturalWidth>0));
   assert(await page.locator('#waveform').evaluate(c=>{const a=c.getContext('2d').getImageData(0,0,c.width,c.height).data;let n=0;for(let i=0;i<a.length;i+=4)if(a[i+1]>150&&a[i+1]>a[i])n++;return n>200;}),'Nonblank actual waveform '+width);
   await page.locator('.preset[data-preset=chime]').click();await page.locator('#loop').click();await page.locator('#play').click();
   await page.waitForFunction(()=>document.getElementById('audio-status').textContent==='Wiedergabe');
   await page.locator('#stop').click();assert.equal(await page.locator('#audio-status').textContent(),'Bereit');
   await page.locator('#loop').click();
   await page.locator('#add-pause').click();assert.equal(await page.locator('.step').count(),4);
   await page.locator('#step-ms').fill('240');await page.locator('#step-ms').dispatchEvent('change');
   assert.equal(await page.locator('.step.selected .step-duration').textContent(),'240 ms');
   await page.locator('#duplicate').click();assert.equal(await page.locator('.step').count(),5);
   await page.locator('#undo').click();assert.equal(await page.locator('.step').count(),4);
   await page.locator('#redo').click();assert.equal(await page.locator('.step').count(),5);
   await page.locator('#move-down').click();await page.locator('#delete').click();assert.equal(await page.locator('.step').count(),4);
   await page.locator('#step-ms').fill('99999');await page.locator('#step-ms').dispatchEvent('change');
   assert(await page.locator('#message').getAttribute('class')==='error');
   await page.locator('.preset[data-preset=melody]').click();
   const downloadPromise=page.waitForEvent('download');await page.locator('#export').click();
   const download=await downloadPromise;await download.saveAs(path.join(out,'browser-'+width+'.wav'));
   checkWave(fs.readFileSync(path.join(out,'browser-'+width+'.wav')),9440);
   await page.locator('#project-file').setInputFiles({name:'invalid.json',mimeType:'application/json',buffer:Buffer.from('{oops')});
   assert.equal(await page.locator('.step').count(),4);
   const imported=E.preset('sonar');imported.name='<img src=x onerror="window.PWNED=1">';
   await page.locator('#project-file').setInputFiles({name:'test.ofesound.json',mimeType:'application/json',buffer:Buffer.from(JSON.stringify(imported))});
   assert.equal(await page.locator('.step').count(),3);assert.equal(await page.evaluate(()=>window.PWNED),undefined);
   assert.equal(await page.locator('#name').inputValue(),imported.name);
   await page.locator('.preset[data-preset=melody]').click();await page.locator('#message').evaluate(el=>el.hidden=true);
   await page.reload();await page.waitForFunction(()=>document.querySelectorAll('.step').length>0);
   await page.locator('.preset[data-preset=melody]').click();
   await page.screenshot({path:path.join(out,'editor-'+width+'.png'),fullPage:true});
   await page.locator('#help').click();assert(await page.locator('#help-dialog').isVisible());await page.locator('#help-ok').click();
   await page.locator('#new-project').click();assert.equal(await page.locator('.step').count(),0);assert(await page.locator('#export').isDisabled());
   await page.locator('#add-tone').click();await page.locator('#step-ms').fill('5000');await page.locator('#step-ms').dispatchEvent('change');
   await page.locator('#duplicate').click();assert(await page.locator('#add-tone').isDisabled());
   assert.equal(await page.locator('#budget-text').textContent(),'10,00 / 10 s');
   assert.deepEqual(errors,[],'JS errors '+width);assert.deepEqual(remote,[],'Offline application '+width);
   await page.close();
  }
 }finally{await browser.close();}
 console.log('PASS: local-file app at 320/390/820/1440px, actual audio, icons/logo/waveform, editing/undo, WAV download, hostile/invalid JSON, duration limit and no remote requests');
}
if(process.argv.includes('--browser'))browser().catch(error=>{console.error(error);process.exitCode=1;});
