const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict');
const {chromium}=require('playwright');
const source=process.env.RS485_REVIEW_SOURCE||path.resolve(__dirname,'../RS485_Tester_V280');
const out=process.env.RS485_REVIEW_OUT||path.join(__dirname,'.build','ui-'+(process.env.RS485_REVIEW_LANGUAGE||'de'));fs.mkdirSync(out,{recursive:true});
const preview=true;
const ino=fs.readFileSync(path.join(source,'RS485_Tester_V280.ino'),'utf8');
function literal(file,delimiter){const s=fs.readFileSync(path.join(source,file),'utf8'),start=s.indexOf('R"'+delimiter+'(')+delimiter.length+3,end=s.indexOf(')'+delimiter+'"',start);assert(start>delimiter.length+2&&end>start);return s.slice(start,end);}
const pages={'/':literal('RS485_Tester_V280.ino','HTML'),'/assistant':literal('WizardPage.h','WIZ'),'/database':literal('DatabasePage.h','DBPAGE'),'/modules':literal('ModulePage.h','MODPAGE')};
const language=literal('LanguagePage.h','LANGJS');
const shortIds=preview?literal('InventoryIds.h','IDS'):'';
if(preview){pages['/wifi']=literal('NetworkPage.h','NETWORK');pages['/update']=literal('UpdatePage.h','UPPAGE');}
const css=preview?literal('LabUi.h','LABCSS'):'';
const themeJs=preview?literal('LabUi.h','LABJS'):'';
const isEn=process.env.RS485_REVIEW_LANGUAGE==='en';
const logoText=ino.slice(ino.indexOf('static const uint8_t RS485_LOGO_PNG'),ino.indexOf('constexpr int UART1_TX'));
const logo=Buffer.from([...logoText.matchAll(/0x([0-9A-Fa-f]{2})/g)].map(m=>parseInt(m[1],16)));
const report=[];
const normal={mode:'auto',lim:[250000,230400],common:230400,target:[true,false],packets:5200};
const sample={schema:1,measurement_schema:3,date:'2026-12-24T10:00:00Z',kind:'fault',a:'Auto-DE A',b:'Auto-DE B',idA:'0000000000000001',idB:'0000000000000002',voltage:'3,3 V',cable:'50 cm',term:'2x 120 Ohm',target:250000,reserve:25,verifyRate:172800,results:{normal,swap:{...normal,lim:[230400,250000]},verifyNormal:{mode:'verify',lim:[172800,172800],target:[true,true]},verifySwap:{mode:'verify',lim:[172800,172800],target:[true,true]}}};
(async()=>{
 const browser=await chromium.launch({headless:true,executablePath:process.env.OFE_BROWSER_EXECUTABLE});
 try{
  for(const width of [390,1440])for(const theme of ['dark','light']){
   const context=await browser.newContext({viewport:{width,height:1000},colorScheme:theme});
   await context.addInitScript(({theme,isEn})=>{localStorage.setItem('ofe-web-theme',theme);localStorage.setItem('rs485-language',isEn?'en':'de');},{theme,isEn});
   const page=await context.newPage();let state={},errors=[],rejectEdit=false,measurementRunning=false,uploadCount=0,referenceProfile=3,csvOverride='',statusOverride='',holdProgress=false,releaseProgress=null;
   page.on('dialog',dialog=>dialog.accept());
   let modules=[{id:'0000000000000001',record:{name:'Auto-DE A',chip:'Unbekannt'}},{id:'0000000000000002',record:{name:'Auto-DE B',chip:'Unbekannt'}}];
   page.on('pageerror',e=>errors.push(e.message));
   await page.route('http://rs485.test/**',async route=>{
    const url=new URL(route.request().url()),name=url.pathname;
    if(name==='/update'&&route.request().method()==='POST'){
     assert.equal(route.request().headers()['x-rs485-update'],'fixture-token');
     assert.equal(route.request().headers()['authorization'],undefined);assert.equal(url.searchParams.get('size'),'512');
     uploadCount++;return route.fulfill({body:'OK'});
    }
    if(pages[name])return route.fulfill({contentType:'text/html; charset=utf-8',body:pages[name]});
    if(name==='/lab.css')return route.fulfill({contentType:'text/css',body:css});
    if(name==='/lab-ui.js')return route.fulfill({contentType:'application/javascript',body:themeJs});
    if(name==='/language.js')return route.fulfill({contentType:'application/javascript',body:language});
    if(name==='/inventory-ids.js')return route.fulfill({contentType:'application/javascript',body:shortIds});
    if(name==='/logo.png')return route.fulfill({contentType:'image/png',body:logo});
    const json=data=>route.fulfill({contentType:'application/json',body:JSON.stringify(data)});
    if(name==='/assistant-state'){if(route.request().method()==='POST'){state=JSON.parse(route.request().postData());return route.fulfill({body:'OK'});}return json(state);}
    if(name==='/ttl-reference')return json({profile:referenceProfile,lim:[4000000,4000000],common:4000000,packets:5200});
    if(name==='/network/status')return json({connected:true,current_ip:'192.168.10.12',current_ssid:'Testnetz',rssi:-59,chip:'ESP32',heap:192000,uptime:120,ssid:'Testnetz',host:'rs485-tester',ip:'',gw:'',mask:'255.255.255.0',dns:'',ap:false,has_password:true});
    if(name==='/scan')return json([{ssid:'Testnetz',rssi:-59,open:false},{ssid:'Testnetz',rssi:-70,open:false}]);
    if(name==='/save'){
     const fields=new URLSearchParams(route.request().postData());assert.equal(fields.get('ssid'),'Testnetz');
     report.push({name:'saved-network',fields:Object.fromEntries(fields)});return route.fulfill({body:'OK'});
    }
    if(name==='/update/info')return json({version:'2.8.3-Preview',chip:'ESP32',capacity:1310720,running:measurementRunning,busy:false,nonce:'fixture-token'});
    if(name==='/modules/list')return json(modules);
    if(name==='/modules/update'){
     if(rejectEdit)return route.fulfill({status:409,body:'Measurement running'});
     const params=new URLSearchParams(route.request().postData()),id=params.get('id');
     const m=modules.find(m=>m.id===id);assert(m);assert.equal(modules.length,2);
     m.record=Object.fromEntries(['name','chip','source','notes'].map(key=>[key,params.get(key)]));
     report.push({name:'updated-module',id,record:m.record});return route.fulfill({body:id});
    }
    if(name==='/db/list')return json([{id:'0000000000000003',record:sample}]);
    if(name==='/db/save'){report.push({name:'saved-record',body:JSON.parse(route.request().postData())});return route.fulfill({status:201,body:'0000000000000004'});}
    if(name==='/fs/status')return json({ready:true,partition:true});
    if(name==='/start'){measurementRunning=true;return route.fulfill({body:'OK'});}
    if(name==='/progress'){
     const snapshot={running:measurementRunning,stopping:false,done:0,total:3200,eta:0,elapsed:0,baud:0,phase:0};
     if(holdProgress)await new Promise(resolve=>{releaseProgress=resolve});
     return json(snapshot);
    }
    if(name==='/status')return route.fulfill({body:statusOverride||'Bereit | RAM: 190000'});
    if(name==='/csv')return route.fulfill({body:csvOverride||'Baud,Richtung,Muster,OK,Fehler,FehlendeBytes,ExtraBytes,CRCFehler,Bitfehler,BER_geschaetzt,Nutzbytes_s,Status\n250000,1>2,55,100,0,0,0,0,0,0.000e+00,20000,PASS\n250000,2>1,55,99,1,1,0,0,0,N/A,19000,FAIL\n'});
    if(name==='/errors')return route.fulfill({body:'UART1 FIFO_OVF / BUFFER_FULL / FRAME / PARITY: 0 0 0 0\nUART2 FIFO_OVF / BUFFER_FULL / FRAME / PARITY: 0 0 1 0'});
    return route.fulfill({status:404,body:'Not found'});
   });
   for(const name of ['/assistant','/','/database','/modules',...(preview?['/wifi','/update']:[])]){
    await page.goto('http://rs485.test'+name);await page.waitForTimeout(300);
    const layout=await page.evaluate(()=>({scroll:document.documentElement.scrollWidth,width:innerWidth,headerHeight:document.querySelector('header').getBoundingClientRect().height,sections:document.querySelectorAll('section section').length}));
    report.push({name,width,theme,...layout,errors:[...errors]});assert.deepEqual(errors,[]);errors=[];
    await page.screenshot({path:path.join(out,name==='/'?'expert-'+width+'-'+theme+'.png':name.slice(1)+'-'+width+'-'+theme+'.png'),fullPage:true});
    assert(layout.scroll<=width,JSON.stringify(layout));assert.deepEqual(errors,[]);
    if(preview&&name==='/modules'){
     const first=page.locator('#cards article').first();
     assert((await first.locator('h3').innerText()).startsWith('RS-0001'));
     assert(await first.getByRole('button',{name:isEn?'Delete':'Löschen',exact:true}).isDisabled());
     await first.getByRole('button',{name:isEn?'Edit':'Bearbeiten',exact:true}).click();
     await page.locator('[name=name]').fill('Auto-DE A bearbeitet');
     await page.locator('[name=chip]').fill('THVD1426');
     await page.locator('[name=notes]').fill('Änderung <test> & "Zitat"');
     await page.locator('#add').click();await page.waitForTimeout(100);
     assert.equal(modules[0].id,'0000000000000001');assert.equal(modules[0].record.chip,'THVD1426');
     assert((await first.innerText()).includes('Measurements:')||(await first.innerText()).includes('Messungen: 1'));
     await first.getByRole('button',{name:isEn?'Edit':'Bearbeiten',exact:true}).click();
     await page.locator('[name=name]').fill('Nicht speichern');
     await page.getByRole('button',{name:isEn?'Cancel':'Abbrechen',exact:true}).click();assert.equal(modules[0].record.name,'Auto-DE A bearbeitet');
     await first.getByRole('button',{name:isEn?'Edit':'Bearbeiten',exact:true}).click();
     await page.locator('[name=name]').fill('Bei Fehler erhalten');rejectEdit=true;
     await page.locator('#add').click();await page.waitForTimeout(100);
     assert.equal(await page.locator('[name=name]').inputValue(),'Bei Fehler erhalten');assert.equal(await page.locator('#add').innerText(),isEn?'Save changes':'Änderungen speichern');rejectEdit=false;
     await page.getByRole('button',{name:isEn?'Cancel':'Abbrechen',exact:true}).click();
     assert.deepEqual(await page.evaluate(()=>['0000000000001234','1111111111ab1234'].map(id=>rs485ShortId(id,[{id:'0000000000001234'},{id:'1111111111ab1234'}]))),['RS-001234','RS-AB1234']);
     report.push({name:'inventory edit/cancel/error/short-ID collision',width,theme,pass:true});
    }
    if(preview&&name==='/wifi'){
     assert.equal(await page.locator('#currentIp').innerText(),'192.168.10.12');
     assert.equal(await page.locator('#ssid').inputValue(),'Testnetz');
     await page.locator('#scan').click();await page.waitForTimeout(100);
     assert.equal(await page.locator('#nets option').count(),2);
     await page.locator('#networkForm button.primary').click();await page.waitForTimeout(100);
     assert((await page.locator('#saveStatus').innerText()).includes(isEn?'Saved':'Gespeichert'));
    }
    if(preview&&name==='/update'){
     assert.equal(await page.locator('input[type=password]').count(),0);
     assert.equal(await page.locator('nav a[href="/update"]').count(),1);
     await page.locator('#file').setInputFiles({name:'RS485_Tester_V280.ino.bin',mimeType:'application/octet-stream',buffer:Buffer.alloc(512)});
     await page.locator('#install').click();await page.waitForTimeout(150);
     assert.equal(uploadCount,1);assert((await page.locator('#result').innerText()).includes(isEn?'verified':'geprüft'));
     measurementRunning=true;await page.reload();await page.waitForTimeout(200);
     assert(await page.locator('#install').isDisabled());measurementRunning=false;
     report.push({name:'update upload/no password/measurement lock',width,theme,pass:true});
    }
    if(name==='/assistant'){
     await page.locator('#go').click();await page.waitForTimeout(200);
     await page.evaluate(()=>scrollTo(0,0));await page.waitForTimeout(100);
     await page.screenshot({path:path.join(out,'assistant-wiring-'+width+'-'+theme+'.png'),fullPage:true});
     if(preview){
      await page.locator('.wiring-figure').screenshot({path:path.join(out,'wiring-diagram-'+width+'-'+theme+'.png')});
      const bounds=await page.locator('.wiring-svg').evaluate(svg=>({width:svg.getBoundingClientRect().width,parent:svg.parentElement.clientWidth,labels:[...svg.querySelectorAll('text')].map(t=>{const b=t.getBBox();return {text:t.textContent,x:b.x,right:b.x+b.width};})}));
      assert(bounds.width<=bounds.parent);
      for(const b of bounds.labels)assert(b.x>=0&&b.right<=360,JSON.stringify(b));
      assert((await page.locator('.pinmap').innerText()).includes('←'));
      await page.evaluate(()=>{S.step=1;render();});await page.locator('.wiring-figure').screenshot({path:path.join(out,'ttl-diagram-'+width+'-'+theme+'.png')});
      await page.evaluate(()=>{S.step=3;render();});
      await page.screenshot({path:path.join(out,'swap-'+width+'-'+theme+'.png'),fullPage:true});
     }
     report.push({name:'assistant wiring',width,theme,diagram:await page.locator('.wiring-figure').evaluate(el=>({width:el.clientWidth,scroll:el.scrollWidth,inner:el.querySelector('svg').getBoundingClientRect().width}))});
    }
   }
   if(width===390&&theme==='dark'){
    await page.goto('http://rs485.test/assistant');await page.waitForTimeout(200);
    holdProgress=true;
    await page.evaluate(()=>{window.delayedPoll=poll();});
    for(let i=0;i<50&&!releaseProgress;i++)await page.waitForTimeout(10);
    assert(releaseProgress);
    await page.evaluate(async()=>{S.step=1;await launchPhase('ttl');render();});
    holdProgress=false;releaseProgress();releaseProgress=null;
    await page.evaluate(()=>window.delayedPoll);
    assert(await page.evaluate(()=>S.pending&&!S.issue&&busy));
    measurementRunning=false;statusOverride='UART2 Initialisierung fehlgeschlagen: uart_driver_install ESP_FAIL, Heap=87000';
    await page.evaluate(async()=>{await poll();});
    assert((await page.evaluate(()=>S.issue)).includes('uart_driver_install'));
    assert(!(await page.evaluate(()=>S.issue)).includes('Messung nicht vollständig'));
    statusOverride='';state={};await page.goto('http://rs485.test/assistant');await page.waitForTimeout(200);
    report.push({name:'stale progress ignored; real initialization error shown',pass:true});
    const header='Baud,Richtung,Muster,OK,Fehler,FehlendeBytes,ExtraBytes,CRCFehler,Bitfehler,BER_geschaetzt,Nutzbytes_s,Status\n';
    csvOverride=header+'250000,1>2,55,100,0,0,0,0,0,N/A,20000,FAIL\n250000,2>1,55,100,0,0,0,0,0,0.000e+00,20000,PASS\n';
    await page.goto('http://rs485.test/assistant');await page.waitForTimeout(200);
    const result=await page.evaluate(async()=>{S.phase='manual';return readResult({done:200,total:200});});
    assert.deepEqual(result.target,[false,true]);assert.equal(result.common,0);
    await page.goto('http://rs485.test/?lab=1');await page.waitForTimeout(300);
    assert.equal(await page.evaluate(()=>diag().common),0);
    csvOverride=header+'250000,1>2,55,100,0,0,0,0,0,0.000e+00,20000,UNVERIFIED\n250000,2>1,55,100,0,0,0,0,0,0.000e+00,20000,UNVERIFIED\n';
    await page.goto('http://rs485.test/assistant');await page.waitForTimeout(200);
    assert(await page.evaluate(async()=>{try{S.phase='manual';await readResult({done:200,total:200});return false;}catch(_){return true;}}));
    referenceProfile=2;state={schema:6,step:6,results:sample.results};
    await page.reload();await page.waitForTimeout(200);
    assert(await page.evaluate(()=>R===null&&S.step===0&&Object.keys(S.results).length===0));
    referenceProfile=3;csvOverride='';
    report.push({name:'late UART FAIL/UNVERIFIED/old reference and session rejection',pass:true});
    state={schema:7,step:6,kind:'fault',a:'Auto-DE A',b:'Auto-DE B',idA:'0000000000000001',idB:'0000000000000002',voltage:'3,3 V',cable:'50 cm',term:'2x 120 Ohm',target:250000,reserve:25,ref:false,verifyRate:172800,pending:false,results:sample.results};
    await page.goto('http://rs485.test/assistant');await page.waitForTimeout(300);
    assert.deepEqual(errors,[]);
    await page.locator('#dbSave').click();await page.waitForTimeout(100);
    const saved=report.filter(r=>r.name==='saved-record').at(-1).body;
    assert.equal(saved.idA,'0000000000000001');assert.equal(saved.chipA,preview?'THVD1426':'');
   }
   await context.close();
  }
  fs.writeFileSync(path.join(out,'browser-findings.json'),JSON.stringify(report,null,2));
  console.log(JSON.stringify(report,null,2));
 }finally{await browser.close();}
})().catch(e=>{console.error(e);process.exitCode=1;});
