'use strict';
const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict'),{chromium}=require('playwright');
const src=path.resolve(__dirname,'../../OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src');
const source=fs.readFileSync(path.join(src,'WebStatus.inc.h'),'utf8');
const markup=source.split('\n').find(line=>line.startsWith('<section class="row status-modules"><button id="scan_btn"'));
const functions=source.split('\n').filter(line=>/^(let busScanRequestBusy|function (scanRequestState|scanFeedbackExpires|scanUpdateStatus|scanAcceptResponse)\(|async function (scan|addressBus)\()/.test(line)).join('\n');
const css=source.match(/<style>([\s\S]*?)<\/style>/)[1];
const out=path.join(__dirname,'build-checks/manual-scan-browser');fs.mkdirSync(out,{recursive:true});
(async()=>{const browser=await chromium.launch({headless:true,channel:'msedge'});try{
 for(const lang of ['de','en'])for(const width of [320,390,1440]){
  const page=await browser.newPage({viewport:{width,height:700}}),errors=[],alerts=[],requests=[];
  let response=200,hold=null,jobId=6;
  page.on('pageerror',e=>errors.push(e.message));page.on('dialog',d=>{alerts.push(d.message());void d.accept()});
  await page.route('http://ofe.test/**',async route=>{
   const r=route.request(),u=new URL(r.url());if(u.pathname==='/scan'){
    requests.push({method:r.method(),search:u.search});if(hold)await hold;
    if(response==='network')return route.abort('connectionfailed');
    return route.fulfill({status:response,body:response===200?JSON.stringify({ok:true,scan_id:++jobId}):response===503?'scan command queue busy':'authentication failed'});
   }
   return route.fulfill({contentType:'text/html',body:'<html></html>'});
  });
  await page.goto('http://ofe.test/');
  await page.setContent(`<meta name="viewport" content="width=device-width,initial-scale=1"><style>:root{--ofe-font-ui:Arial,sans-serif}${css}main{width:100%;padding:16px}</style><main>${markup}</main>`);
  await page.addScriptTag({content:`let uiLang=${JSON.stringify(lang)};window.loaded=0;function load(){window.loaded++}function set(id,text){document.getElementById(id).textContent=text}${functions}`});
  if(lang==='de')await page.evaluate(()=>{set('scan_btn','Module scannen');set('address_btn','Adressvergabe')});
  let release;hold=new Promise(resolve=>release=resolve);
  await page.click('#scan_btn');await page.waitForFunction(()=>busScanRequestBusy);
  assert(await page.locator('#scan_btn').isDisabled());assert(await page.locator('#address_btn').isDisabled());
  await page.evaluate(()=>{void scan();void addressBus()});assert.equal(requests.length,1,'Duplicate actions are not queued while request is pending');
  release();hold=null;await page.waitForFunction(()=>!busScanRequestBusy);
  assert.deepEqual(requests,[{method:'POST',search:''}]);
  assert((await page.locator('#scan_msg').textContent()).startsWith(lang==='de'?'Module werden gesucht':'Scanning modules'));
  assert(await page.locator('#scan_btn').isDisabled());assert(await page.locator('#address_btn').isDisabled());
  await page.evaluate(()=>scanUpdateStatus({bus_scan_completed_id:6}));assert(await page.locator('#scan_msg').isVisible());
  await page.evaluate(()=>scanUpdateStatus({bus_scan_completed_id:7}));
  assert.equal(await page.locator('#scan_msg').textContent(),'');assert(!(await page.locator('#scan_msg').isVisible()));
  assert(!(await page.locator('#scan_btn').isDisabled()));assert(!(await page.locator('#address_btn').isDisabled()));
  for(const failure of [503,403,'network']){
   response=failure;await page.click('#scan_btn');await page.waitForFunction(()=>!busScanRequestBusy);
   assert(!(await page.locator('#scan_btn').isDisabled()));assert(!(await page.locator('#address_btn').isDisabled()));
   assert((await page.locator('#scan_msg').textContent()).startsWith(lang==='de'?'Scan fehlgeschlagen':'Scan failed'));
  }
  assert.equal(alerts.length,3);assert(alerts.some(s=>s.includes('scan command queue busy')));
  response=503;await page.click('#address_btn');await page.waitForFunction(()=>!busScanRequestBusy);
  assert((await page.locator('#scan_msg').textContent()).startsWith(lang==='de'?'Adressvergabe fehlgeschlagen':'Address assignment failed'));
  response=200;await page.click('#address_btn');await page.waitForFunction(()=>!busScanRequestBusy);
  assert.deepEqual(requests.at(-1),{method:'POST',search:'?address=1'});
  assert((await page.locator('#scan_msg').textContent()).startsWith(lang==='de'?'Adressvergabe läuft':'Assigning addresses'));
  assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth),'Feedback fits mobile width');
  const msg=await page.locator('#scan_msg').boundingBox(),button=await page.locator('#address_btn').boundingBox();
  assert(msg.y>=button.y+button.height+11,'Feedback is below the buttons with at least 12px spacing');
  await page.screenshot({path:path.join(out,`${lang}-${width}.png`)});
  await page.evaluate(()=>scanUpdateStatus({bus_scan_completed_id:8}));
  assert(!(await page.locator('#scan_msg').isVisible()));
  await page.screenshot({path:path.join(out,`${lang}-${width}-finished.png`)});
  assert.deepEqual(errors,[]);await page.close();
 }
 console.log('PASS: scan/address buttons track job completion, reject stale state, clear text/spacing and re-enable on completion; checked failures and 12px feedback spacing; DE/EN 320/390/1440');
}finally{await browser.close()}})().catch(e=>{console.error(e);process.exitCode=1});
