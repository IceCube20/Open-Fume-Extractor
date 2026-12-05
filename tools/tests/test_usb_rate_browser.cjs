const fs=require('node:fs'),path=require('node:path'),os=require('node:os'),assert=require('node:assert/strict'),{chromium}=require('playwright');
const src=path.resolve(__dirname,'../../OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src');
const ui=fs.readFileSync(path.join(src,'WebUsbStorageUi.h'),'utf8').match(/R"USBJS\(([\s\S]*?)\)USBJS"/)[1];
const css=['WebShell.inc.h','WebFormStyles.h'].map(f=>fs.readFileSync(path.join(src,f),'utf8').match(/<style>([\s\S]*?)<\/style>/)[1]).join('\n');
const out=path.join(os.tmpdir(),'ofe-usb-rate-ui');fs.mkdirSync(out,{recursive:true});
(async()=>{
 const browser=await chromium.launch({headless:true,executablePath:process.env.OFE_BROWSER_EXECUTABLE});
 try{for(const lang of ['de','en'])for(const width of [320,1440])for(const kind of ['usb','sd']){
  const page=await browser.newPage({viewport:{width,height:950}}),errors=[],posts=[];page.on('pageerror',e=>errors.push(e.message));
  const state={detected:true,mounted:true,generation:1,drive:kind==='sd'?4:0,drive_instance:101,phase:'idle',token:0,upload_chunk_limit:65536,chunk_limit:8192,
   drives:[{index:kind==='sd'?4:0,instance:101,kind,connected:true,selected:true,mounted:true}],directories:[{index:0,path:''}],files:[]};
  let chunks=[],commit=null,releaseCalls=0;
  await page.route('http://ofe.test/**',async route=>{
   const req=route.request(),u=new URL(req.url()),json=j=>route.fulfill({contentType:'application/json',body:JSON.stringify(j)});
   if(req.method()==='POST')posts.push(u.pathname);
   if(u.pathname==='/usb/status')return json(state);
   if(u.pathname==='/usb/write/begin'){state.phase='receiving';state.token=71;return json({ok:true,token:71});}
   if(u.pathname==='/usb/write/chunk'){chunks.push(route);return;}
   if(u.pathname==='/usb/write/commit'){commit=route;state.phase='writing';return;}
   if(u.pathname==='/usb/release'){releaseCalls++;state.phase='idle';state.token=0;return json({ok:true});}
   return route.fulfill({contentType:'text/html',body:'<html></html>'});
  });
  await page.goto('http://ofe.test/');await page.setContent(`<meta charset="utf-8"><style>:root{--ofe-font-ui:Arial,sans-serif}${css}</style><select id="lang_sel"><option value="${lang}">${lang}</option></select><main><section class="panel" id="usb-storage" data-usb-purpose="browser"></section></main>`);
  await page.addScriptTag({content:ui});await page.waitForSelector('#usb-drive');await page.clock.install();
  async function start(bytes,name){
   chunks=[];commit=null;
   await page.evaluate(({bytes,name})=>{window.saved=null;void window.ofeUsbSave(new Blob([new Uint8Array(bytes)]),name).then(ok=>window.saved=ok);},{bytes,name});
   await page.getByRole('dialog').getByRole('button',{name:lang==='de'?'Speichern':'Save',exact:true}).click();
  }
  const tick=async ms=>{await page.clock.runFor(ms);await page.waitForTimeout(20);};
  await start(3*65536,'Transfer mit langem Dateinamen zur Messung.bin');await page.waitForFunction(()=>!document.querySelector('.usb-progress').hidden);
  await tick(1000);assert.equal(chunks.length,1);assert.equal(await page.getByRole('progressbar').getAttribute('aria-valuenow'),'0');
  assert((await page.locator('.usb-progress-rate').textContent()).includes(lang==='de'?'Best\u00e4tigung':'acknowledgement'));
  await chunks[0].fulfill({contentType:'application/json',body:'{"ok":true}'});await tick(500);
  assert.equal(chunks.length,2);assert.equal(await page.getByRole('progressbar').getAttribute('aria-valuenow'),'33');
  assert.match(await page.locator('.usb-progress-rate').textContent(),/KiB\/s/);assert((await page.locator('.usb-progress-eta').textContent()).includes(lang==='de'?'verbleibend':'remaining'));
  assert(!(await page.locator('.usb-progress-stats').textContent()).match(/NaN|Infinity/));
  const overflow=await page.evaluate(()=>[...document.querySelectorAll('.usb-progress,.usb-progress-stats,.usb-progress-rate,.usb-progress-eta')].some(e=>e.scrollWidth>e.clientWidth+1));assert.equal(overflow,false);
  await page.screenshot({path:path.join(out,`${lang}-${kind}-${width}.png`),fullPage:true});
  await tick(6000);assert.match(await page.locator('.usb-progress-rate').textContent(),/^0(?:[,.]0)? KiB\/s$/);assert.equal(await page.locator('.usb-progress-eta').textContent(),'');
  await chunks[1].fulfill({contentType:'application/json',body:'{"ok":true}'});await tick(500);assert.equal(chunks.length,3);
  await chunks[2].fulfill({contentType:'application/json',body:'{"ok":true}'});await tick(500);assert(commit);assert.equal(await page.locator('.usb-progress').getAttribute('data-indeterminate'),'true');
  assert.equal(await page.locator('.usb-progress-rate').textContent(),'');assert.equal(await page.locator('.usb-progress-eta').textContent(),'');assert.equal(await page.evaluate(()=>window.saved),null);
  state.phase='idle';state.token=0;state.generation++;await commit.fulfill({contentType:'application/json',body:'{"ok":true}'});await tick(500);
  assert.equal(await page.evaluate(()=>window.saved),true);assert((await page.locator('#usb-status').textContent()).includes(lang==='de'?'Durchschnitt:':'Average:'));
  assert.equal(releaseCalls,0);assert(await page.locator('.usb-progress').isHidden());
  // A failed acknowledgement is never included in progress, retried, or reported saved.
  await start(65536,'failure.bin');await tick(500);assert.equal(chunks.length,1);
  await chunks[0].fulfill({status:500,body:'Media write failed'});await tick(500);
  assert.equal(await page.evaluate(()=>window.saved),false);assert.equal(chunks.length,1);assert.equal(commit,null);assert.equal(releaseCalls,1);
  assert.equal(await page.locator('#usb-status').getAttribute('data-error'),'true');assert(!(await page.locator('#usb-status').textContent()).includes(lang==='de'?'Durchschnitt:':'Average:'));
  assert.deepEqual(errors,[]);await page.close();
 }
 console.log('PASS: measured USB/SD upload rate, acknowledged progress, ETA, stall decay, durable commit, errors; DE/EN at 320/1440');
 }finally{await browser.close();}
})().catch(e=>{console.error(e);process.exitCode=1;});
