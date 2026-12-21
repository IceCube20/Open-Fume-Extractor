'use strict';
const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict'),{chromium}=require('playwright');
const src=path.resolve(__dirname,'../../OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src');
const read=n=>fs.readFileSync(path.join(src,n),'utf8');
const raw=(file,tag)=>read(file).match(new RegExp('R"'+tag+'\\(([\\s\\S]*?)\\)'+tag+'"'))[1];
const source=read('WebStatus.inc.h'),usb=raw('WebUsbStorageUi.h','USBJS');
const typography=JSON.parse(read('WebTypography.h').match(/#define OFE_WEB_TYPOGRAPHY_STYLE ("[^\n]+?") OFE_WEB_FORM_STYLE/)[1]);
const macros={OFE_WEB_TYPOGRAPHY_STYLE:typography+raw('WebFormStyles.h','FORM')+raw('WebHeaderStyles.h','HEADER')+raw('WebTheme.h','THEME'),OFE_TRANSPORT_HEADER_HTML:raw('WebTransportIcons.h','ICON'),MASTER_MCU_MODEL:'MCU-P4'};
const parts=[...source.matchAll(/static const char html[12]\[\] PROGMEM = R"HTML\(([\s\S]*?)\)HTML";/g)].map(m=>m[1].replace(/\)HTML" (\w+) R"HTML\(/g,(_,name)=>{assert(name in macros,name);return macros[name]}));
const profiles={
  80:'profile=Imported RS232\nstation=Test\nbaud=9600\nframe=8N1\nprotocol=ASCII\nchecksum=NONE\nline_end=CR\nentity.1.name=Ready\nentity.1.type=binary\nentity.1.access=ro\nentity.1.poll=Q\nentity.1.match=R{value}\n',
  96:'profile=Imported Modbus\nstation=Test\nbaud=9600\nframe=8N1\nprotocol=MODBUS_RTU\nchecksum=CRC16_MODBUS_LE\nline_end=NONE\nslave=1\nentity.1.name=Ready\nentity.1.type=number\nentity.1.access=ro\nentity.1.func=3\nentity.1.reg=0\n'
};
const out=path.join(__dirname,'build-checks/web-language-profiles');fs.mkdirSync(out,{recursive:true});
(async()=>{
 const browser=await chromium.launch({headless:true,channel:'msedge'});
 try{for(const width of [390,1440])for(const initialLanguage of ['de','en'])for(const usbEnabled of [false,true]){
  let language=initialLanguage,failLanguage=false;
  const errors=[],alerts=[],posts=[],page=await browser.newPage({viewport:{width,height:1050}});
  page.on('pageerror',e=>errors.push(e.message));page.on('dialog',d=>{alerts.push(d.message());void d.accept()});
  await page.addInitScript(()=>{window.setInterval=()=>0});
  await page.route('http://ofe.test/**',async route=>{
   const request=route.request(),url=new URL(request.url()),p=url.pathname;
   if(request.method()==='POST')posts.push(p);
   if(p==='/')return route.fulfill({contentType:'text/html',body:parts[0]+`<script>document.documentElement.lang='${language}'</script>`+(usbEnabled?'<script defer src="/usb/ui.js"></script>':'')+raw('WebShell.inc.h','JS')+raw('WebTransportIcons.h','ICONS')+raw('WebAutomationSignals.h','HTML')+parts[1]});
   if(p==='/usb/ui.js')return route.fulfill({contentType:'application/javascript',body:usb});
   if(p==='/language/set'){if(failLanguage)return route.fulfill({status:507,body:'failed to persist language'});language=url.searchParams.get('lang');return route.fulfill({body:'ok'})}
   if(p==='/universal/profile/read')return route.fulfill({body:profiles[url.searchParams.get('addr')]||''});
   if(p==='/state'){
    const snapshot={ui_lang:language,developer_mode:true,master_fw:'2.1.92RC',modules:[{addr:80,type:7,caps:65536,uid:'u',label:'Universal RS232',online:true},{addr:96,type:8,caps:65536,uid:'m',label:'Modbus RTU',online:true}],jbc:{},output_module:{}};
    await new Promise(resolve=>setTimeout(resolve,150));return route.fulfill({contentType:'application/json',body:JSON.stringify(snapshot)});
   }
   const data=p==='/usb/status'?{phase:'idle',detected:false,mounted:false,generation:1,drive:0,drive_instance:1,drives:[],files:[],directories:[]}:{modules:[],items:[]};
   return route.fulfill({contentType:'application/json',body:JSON.stringify(data)});
  });
  await page.goto('http://ofe.test/');
  await page.waitForFunction(()=>document.querySelectorAll('#details .module-card').length===2);
  assert.equal(await page.evaluate(()=>uiLang),language);
  assert.equal(await page.locator('#lang_sel').inputValue(),language);
  for(const mode of ['light','dark']){
   await page.selectOption('#ofe_theme',mode);
   assert.equal(await page.locator('#ofe_theme').getAttribute('data-no-dirty'),'1');
   assert.equal(await page.locator('#ofe_theme').evaluate(e=>e.classList.contains('is-dirty')),false);
  }
  const other=language==='en'?'de':'en';
  const pendingState=page.waitForRequest(r=>new URL(r.url()).pathname==='/state');
  await page.evaluate(()=>{void load()});await pendingState;
  await page.selectOption('#lang_sel',other);await page.waitForFunction(l=>document.documentElement.lang===l&&!languageSaving,other);
  await page.waitForTimeout(300);assert.equal(await page.evaluate(()=>uiLang),other,'Older in-flight state cannot undo language change');
  if(usbEnabled){
   await page.waitForFunction(()=>document.querySelector('.ofe-usb-action'));
   assert((await page.locator('.ofe-usb-action').allTextContents()).every(s=>other==='en'?!/speichern|laden/.test(s):!/Save|Load/.test(s)));
   assert.equal(await page.locator('label[for="usb-search"]').textContent(),other==='en'?'Search':'Suche');
  }
  await page.reload();await page.waitForFunction(()=>document.querySelectorAll('#details .module-card').length===2);
  assert.equal(await page.locator('#lang_sel').inputValue(),other,'Stored language survives reload');
  if(usbEnabled)assert((await page.locator('.ofe-usb-action').allTextContents()).every(s=>other==='en'?!/speichern|laden/.test(s):!/Save|Load/.test(s)),'Expert USB/SD actions use selected language');
  failLanguage=true;await page.evaluate(l=>setLang(l),initialLanguage);assert.equal(await page.locator('#lang_sel').inputValue(),other);assert(alerts.some(s=>s.includes('failed to persist')));failLanguage=false;
  for(const [addr,kind,prefix] of [[80,'universal','upb'],[96,'modbus','mb']]){
   await page.evaluate(({addr,kind})=>kind==='modbus'?modbusBuilderOpen(addr):universalProtocolBuilderOpen(addr),{addr,kind});
   await page.waitForFunction(id=>!!document.getElementById(id),prefix+(kind==='modbus'?'_builder_':'_editor_')+addr);
   await page.waitForTimeout(150);
   await page.locator('#'+prefix+'_file_'+addr).setInputFiles({name:'device.ofeprofile',mimeType:'text/plain',buffer:Buffer.from(profiles[addr])});
   await page.waitForFunction(id=>document.getElementById(id).textContent.includes('device.ofeprofile'),prefix+'_msg_'+addr);
   assert.equal(await page.locator('#uni_profile_text_'+addr).inputValue(),profiles[addr]);
   assert.equal(await page.locator('#'+prefix+'_'+(kind==='modbus'?'builder_':'editor_')+addr).getAttribute('data-builder-dirty'),'1');
   assert.equal(posts.filter(p=>p==='/universal/profile').length,0,'Import never writes module');
   const before=await page.locator('#uni_profile_text_'+addr).inputValue();
   await page.evaluate(async({addr,kind})=>{
    await profileBuilderImport(addr,new File(['x'.repeat(8193)],'large.ofeprofile'),kind);
    await profileBuilderImport(addr,new File(['{broken'],'broken.json'),kind);
    await profileBuilderImport(addr,new File(['protocol='+ (kind==='modbus'?'ASCII':'MODBUS_RTU')],'wrong.ofeprofile'),kind);
   },{addr,kind});
   assert.equal(await page.locator('#uni_profile_text_'+addr).inputValue(),before,'Rejected imports preserve editor');
   if(usbEnabled){
    await page.evaluate(({addr,text})=>{window.ofeUsbPick=async options=>{window.pickOptions=options;return new File([text],'storage.ofeprofile')}} ,{addr,text:profiles[addr]});
    const importButton=page.locator('#'+prefix+'_import_'+addr+' + .ofe-usb-action');
    await importButton.click();await page.waitForFunction(id=>document.getElementById(id).textContent.includes('storage.ofeprofile'),prefix+'_msg_'+addr);
    assert.equal(await page.evaluate(()=>pickOptions.maxBytes),8192);
    await page.evaluate(async({addr,kind})=>{window.ofeUsbPick=async()=>null;await profileBuilderImportUsb(addr,kind)}, {addr,kind});
    assert.equal(await page.locator('#uni_profile_text_'+addr).inputValue(),before,'Cancelled selection preserves editor');
   }
   assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth),'No horizontal overflow');
   await page.locator('.mb-modal-window').screenshot({path:path.join(out,`${usbEnabled?'p4':'s3'}-${other}-${width}-${kind}.png`)});
   await page.evaluate(kind=>kind==='modbus'?modbusBuilderClose(true):universalProtocolBuilderClose(true),kind);
  }
  assert.deepEqual(errors,[]);await page.close();
 }
 console.log('PASS: real status/USB/theme/editor scripts, DE/EN persistence and failures, clean theme selection, browser and USB/SD imports, cancellation, invalid/oversized/wrong-protocol rejection without module writes, S3/P4 mobile/desktop');
 }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
