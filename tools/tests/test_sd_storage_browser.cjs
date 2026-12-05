const fs=require('node:fs'),path=require('node:path'),os=require('node:os'),assert=require('node:assert/strict'),{chromium}=require('playwright');
const boards=['P4','P4_POE'],NONE=4294967295;
const out=process.env.OFE_SD_UI_SCREENSHOTS||path.join(os.tmpdir(),'ofe-sd-storage-ui');
fs.mkdirSync(out,{recursive:true});
(async()=>{
 const browser=await chromium.launch({headless:true,executablePath:process.env.OFE_BROWSER_EXECUTABLE});
 try{for(const board of boards)for(const lang of ['de','en'])for(const width of [320,1440]){
  // Both P4 builds consume this canonical UI through source generation.
  const src=path.resolve(__dirname,'../../OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src');
  const header=fs.readFileSync(path.join(src,'WebUsbStorageUi.h'),'utf8'),ui=header.match(/R"USBJS\(([\s\S]*?)\)USBJS"/)[1];
  const css=['WebShell.inc.h','WebFormStyles.h'].map(f=>fs.readFileSync(path.join(src,f),'utf8').match(/<style>([\s\S]*?)<\/style>/)[1]).join('\n');
  assert(fs.readFileSync(path.join(src,'WebUsbStorage.inc.h'),'utf8').includes('web_shell_begin(html, "USB / SD"'));
  const sdPath=ui.match(/ sd:'([^']+)'/)[1],usbPath=ui.match(/ usb:'([^']+)'/)[1],de=lang==='de';
  const page=await browser.newPage({viewport:{width,height:900}}),errors=[],posts=[],anchors=[];
  const state={generation:10,phase:'idle',token:0,message:'',drive_limit:4,drive_limit_reached:false,chunk_limit:8192,upload_chunk_limit:65536,
   drives:Array.from({length:5},(_,index)=>({index,instance:101+index,kind:index===4?'sd':'usb',connected:true,volume_name:'Shared volume',capacity_bytes:17179869184})),
   directories:[{index:0,path:''},{index:1,path:'Folder'}],files:[{index:0,name:'same.bin',path:'same.bin',size:4},{index:1,name:'nested.txt',path:'Folder/nested.txt',size:4}]};
  delete state.drives[0].kind;
  let pending=null,switchError='',ejectError=false,write=null,managementResult='OK',operation=0;
  let rejections=[],afterRejection=null,acceptedIdle=false,statusRequests=0,lastSwitchStatus=0,expectedWrite=Buffer.from('test');
  function activate(index,mounted=true){
   state.drive=index;state.drive_instance=state.drives.find(d=>d.index===index)?.instance||0;
   state.mounted=index!==NONE&&mounted;state.detected=index!==NONE;state.phase='idle';state.message='';state.token=0;state.generation++;
   for(const d of state.drives){d.selected=d.index===index;d.mounted=d.selected&&state.mounted;}
  }
  activate(0);
  page.on('pageerror',e=>errors.push(e.message));page.on('dialog',d=>d.accept());
  await page.exposeFunction('recordAnchor',href=>anchors.push(href));
  await page.route('http://ofe.test/**',async route=>{
   const req=route.request(),u=new URL(req.url()),p=new URLSearchParams(req.postData()||''),json=j=>route.fulfill({contentType:'application/json',body:JSON.stringify(j)});
   if(req.method()==='POST')posts.push({path:u.pathname,params:Object.fromEntries(p)});
   if(u.pathname==='/usb/status'){
    statusRequests++;
    if(pending&&!--pending.ticks){const index=pending.index;pending=null;activate(index,!switchError);if(switchError){state.drives[index].connected=false;activate(NONE);state.phase='error';state.message=switchError;switchError='';}}
    return json(state);
   }
   if(u.pathname==='/usb/drive'){
    assert(statusRequests>lastSwitchStatus,'Every selection attempt needs fresh status');lastSwitchStatus=statusRequests;
    assert.deepEqual([...p.keys()].sort(),['generation','index','instance']);assert.equal(Number(p.get('generation')),state.generation);
    const d=state.drives.find(d=>d.connected&&d.index===Number(p.get('index'))&&d.instance===Number(p.get('instance')));assert(d);
    if(rejections.length){
     const failure=rejections.shift();afterRejection?.();
     if(failure==='network')return route.abort('timedout');
     return route.fulfill({status:failure.status||409,contentType:'application/json',body:failure.body||JSON.stringify({ok:false,code:failure.code,error:'Drive selection rejected'})});
    }
    pending={index:d.index,ticks:2};state.phase=acceptedIdle?'idle':'queued';return json({ok:true});
   }
   if(['/usb/command','/usb/manage','/usb/write/begin'].includes(u.pathname)){
    assert.equal(Number(p.get('drive')),state.drive);assert.equal(Number(p.get('drive_instance')),state.drive_instance);assert.equal(Number(p.get('generation')),state.generation);assert(state.mounted);
   }
   if(u.pathname==='/usb/command'){
    if(p.get('action')==='read'){state.token=71;state.phase='ready';}
    if(p.get('action')==='refresh')state.generation++;
    if(p.get('action')==='eject'){state.mounted=false;state.drives.find(d=>d.index===state.drive).mounted=false;state.generation++;if(ejectError){state.phase='error';state.message='SD unmount failed; do not remove card';}}
    return json({ok:true});
   }
   if(u.pathname==='/usb/manage'){state.completed_operation=++operation;state.result=managementResult;state.generation++;return json({ok:true,operation});}
   if(u.pathname==='/usb/write/begin'){write={...Object.fromEntries(p),received:0,chunks:[]};state.token=72;state.phase='receiving';return json({token:72});}
   if(u.pathname==='/usb/write/chunk'){
    assert.equal(u.searchParams.get('token'),'72');assert.equal(Number(u.searchParams.get('offset')),write.received);
    const data=await new Request(req.url(),{method:'POST',headers:req.headers(),body:req.postDataBuffer()}).formData(),bytes=Buffer.from(await data.get('chunk').arrayBuffer());
    const limit=state.upload_chunk_limit||8192;assert.equal(bytes.length,Math.min(limit,Number(write.size)-write.received));
    write.chunks.push(bytes);write.received+=bytes.length;return json({ok:true});
   }
   if(u.pathname==='/usb/write/commit'){assert.deepEqual([...p.keys()],['token']);assert.equal(p.get('token'),'72');assert.deepEqual(Buffer.concat(write.chunks),expectedWrite);state.token=0;state.phase='idle';state.generation++;return json({ok:true});}
   if(u.pathname==='/usb/file'){assert.equal(u.searchParams.get('token'),'71');return route.fulfill({contentType:'application/octet-stream',body:'test'});}
   if(u.pathname==='/usb/release'){assert.deepEqual([...p.keys()],['token']);assert.equal(p.get('token'),'71');state.token=0;state.phase='idle';return json({ok:true});}
   return route.fulfill({contentType:'text/html',body:'<html></html>'});
  });
  async function mount(picker=false){
   await page.goto('http://ofe.test/usb');
   await page.setContent(`<style>:root{--ofe-font-ui:Arial,sans-serif}${css}</style><header><nav class="nav"></nav><select id="lang_sel"><option value="${lang}">${lang}</option></select></header><main>${picker?'<input id="master_fw_file" type="file" accept=".bin">':'<section class="panel" id="usb-storage" data-usb-purpose="browser"></section>'}</main>`);
   await page.evaluate(()=>{HTMLAnchorElement.prototype.click=function(){void window.recordAnchor(this.getAttribute('href'));};});
   await page.addScriptTag({content:ui});
   if(!picker)await page.waitForFunction(()=>document.querySelectorAll('#usb-drive option').length===6);
  }
  const drive=page.locator('#usb-drive'),root=page.locator('.usb-directory[data-directory=""]'),feedback=page.locator('#usb-status');
  const button=name=>page.getByRole('button',{name,exact:true}),dialog=page.locator('#usb-dialog');
  const option=index=>drive.locator(`option[value='${JSON.stringify([index,state.drives[index].instance])}']`);
  const switches=()=>posts.filter(p=>p.path==='/usb/drive').length;
  async function sync(){const response=page.waitForResponse('http://ofe.test/usb/status');await page.evaluate(()=>document.dispatchEvent(new Event('visibilitychange')));await response;await page.waitForTimeout(40);}
  async function settled(){await page.waitForFunction(()=>document.querySelector('.usb-progress').hidden&&!document.querySelector('#usb-drive').disabled);}
  async function choose(index){await drive.selectOption(JSON.stringify([index,state.drives[index].instance]));await settled();}
  async function cancel(){await dialog.getByRole('button',{name:de?'Abbrechen':'Cancel',exact:true}).click();}
  await mount();
  assert.equal(await page.locator('.usb-heading h2').textContent(),'USB / SD');
  assert.equal(await page.locator('a[href="/usb"]').textContent(),'USB / SD');
  assert.equal(await page.locator('label[for="usb-drive"]').textContent(),de?'Laufwerk':'Drive');
  assert.equal(await drive.locator('option:not([value=""])').count(),5);
  assert((await option(4).textContent()).includes('Shared volume \u00b7 SD \u00b7 16 GiB'));
  assert(!(await option(4).textContent()).includes(de?'Anschluss 5':'Slot 5'));
  for(const index of [1,2,3,0]){await choose(index);assert.equal(state.drive,index);assert.equal(await page.locator('.usb-drive path').getAttribute('d'),usbPath);}
  await choose(4);assert.equal(state.drive,4);assert.equal(await page.locator('.usb-drive path').getAttribute('d'),sdPath);
  assert.equal(await root.locator('.usb-name>svg path').getAttribute('d'),sdPath);
  // Only explicitly rejected transient selections may retry; every attempt is identity-bound.
  for(const code of ['BUSY','STALE']){
   const before=switches(),generation=state.generation;rejections=[{code}];
   afterRejection=()=>{if(code==='STALE')state.generation++;};acceptedIdle=true;
   await choose(0);assert.equal(state.drive,0);assert.equal(switches()-before,2);assert.equal(await feedback.getAttribute('data-error'),'false');
   assert.deepEqual(posts.filter(p=>p.path==='/usb/drive').slice(-2).map(p=>Number(p.params.generation)),[generation,generation+(code==='STALE'?1:0)]);
   afterRejection=null;acceptedIdle=false;await choose(4);
  }
  const beforeThree=switches();rejections=[{code:'BUSY'},{code:'STALE'}];
  afterRejection=()=>{if(!rejections.length)state.generation++;};await choose(0);assert.equal(switches()-beforeThree,3);afterRejection=null;await choose(4);
  for(const failure of [
   {code:'BUSY',attempts:3,text:de?'besch\u00e4ftigt':'busy'},
   ...['CHANGED','DISCONNECTED','INVALID_SELECTION','UPDATE_BUSY'].map(code=>({code,attempts:1,text:({CHANGED:de?'ge\u00e4ndert':'changed',DISCONNECTED:de?'getrennt':'disconnected',INVALID_SELECTION:de?'Ung\u00fcltige':'Invalid',UPDATE_BUSY:de?'Firmware-Update':'Firmware update'})[code]})),
   {code:'BUSY',status:503,attempts:1,text:de?'besch\u00e4ftigt':'busy'},
   {body:JSON.stringify({ok:false,code:'OTHER',error:'Keep generic error'}),attempts:1,text:'Keep generic error'},
   {body:JSON.stringify({code:'BUSY',error:'Not explicitly rejected'}),attempts:1,text:de?'besch\u00e4ftigt':'busy'},
   {body:'Legacy drive error',attempts:1,text:'Legacy drive error'},
   {network:true,attempts:1,text:'Failed to fetch'}
  ]){
   const before=switches();rejections=Array.from({length:failure.attempts},()=>failure.network?'network':failure);
   await choose(0);assert.equal(state.drive,4);assert.equal(switches()-before,failure.attempts);
   assert.equal(await feedback.getAttribute('data-error'),'true');assert((await feedback.textContent()).includes(failure.text));
   assert(!rejections.length);
  }
  for(const change of ['target-instance','target-disconnect','source-instance','source-drive','busy-generation','token','queued','reading','writing','receiving','ready']){
   const before=switches(),beforeOther=posts.filter(p=>p.path!=='/usb/drive').length;
   rejections=[{code:change==='busy-generation'?'BUSY':'STALE'}];
   afterRejection=()=>{
    if(change==='target-instance')state.drives[0].instance++;
    else if(change==='target-disconnect')state.drives[0].connected=false;
    else if(change==='source-instance'){state.drives[4].instance++;activate(4);}
    else if(change==='source-drive')activate(1);
    else if(change==='busy-generation')state.generation++;
    else if(change==='token')state.token=999;
    else state.phase=change;
   };
   await drive.selectOption(JSON.stringify([0,state.drives[0].instance]));
   await page.waitForFunction(()=>document.querySelector('.usb-progress').hidden);await page.waitForTimeout(250);
   assert.equal(switches()-before,1,change);assert.equal(posts.filter(p=>p.path!=='/usb/drive').length,beforeOther,'No writes, cancellation or retargeting');
   if(change==='token')assert.equal(state.token,999);
   afterRejection=null;state.drives[0].connected=true;activate(4);await sync();await settled();
  }
  await page.locator('.usb-row[title="same.bin"]').click();
  const identity=[state.drive,state.drive_instance,state.generation],beforeLabels=switches();
  for(const [field,value] of [['volume_name','<img src=x onerror="window.injected=true">'],['volume_name',''],['label','B\u00fcro & SD'],['label',''],['name','Card reader']]){
   state.drives[4][field]=value;await sync();
   const label=state.drives[4].volume_name||state.drives[4].label||state.drives[4].name||(de?'SD-Karte':'SD card');
   assert.equal(await root.locator('.usb-path').textContent(),label);
   assert((await option(4).textContent()).startsWith(label+' \u00b7 SD'));
   assert.equal(await page.locator('#usb-selected').textContent(),'same.bin');assert.deepEqual([state.drive,state.drive_instance,state.generation],identity);
   assert.equal(await root.locator('img').count(),0);assert.equal(await page.evaluate(()=>!!window.injected),false);assert.equal(switches(),beforeLabels);
  }
  state.drive_limit_reached=true;await sync();assert((await page.locator('#usb-count').textContent()).endsWith(de?'Laufwerkslimit 4 erreicht.':'drive limit 4 reached.'));
  state.drive_limit_reached=false;await sync();
  await button(de?'Herunterladen':'Download').click();await page.waitForFunction(()=>document.querySelector('.usb-progress').hidden);
  assert.equal(anchors.at(-1),'/usb/file?token=71');assert(await drive.isDisabled());
  state.token=0;state.phase='idle';await sync();await settled();
  await page.evaluate(()=>{void window.ofeUsbSave(new Blob(['test']),'sd.txt').then(r=>window.saved=r);});
  await dialog.waitFor();assert.equal(await dialog.locator('h3').textContent(),de?'Auf USB / SD speichern':'Save to USB / SD');
  await dialog.getByRole('button',{name:de?'Speichern':'Save',exact:true}).click();await page.waitForFunction(()=>window.saved===true);await settled();
  assert.equal(write.drive,'4');assert.equal(write.drive_instance,String(state.drives[4].instance));assert.equal(write.directory,'0');
  for(const limit of [65536,undefined]){
   state.upload_chunk_limit=limit;await sync();expectedWrite=Buffer.alloc(65573);for(let i=0;i<expectedWrite.length;i++)expectedWrite[i]=(i*31+(i>>>8))&255;
   await page.evaluate(n=>{const data=new Uint8Array(n);for(let i=0;i<n;i++)data[i]=(i*31+(i>>>8))&255;window.chunkSaved=null;void window.ofeUsbSave(new Blob([data]),'chunks.dat').then(r=>window.chunkSaved=r);},expectedWrite.length);
   await dialog.waitFor();await dialog.getByRole('button',{name:de?'Speichern':'Save',exact:true}).click();await page.waitForFunction(()=>window.chunkSaved===true);await settled();
   assert.equal(write.chunks.length,Math.ceil(expectedWrite.length/(limit||8192)));assert.equal(write.drive,'4');
  }
  state.upload_chunk_limit=65536;expectedWrite=Buffer.from('test');await sync();
  // An SD reconnect invalidates an already-open save dialog before any write.
  const beforeWrites=posts.filter(p=>p.path==='/usb/write/begin').length;
  await page.evaluate(()=>{void window.ofeUsbSave(new Blob(['test']),'stale.txt').then(r=>window.staleSaved=r);});await dialog.waitFor();
  state.drives[4].instance++;activate(4);await sync();await dialog.getByRole('button',{name:de?'Speichern':'Save',exact:true}).click();
  assert(await dialog.isVisible());assert(!(await dialog.locator('.usb-dialog-error').textContent()).includes('USB'));await cancel();await page.waitForFunction(()=>window.staleSaved===false);
  assert.equal(posts.filter(p=>p.path==='/usb/write/begin').length,beforeWrites);
  managementResult='DISCONNECTED';await button(de?'Neuer Ordner':'New folder').click();await dialog.locator('#usb-new-name').fill('New');
  await dialog.getByRole('button',{name:de?'Anlegen':'Create',exact:true}).click();await settled();assert((await feedback.textContent()).includes(de?'Laufwerk getrennt':'Drive disconnected'));
  managementResult='OK';
  ejectError=true;await button(de?'Auswerfen':'Eject').click();await settled();
  assert.equal(await feedback.getAttribute('data-error'),'true');assert((await feedback.textContent()).includes(de?'Karte nicht entfernen':'do not remove card'));
  assert(!(await feedback.textContent()).includes(de?'kann entfernt werden':'can be removed'));
  ejectError=false;await choose(4);
  await button(de?'Auswerfen':'Eject').click();await settled();assert(state.drives[4].connected);assert(!state.mounted);assert.equal(state.drive,4);
  assert.equal(await drive.inputValue(),'');assert((await feedback.textContent()).includes(de?'Laufwerk kann entfernt werden':'Drive can be removed'));assert.equal(await page.locator('.usb-row').count(),0);
  const afterEject=switches();await sync();assert.equal(switches(),afterEject);await choose(4);assert(state.mounted);
  // A stale index-4 option must never select a replacement card instance.
  const oldOption=JSON.stringify([4,state.drives[4].instance]),beforeStale=switches();state.drives[4].instance++;
  await drive.selectOption(oldOption);await settled();assert.equal(switches(),beforeStale);await choose(0);
  switchError='SD mount failed; card was NOT formatted';await choose(4);
  assert.equal(await feedback.getAttribute('data-error'),'true');assert((await feedback.textContent()).includes(de?'NICHT formatiert':'NOT formatted'));
  assert(!(await feedback.textContent()).includes('USB'));
  state.drives[4].connected=true;state.drives[4].instance++;await sync();await choose(4);
  state.phase='error';state.message='SD card disconnected; select a drive';state.mounted=false;state.drives[4].mounted=false;await sync();
  assert.equal(await feedback.textContent(),de?'SD-Karte getrennt; Laufwerk ausw\u00e4hlen':'SD card disconnected; select a drive');
  await choose(4);assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
  await page.screenshot({path:path.join(out,`${board}-${lang}-${width}.png`),fullPage:true});
  // No kind metadata still retains legacy USB naming; no medium is generic.
  state.drives[0].volume_name='';await choose(0);assert.equal(await root.locator('.usb-path').textContent(),'USB 1');
  for(const d of state.drives)d.connected=false;activate(NONE);state.message='No storage medium';await sync();
  assert.equal(await feedback.textContent(),de?'Kein Speichermedium':'No storage medium');assert.equal(await page.locator('.usb-empty').textContent(),de?'Kein Speichermedium':'No storage medium');
  for(const d of state.drives)d.connected=true;activate(4);
  await mount(true);
  await button(de?'Von USB / SD installieren':'Install from USB / SD').click();
  const picker=page.locator('#usb-picker');await picker.waitFor();await page.waitForFunction(()=>document.querySelectorAll('#usb-drive option').length===6);
  assert.equal(await picker.locator('#usb-picker-title').textContent(),de?'Firmware von USB / SD':'Firmware from USB / SD');
  assert.equal(await root.locator('.usb-name>svg path').getAttribute('d'),sdPath);
  await choose(0);await choose(4);await page.locator('.usb-row[title="same.bin"]').click();
  await picker.getByRole('button',{name:de?'Ausw\u00e4hlen':'Select',exact:true}).click();await picker.waitFor({state:'hidden'});
  assert.equal(await page.locator('#master_fw_file').evaluate(e=>e.files[0].name),'same.bin');
  assert(posts.some(p=>p.path==='/usb/command'&&p.params.action==='read'&&p.params.drive==='4'));
  await page.evaluate(()=>{void window.ofeUsbSave(new Blob(['test']),'picker.txt').then(r=>window.pickerSaved=r);});await picker.waitFor();
  assert.equal(await picker.locator('#usb-picker-title').textContent(),de?'Auf USB / SD speichern':'Save to USB / SD');
  await picker.getByRole('button',{name:de?'Hier speichern':'Save here',exact:true}).click();await page.waitForFunction(()=>window.pickerSaved===true);assert.equal(write.drive,'4');
  assert.deepEqual(errors,[]);await page.close();
  console.log(`PASS: ${board} ${lang} ${width}: four USB + SD, bounded BUSY/STALE retries, accepted-generation wait, replacement/active-token/update/network guards, 64K/fallback multipart bytes, labels/icons, identity guards, token routes, read/save pickers, eject/remount and SD errors`);
 }}finally{await browser.close();}
})().catch(e=>{console.error(e);process.exitCode=1;});
