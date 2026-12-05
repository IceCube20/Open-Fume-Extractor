'use strict';
const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict');
const {chromium}=require('playwright');
const root=path.resolve(__dirname,'../..'),source=fs.readFileSync(path.join(root,'OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src/WebStatus.inc.h'),'utf8');
const line=name=>source.split(/\r?\n/).find(s=>s.startsWith('function '+name+'('));
const helpers=source.slice(source.indexOf('function universalWoContext('),source.indexOf('function universalEntityControls('));
const controls=source.slice(source.indexOf('function universalEntityControls('),source.indexOf('function universalNumberPreview('));
assert(helpers.includes('async function universalWoSwitchToggle('));
const script=`let universalWoSwitchTarget={},universalWoSwitchPending={},universalWoSwitchContext={};
let uiLang='de';window.alerts=[];window.alert=m=>alerts.push(m);
const universalNormalizeDef=d=>d,universalDefsForModule=m=>m.defs;
const universalReadable=d=>d.meta.access!=='wo',universalWritable=d=>d.meta.access!=='ro';
const fixText=s=>s,escHtml=s=>String(s).replaceAll('&','&amp;').replaceAll('<','&lt;').replaceAll('"','&quot;');
const t=k=>k==='on'?'Ein':k==='off'?'Aus':k;
const set=(id,v)=>{let e=document.getElementById(id);if(e)e.textContent=v;};
const universalRawValue=(d,s)=>s?String(s.value_bool):'',universalEntityValue=(d,s)=>s?(s.value_bool?'Ein':'Aus'):'-';
const fieldBusy=()=>false,val=()=>{},universalSetMsg=()=>{};
${line('universalAccessMode')}
${line('universalEntityRef')}
${helpers}${controls}${line('universalUpdateEntity')}
window.posted=[];window.fetch=async(url,options)=>{posted.push({url,body:Object.fromEntries(options.body)});return new Promise(resolve=>window.resolveCommand=ok=>resolve({ok,text:async()=>ok?'OK':'write failed'}));};
window.draw=m=>{window.lastState={modules:[m]};universalRenderList(m,m.defs,'entities','','');m.defs.forEach(d=>universalUpdateEntity(m,d,{value_bool:false}));};
window.refresh=m=>{window.lastState={modules:[m]};m.defs.forEach(d=>universalUpdateEntity(m,d,{value_bool:false}));};`;
const css=source.match(/<style>([\s\S]*?)<\/style>/)[1];
const html=`<meta name="viewport" content="width=device-width,initial-scale=1"><style>${css}body{padding:10px;background:#15181d;color:#fff}#entities{max-width:600px}.universal-card{margin:0}</style><div class="module-card universal-card"><div id="entities" class="universal-entities-list"></div></div><script>${script}</script>`;
async function mount(page,m){await page.goto('about:blank');await page.setContent(html);await page.evaluate(m=>draw(m),m);}
const def=(id,role='',access='wo')=>({id,type:'switch',label:'Ausgang '+id,meta:{role,access,source:'profile'}});
function model(type){return {addr:type===7?80:96,type,uid:'device-'+type,fw:type===7?'1.0.79beta':'1.0.66beta',online:true,module_uptime_s:100,universal_descriptor_crc:123,
  output_status_valid:true,module_output_enabled:true,universal_command_targets_supported:true,
  universal_command_known_mask:(2**6+2**31)>>>0,universal_command_on_mask:(2**6+2**31)>>>0,
  defs:[def(26,'main_output_enable'),def(51),def(21,'','rw'),def(22,'','ro')]};}
(async()=>{
 const browser=await chromium.launch({headless:true,channel:process.platform==='win32'?'msedge':undefined});
 const errors=[];
 try{
  for(const width of [390,1440])for(const type of [7,8]){
   const page=await browser.newPage({viewport:{width,height:800}});page.on('pageerror',e=>errors.push(e.message));
   let m=model(type),id='#uni_ent_sw_'+m.addr+'_26',aux='#uni_ent_sw_'+m.addr+'_51';
   await mount(page,m);
   assert.equal(await page.textContent(id),'Ein');assert.equal(await page.textContent(aux),'Ein');
   assert.equal(await page.textContent('#uni_ent_val_'+m.addr+'_26'),'\u2014');
   assert.equal(await page.textContent('#uni_ent_sw_'+m.addr+'_21'),'Aus');
   assert.equal(await page.locator('#uni_ent_sw_'+m.addr+'_22').count(),0);
   const out=path.join(root,'tools/tests/build-checks/wo-targets-browser');fs.mkdirSync(out,{recursive:true});
   await page.screenshot({path:path.join(out,`${type}-${width}-known.png`)});
   // A new page has no browser-side target cache; module targets must survive.
   await mount(page,m);
   assert.equal(await page.textContent(id),'Ein');
   m.universal_command_on_mask=0;await page.evaluate(m=>refresh(m),m);assert.equal(await page.textContent(id),'Aus');
   await page.click(id);assert.equal(await page.textContent(id),'Ein');assert(await page.isDisabled(id));
   await page.evaluate(m=>refresh(m),m);assert.equal(await page.textContent(id),'Ein','old poll must not undo a pending command');
   assert.equal((await page.evaluate(()=>posted.at(-1))).body.value,'1');
   await page.evaluate(()=>resolveCommand(true));await page.waitForFunction(id=>!document.querySelector(id).disabled,id);
   m.universal_command_on_mask=2**6;await page.evaluate(m=>refresh(m),m);
   await page.click(id);await page.evaluate(()=>resolveCommand(false));
   await page.waitForFunction(()=>alerts.length===1);assert.equal(await page.textContent(id),'Ein');
   // Profile replacement and module restart must not reuse a target by address.
   m.universal_descriptor_crc++;m.universal_command_known_mask=0;m.universal_command_on_mask=0;
   await page.evaluate(m=>draw(m),m);assert.equal(await page.textContent(id),'\u2014');
   await page.click(id);assert.equal((await page.evaluate(()=>posted.at(-1))).body.value,'0','unknown first action must explicitly send Off');
   await page.evaluate(()=>resolveCommand(true));await page.waitForFunction(id=>!document.querySelector(id).disabled,id);
   m.module_uptime_s=1;await page.evaluate(m=>refresh(m),m);assert.equal(await page.textContent(id),'\u2014');
   m.online=false;await page.evaluate(m=>refresh(m),m);assert(await page.isDisabled(id));
   // Legacy firmware: only one aggregate main enable has a valid fallback.
   m=model(type);m.fw=type===7?'1.0.78beta':'1.0.65beta';m.universal_command_targets_supported=false;
   await mount(page,m);assert.equal(await page.textContent(id),'Ein');assert.equal(await page.textContent(aux),'\u2014');
   m.defs.push(def(27,'main_output_enable'));m.universal_descriptor_crc++;await page.evaluate(m=>draw(m),m);assert.equal(await page.textContent(id),'\u2014','aggregate target is ambiguous with two enables');
   m=model(type);m.universal_command_targets_supported=false;await mount(page,m);
   assert.equal(await page.textContent(id),'\u2014','new module must wait for its command bank after restart');
   assert.equal(await page.locator(id).evaluate(e=>getComputedStyle(e,'::after').left),'12px');
   await page.screenshot({path:path.join(out,`${type}-${width}-unknown.png`)});
   // A late command response must not mutate a replacement at the same address.
   m=model(type);await mount(page,m);await page.click(id);
   m.uid='replacement-'+type;m.universal_command_known_mask=0;m.universal_command_on_mask=0;
   await page.evaluate(m=>draw(m),m);assert.equal(await page.textContent(id),'\u2014');
   await page.evaluate(()=>resolveCommand(true));await page.waitForTimeout(20);
   assert.equal(await page.textContent(id),'\u2014');
   // After the bounded ACK grace period, the current module report wins.
   m=model(type);await mount(page,m);await page.click(id);
   await page.evaluate(()=>resolveCommand(true));await page.waitForFunction(id=>!document.querySelector(id).disabled,id);
   await page.evaluate(m=>{universalWoSwitchPending[m.addr+':26'].until=Date.now()-1;refresh(m);},m);
   assert.equal(await page.textContent(id),'Ein','expired pending state must yield to the module');
   assert(await page.locator(id).evaluate(e=>e.scrollWidth<=e.clientWidth+1));
   await page.screenshot({path:path.join(out,`${type}-${width}.png`)});await page.close();
  }
  assert.deepEqual(errors,[]);
  console.log('PASS: actual WO controls on Universal/Modbus, desktop/mobile, reload, bit31, live changes, pending/error races, unknown-safe Off, UID/profile/reboot/offline boundaries, legacy main fallback and unchanged RO/RW');
 }finally{await browser.close();}
})().catch(e=>{console.error(e);process.exitCode=1});
