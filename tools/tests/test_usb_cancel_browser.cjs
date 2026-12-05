const fs=require('node:fs'),path=require('node:path'),os=require('node:os'),assert=require('node:assert/strict'),{chromium}=require('playwright');
const src=path.resolve(__dirname,'../../OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src');
const ui=fs.readFileSync(path.join(src,'WebUsbStorageUi.h'),'utf8').match(/R"USBJS\(([\s\S]*?)\)USBJS"/)[1];
const css=['WebShell.inc.h','WebFormStyles.h'].map(f=>fs.readFileSync(path.join(src,f),'utf8').match(/<style>([\s\S]*?)<\/style>/)[1]).join('\n');
const out=path.join(os.tmpdir(),'ofe-usb-cancel-ui');fs.mkdirSync(out,{recursive:true});
(async()=>{
 const browser=await chromium.launch({headless:true,executablePath:process.env.OFE_BROWSER_EXECUTABLE});
 try{for(const lang of ['de','en'])for(const width of [320,1440]){
  const de=lang==='de',page=await browser.newPage({viewport:{width,height:900}}),posts=[],errors=[],confirmations=[];
  const state={detected:true,mounted:true,generation:20,drive:4,drive_instance:104,phase:'idle',token:0,
   drives:[{index:0,instance:100,kind:'usb',connected:true},{index:4,instance:104,kind:'sd',connected:true}],
   directories:[{index:0,path:''}],files:[{index:0,name:'test.bin',path:'test.bin',size:4}],upload_chunk_limit:65536,chunk_limit:8192};
  let confirmAccept=true,onConfirm=null,releaseFailure='',nextToken=500,statusReads=0;
  function clear(){state.token=0;state.phase='idle';state.upload_active=false;state.cancellable=false;state.transfer_name='';}
  function select(index){state.drive=index;state.drive_instance=state.drives.find(d=>d.index===index).instance;state.generation++;for(const d of state.drives){d.selected=d.index===index;d.mounted=d.selected;}}
  function abandoned(phase='receiving'){select(4);Object.assign(state,{token:++nextToken,phase,upload_active:true,cancellable:true,transfer_name:'Upload <SD> Gr\u00fc\u00dfe.dat'});}
  select(4);abandoned();
  page.on('pageerror',e=>errors.push(e.message));
  page.on('dialog',async d=>{confirmations.push(d.message());onConfirm?.();onConfirm=null;if(confirmAccept)await d.accept();else await d.dismiss();});
  await page.route('http://ofe.test/**',async route=>{
   const req=route.request(),u=new URL(req.url()),p=new URLSearchParams(req.postData()||''),json=j=>route.fulfill({contentType:'application/json',body:JSON.stringify(j)});
   if(req.method()==='POST')posts.push({path:u.pathname,params:Object.fromEntries(p),statusReads});
   if(u.pathname==='/usb/ui.js')return route.fulfill({contentType:'application/javascript; charset=utf-8',body:ui});
   if(u.pathname==='/usb/status'){statusReads++;return json(state);}
   if(u.pathname==='/usb/release'){
    assert.deepEqual([...p.keys()],['token']);assert.equal(Number(p.get('token')),state.token);
    if(releaseFailure==='network')return route.abort('timedout');
    if(releaseFailure)return route.fulfill({status:409,contentType:'application/json',body:JSON.stringify({ok:false,error:'Release refused'})});
    // Cleanup is deliberately held until the test advances worker state.
    return json({ok:true});
   }
   if(u.pathname==='/usb/drive'){
    assert(!state.token);assert(!state.upload_active);assert.equal(Number(p.get('generation')),state.generation);
    assert.equal(Number(p.get('index')),0);assert.equal(Number(p.get('instance')),100);select(0);return json({ok:true});
   }
   if(u.pathname==='/usb/command'){
    assert.equal(p.get('action'),'read');assert.equal(Number(p.get('drive')),state.drive);assert.equal(Number(p.get('drive_instance')),state.drive_instance);assert.equal(Number(p.get('generation')),state.generation);
    Object.assign(state,{token:++nextToken,phase:'ready',upload_active:false,cancellable:false});return json({ok:true});
   }
   assert.equal(req.method(),'GET','Unexpected write route: '+u.pathname);
   return route.fulfill({contentType:'text/html; charset=utf-8',body:`<meta charset="utf-8"><style>:root{--ofe-font-ui:Arial,sans-serif}${css}</style><select id="lang_sel"><option value="${lang}">${lang}</option></select><main><section class="panel" id="usb-storage" data-usb-purpose="browser"></section></main><script src="/usb/ui.js"></script>`});
  });
  const cancel=page.getByRole('button',{name:de?'\u00dcbertragung abbrechen':'Cancel transfer',exact:true}),drive=page.locator('#usb-drive'),feedback=page.locator('#usb-status');
  const releases=()=>posts.filter(p=>p.path==='/usb/release');
  async function sync(){const response=page.waitForResponse('http://ofe.test/usb/status');await page.evaluate(()=>document.dispatchEvent(new Event('visibilitychange')));await response;await page.waitForTimeout(40);}
  async function done(){await page.waitForFunction(()=>document.querySelector('.usb-progress').hidden);await page.waitForTimeout(40);}
  async function reset(phase='receiving'){clear();abandoned(phase);await sync();await cancel.waitFor();assert(await cancel.isEnabled());}
  async function noReleaseClick(){const before=releases().length;await page.locator('.usb-cancel-transfer').evaluate(e=>e.onclick());await page.waitForTimeout(80);assert.equal(releases().length,before);}
  await page.goto('http://ofe.test/usb');await cancel.waitFor();assert(await cancel.isEnabled());assert(await drive.isDisabled());
  const originalToken=state.token;await page.reload();await cancel.waitFor();assert.equal(state.token,originalToken);assert(await cancel.isEnabled());
  assert.equal(await page.evaluate(()=>sessionStorage.length),0);await page.waitForTimeout(150);assert.deepEqual(posts,[],'Reload must never automatically release or retry a write');
  confirmAccept=false;await cancel.click();assert.equal(releases().length,0);assert.equal(state.token,originalToken);assert(await cancel.isEnabled());
  assert(confirmations.at(-1).includes(state.transfer_name));assert(confirmations.at(-1).includes(de?'anderen Browser':'another browser'));confirmAccept=true;
  assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));await page.screenshot({path:path.join(out,`${lang}-${width}.png`),fullPage:true});
  const beforeStatus=statusReads,response=page.waitForResponse('http://ofe.test/usb/release');await cancel.click();await response;
  assert.equal(releases().length,1);assert(releases()[0].statusReads>beforeStatus,'Release needs fresh status after confirmation');
  assert.equal(releases()[0].params.token,String(originalToken));assert(await drive.isDisabled());assert(await cancel.isDisabled());
  await noReleaseClick();await page.waitForTimeout(250);assert.equal(state.token,originalToken);assert(await drive.isDisabled());
  clear();await page.waitForFunction(()=>!document.querySelector('#usb-drive').disabled);assert.equal(await feedback.textContent(),de?'\u00dcbertragung abgebrochen.':'Transfer cancelled.');
  assert(await page.locator('.usb-cancel-transfer').isHidden());await drive.selectOption(JSON.stringify([0,100]));await done();assert.equal(state.drive,0);
  // Confirmation is bound to the original token and disk, not a later operator's transfer.
  for(const change of ['token','drive','instance','commit','read']){
   await reset();const before=releases().length;
   onConfirm=()=>{
    if(change==='token')state.token=++nextToken;
    if(change==='drive')select(0);
    if(change==='instance'){state.drives.find(d=>d.index===4).instance++;state.drive_instance=state.drives.find(d=>d.index===4).instance;}
    if(change==='commit'){state.cancellable=false;state.phase='writing';}
    if(change==='read'){state.upload_active=false;state.cancellable=false;state.phase='ready';}
   };
   await cancel.click();await done();assert.equal(releases().length,before,change);assert.equal(await feedback.getAttribute('data-error'),'true');assert(await drive.isDisabled());
  }
  for(const [phase,upload,cancellable] of [['ready',false,true],['reading',false,false],['queued',true,false],['writing',true,false]]){
   clear();abandoned(phase);state.upload_active=upload;state.cancellable=cancellable;await sync();assert(await page.locator('.usb-cancel-transfer').isHidden());await noReleaseClick();
  }
  // Stale/error recovery is still available, but refusal and network ambiguity never retry.
  for(const failure of ['refused','network']){
   await reset('error');releaseFailure=failure;const before=releases().length,token=state.token;
   await cancel.click();await done();assert.equal(releases().length,before+1);assert.equal(state.token,token);assert(await cancel.isEnabled());assert(await drive.isDisabled());assert.equal(await feedback.getAttribute('data-error'),'true');
   assert((await feedback.textContent()).includes(failure==='network'?'Failed to fetch':'Release refused'));releaseFailure='';
  }
  // A different transfer appearing during cleanup must not receive another release.
  await reset();const before=releases().length;const release=page.waitForResponse('http://ofe.test/usb/release');await cancel.click();await release;
  state.token=++nextToken;await done();assert.equal(releases().length,before+1);assert(await drive.isDisabled());assert(await cancel.isEnabled());assert(!(await feedback.textContent()).includes(de?'abgebrochen.':'cancelled.'));
  // Local export dialogs and native downloads retain their own locks.
  clear();await sync();await page.evaluate(()=>{void window.ofeUsbSave(new Blob(['x']),'local.dat').then(r=>window.localExport=r);});await page.locator('#usb-dialog').waitFor();
  abandoned();await sync();assert(await cancel.isDisabled());await noReleaseClick();
  await page.locator('.usb-dialog-cancel').click();await page.waitForFunction(()=>window.localExport===false);assert(await cancel.isEnabled());
  clear();await sync();await page.evaluate(()=>{HTMLAnchorElement.prototype.click=function(){};});await page.locator('.usb-row').click();await page.getByRole('button',{name:de?'Herunterladen':'Download',exact:true}).click();await done();
  assert(state.token);assert(await page.locator('.usb-cancel-transfer').isHidden());
  state.upload_active=true;state.cancellable=true;await sync();assert(await cancel.isDisabled());await noReleaseClick();
  clear();await sync();assert.equal(await page.evaluate(()=>sessionStorage.length),0);assert.deepEqual(errors,[]);await page.close();
  console.log(`PASS: ${lang} ${width}: active SD upload survives reload without automatic writes; confirmed cancel waits for cleanup then SD-to-USB works; declined/token/drive/read/commit/refusal/network guards and local export/download locks`);
 }}finally{await browser.close();}
})().catch(e=>{console.error(e);process.exitCode=1;});
