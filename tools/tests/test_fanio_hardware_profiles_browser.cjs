'use strict';
const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict'),{chromium}=require('playwright');
const root=path.resolve(__dirname,'../..'),src=path.join(root,'OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src');
const status=fs.readFileSync(path.join(src,'WebStatus.inc.h'),'utf8');
const code=status.slice(status.indexOf('function fanIoMainConfigured('),status.indexOf('function renderDetails(d)'));
const css=status.match(/<style>([\s\S]*?)<\/style>/)[1],out=path.join(__dirname,'build-checks/fanio-profiles');
fs.mkdirSync(out,{recursive:true});
(async()=>{
 const browser=await chromium.launch({headless:true,channel:'msedge'});
 try{for(const width of [390,1440])for(const type of [2,3]){
  const page=await browser.newPage({viewport:{width,height:900}}),errors=[],posts=[];
  page.on('pageerror',e=>errors.push(e.message));
  await page.route('http://ofe.test/**',route=>{if(route.request().method()==='POST')posts.push(route.request().url());return route.fulfill({body:'OK'})});
  await page.goto('http://ofe.test/');
  await page.setContent('<meta name="viewport" content="width=device-width,initial-scale=1"><style>body{font-family:Arial}'+css+'</style><main></main>');
  await page.addScriptTag({content:`var uiLang='de',detailsSig='',routingSig='',universalDescriptorCache={};
    const t=k=>k,mn=m=>m.label,hx=a=>'0x'+a.toString(16),escHtml=v=>String(v).replaceAll('&','&amp;').replaceAll('<','&lt;').replaceAll('"','&quot;'),escAttr=escHtml;
    const fanIoDescriptorHeader=(m,k,d)=>new RegExp('^'+k+'=(.*)$','m').exec(m.universal_descriptor)?.[1]??d;
    const universalDefsForModule=()=>[];async function load(){}
    window.lastState={modules:[{addr:32,uid:'destination',label:'Fan/IO',type:${type},universal_descriptor:'fan_enabled=0\\nled_schema=1\\nled_pin=255\\nled_effect_max=11\\nled_channel_brightness=1'}]};
    ${code}
    fanIoEditorOpen(32);`});
  await page.evaluate(()=>{
    const d=fanIoEditorDraft;d.inputs[0]={enabled:true,wasEnabled:false,name:'Taster',pin:32,activeLow:true,pull:'up'};
    d.outputs[0]={enabled:true,wasEnabled:false,name:'Alarm',pin:23,activeLow:false,pull:'none'};
    Object.assign(d.fan,{enabled:true,name:'Luefter',outputMode:2,enablePin:27,pwmPin:14,tachoPin:34,ppr:2,minPower:17,maxPower:88,pwmFrequencyHz:25000,pwmFrequencyUnit:'khz'});
    if(d.pro)Object.assign(d.filter,{mode:3,sensor:1,pinA:33,pinB:-1,lifetime:5000});
    Object.assign(d.leds,{pin:13,count:16,model:1,brightness:25});
    Object.assign(d.leds.channels[0],{enabled:true,first:2,count:4,name:'Bereit',r:240,g:240,b:240,w:0,effect:11,period_ms:1800,brightness:37});
    fanIoEditorRender();
  });
  const [download]=await Promise.all([page.waitForEvent('download'),page.click('#fanio_editor_export')]);
  const profile=JSON.parse(fs.readFileSync(await download.path(),'utf8'));
  assert.equal(profile.schema,2);
  assert.equal(profile.module_type,type===3?'FAN_IO_PRO':'FAN_IO');
  assert.equal(profile.configuration.fan.pwmFrequencyHz,25000);
  assert.equal(profile.configuration.leds.channels.length,32);
  assert(!('uid' in profile)&&!('addr' in profile)&&!('wasEnabled' in profile.configuration.inputs[0]));
  assert(!('maxEffect' in profile.configuration.leds));
  await page.evaluate(()=>{fanIoEditorOpen(32);fanIoEditorDraft.inputs[1].enabled=true;fanIoEditorDraft.inputs[1].wasEnabled=true});
  await page.locator('#fanio_editor_import').setInputFiles({name:download.suggestedFilename(),mimeType:'application/json',buffer:Buffer.from(JSON.stringify(profile))});
  await page.waitForFunction(()=>document.getElementById('fanio_editor_message').textContent.startsWith('Importiert.'));
  const imported=await page.evaluate(()=>fanIoEditorDraft);
  assert.equal(imported.addr,32);assert.equal(imported.uid,'destination');
  assert.equal(imported.fan.minPower,17);assert.equal(imported.outputs[0].pin,23);
  assert.equal(imported.inputs[1].enabled,false);assert.equal(imported.inputs[1].wasEnabled,true,'existing target channel must still be explicitly disabled at commit');
  assert.equal(imported.leds.channels[0].effect,11);
  assert.equal(imported.leds.channels[0].brightness,37);
  if(type===3)assert.equal(imported.filter.lifetime,5000);
  assert.equal(posts.length,0,'import only stages the editor, never writes hardware');
  await page.evaluate(async p=>{const before=fanIoEditorDraft,save=document.getElementById('fanio_editor_save');save.disabled=true;await fanIoEditorImportFile(new File([JSON.stringify(p)],'busy.json'));save.disabled=false;if(fanIoEditorDraft!==before)throw Error('import changed active save draft')},profile);
  for(const mutate of [
    p=>p.schema=99,p=>p.module_type=type===3?'FAN_IO':'FAN_IO_PRO',
    p=>p.configuration.outputs[0].pin=4,p=>p.configuration.outputs[0].pin=13,
    p=>p.configuration.inputs[0].enabled=1,p=>p.configuration.inputs.pop(),
    p=>p.configuration.leds.channels[0].effect=99,p=>p.configuration.leds.channels[0].name='Bad\nName',
    p=>p.configuration.fan.minPower=99,
    p=>p.configuration.leds.channels[0].brightness=101,
    p=>p.configuration.leds.channels[0].brightness='50',
    p=>delete p.configuration.leds.channels[0].brightness
  ]){
    const invalid=structuredClone(profile);mutate(invalid);
    const unchanged=await page.evaluate(async p=>{const before=fanIoEditorDraft;await fanIoEditorImportFile(new File([JSON.stringify(p)],'bad.json'));return before===fanIoEditorDraft},invalid);
    assert(unchanged);assert(await page.locator('#fanio_editor_message').evaluate(e=>e.classList.contains('is-error')));
  }
  await page.evaluate(async()=>{const before=fanIoEditorDraft;await fanIoEditorImportFile({size:65537,text:()=>{throw Error('must not read oversized file')}});if(before!==fanIoEditorDraft)throw Error('oversize changed draft')});
  await page.evaluate(async p=>{
    const legacy=structuredClone(p);legacy.schema=1;legacy.configuration.leds.channels.forEach(c=>delete c.brightness);
    await fanIoEditorImportFile(new File([JSON.stringify(legacy)],'legacy.json'));
    if(fanIoEditorDraft.leds.channels.some(c=>c.brightness!==100))throw Error('legacy brightness must default to 100 percent');
    const target={...fanIoEditorDraft,leds:{...fanIoEditorDraft.leds,channelBrightness:false}};
    let rejected=false;try{fanIoEditorDecodeProfile(p,target)}catch(e){rejected=true}
    if(!rejected)throw Error('unsupported dimming was silently discarded');
    await fanIoEditorImportFile(new File([JSON.stringify(p)],'new.json'));
  },profile);
  await page.evaluate(async p=>{
    window.ofeUsbSave=async(blob,name)=>{window.usbSaved={name,profile:JSON.parse(await blob.text())};return true};
    await fanIoEditorExport(true);
    window.ofeUsbPick=async()=>new File([JSON.stringify(p)],'usb.json');
    await fanIoEditorImportUsb();
  },profile);
  assert.deepEqual((await page.evaluate(()=>usbSaved)).profile,profile);
  assert.equal(posts.length,0);
  // A late file read cannot overwrite a different editor instance.
  await page.evaluate(()=>{
    window.pendingImport=fanIoEditorImportFile({size:20,text:()=>new Promise(resolve=>window.finishImport=resolve)});
    fanIoEditorOpen(32);window.newDraft=fanIoEditorDraft;
  });
  await page.evaluate(async p=>{finishImport(JSON.stringify(p));await pendingImport;if(fanIoEditorDraft!==newDraft)throw Error('late import replaced new editor')},profile);
  await page.evaluate(()=>fanIoEditorOpen(32));
  assert.match(await page.locator('.fanio-editor-head small').textContent(),/Sensoren und LEDs/);
  await page.evaluate(()=>{uiLang='en';fanIoEditorOpen(32)});
  assert.match(await page.locator('.fanio-editor-head small').textContent(),/sensors and LEDs/);
  assert.equal(await page.locator('#fanio_editor_scroll').evaluate(e=>e.scrollWidth>e.clientWidth+1),false);
  const close=await page.locator('.fanio-editor-close').boundingBox();assert(close.x>=0&&close.x+close.width<=width+1&&close.y>=0);
  await page.screenshot({path:path.join(out,`editor-${type}-${width}.png`)});
  assert.deepEqual(errors,[]);await page.close();
 }
 console.log('PASS: actual Fan/IO and Pro hardware-file round trips, GPIO/alias/fan/filter/LED settings, typed validation, no implicit writes, destination identity, USB hooks, stale reads and mobile/desktop layout');
 }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
